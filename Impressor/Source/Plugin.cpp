#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "ImpressorDSP.h"
#include "Presets.h"
using APVTS = juce::AudioProcessorValueTreeState;
#include "Editor.h"

class Impressor : public juce::AudioProcessor {
public:
    Impressor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          params (*this, nullptr, "Impressor", layout()) {}

    static APVTS::ParameterLayout layout() {
        APVTS::ParameterLayout l;
        auto num = [&l] (const char* id, const char* name, float lo, float hi, float def) {
            l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                       juce::NormalisableRange<float> (lo, hi, 0.1f), def));
        };
        auto sw = [&l] (const char* id, const char* name) {
            l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, false));
        };
        num ("input", "Input", 0, 10, 5);     num ("attack", "Attack", 0, 10, 5);
        num ("release", "Release", 0, 10, 5); num ("output", "Output", 0, 10, 5);
        num ("mix", "Mix %", 0, 100, 100);
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ratio", 1 }, "Ratio",
                   juce::StringArray { "1:1", "2:1", "3:1", "4:1", "6:1", "10:1 Opto", "20:1", "Smash" }, 4));
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "link", 1 }, "Stereo link", true));
        sw ("detHp", "Detector high-pass");  sw ("band", "Detector 6k push");
        sw ("audioHp", "Audio high-pass");   sw ("warm2", "Warm 2nd");  sw ("warm3", "Warm 3rd");
        return l;
    }

    void prepareToPlay (double rate, int blockSize) override {
        const auto channels = (size_t) getTotalNumOutputChannels();
        over = std::make_unique<juce::dsp::Oversampling<float>> (channels, 1,
                   juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        over->initProcessing ((size_t) juce::jmax (1, blockSize));
        maxBlock = juce::jmax (1, blockSize);
        setLatencySamples (juce::roundToInt (over->getLatencyInSamples()));
        comp.prepare (rate * 2); comp2.prepare (rate * 2);
        for (auto* g : { &in, &out, &mix }) g->reset (rate * 2, 0.02);
        in.setCurrentAndTargetValue (inGain());
        out.setCurrentAndTargetValue (outGain());
        mix.setCurrentAndTargetValue (raw ("mix") / 100.0f);
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override {
        const auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet()
            && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        impressor::Settings s;
        s.ratio = (int) raw ("ratio");  s.attack = raw ("attack");  s.release = raw ("release");
        s.detHp = raw ("detHp") > 0.5f; s.detBand = raw ("band") > 0.5f; s.audioHp = raw ("audioHp") > 0.5f;
        s.warm2 = raw ("warm2") > 0.5f; s.warm3 = raw ("warm3") > 0.5f;
        comp.set (s); comp2.set (s);
        const bool linked = raw ("link") > 0.5f;
        in.setTargetValue (inGain());  out.setTargetValue (outGain());  mix.setTargetValue (raw ("mix") / 100.0f);

        juce::dsp::AudioBlock<float> whole (buffer);
        double most = 0;
        for (size_t start = 0; start < whole.getNumSamples(); start += (size_t) maxBlock) {
            auto block = whole.getSubBlock (start, juce::jmin ((size_t) maxBlock, whole.getNumSamples() - start));
            auto up = over->processSamplesUp (block);
            const int chans = (int) juce::jmin ((size_t) 2, up.getNumChannels());
            for (size_t i = 0; i < up.getNumSamples(); ++i) {
                const float gi = in.getNextValue(), go = out.getNextValue(), m = mix.getNextValue();
                double dry[2] {}, wet[2] {};
                for (int c = 0; c < chans; ++c) { dry[c] = up.getSample (c, (int) i); wet[c] = dry[c] * gi; }
                if (linked || chans < 2) comp.process (wet, chans);
                else { comp.process (wet, 1); comp2.process (wet + 1, 1); }
                for (int c = 0; c < chans; ++c)
                    up.setSample (c, (int) i, (float) (dry[c] * (1 - m) + wet[c] * go * m));
                most = juce::jmax (most, juce::jmax (comp.gainReduction(), linked ? 0.0 : comp2.gainReduction()));
            }
            over->processSamplesDown (block);
        }
        reduction.store (juce::jmax (reduction.load(), (float) most));
    }

    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return program.load(); }
    void setCurrentProgram (int i) override { if (i != program.load()) loadPreset (i); }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void loadPreset (int i) {
        if (! juce::isPositiveAndBelow (i, numPresets)) return;
        const auto& p = presets[i];
        auto set = [this] (const char* id, float v) {
            auto* q = params.getParameter (id);
            q->setValueNotifyingHost (q->convertTo0to1 (v));
        };
        set ("ratio", (float) p.ratio);  set ("input", p.input);  set ("attack", p.attack);
        set ("release", p.release);      set ("output", p.output); set ("mix", 100);
        set ("detHp", p.detHp);  set ("band", p.band);  set ("audioHp", p.audioHp);
        set ("warm2", p.warm2);  set ("warm3", p.warm3);
        program = i;
        params.state.setProperty ("preset", i, nullptr);
    }

    juce::AudioProcessorEditor* createEditor() override {
        return new ImpressorEditor (*this, params, reduction, program, [this] (int i) {
            loadPreset (i);
            updateHostDisplay (ChangeDetails().withProgramChanged (true));
        });
    }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Impressor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    void getStateInformation (juce::MemoryBlock& d) override {
        if (auto xml = params.copyState().createXml()) copyXmlToBinary (*xml, d);
    }
    void setStateInformation (const void* data, int size) override {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (params.state.getType())) {
                params.replaceState (juce::ValueTree::fromXml (*xml));
                program = juce::jlimit (0, numPresets - 1, (int) params.state.getProperty ("preset", 0));
            }
    }

private:
    float raw (const char* id) const { return params.getRawParameterValue (id)->load(); }
    float inGain() const  { return juce::Decibels::decibelsToGain ((raw ("input") - 5) * 6.0f); }  // -30 to +30 dB
    float outGain() const { return juce::Decibels::decibelsToGain ((raw ("output") - 5) * 5.0f); } // -25 to +25 dB
    APVTS params;
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    impressor::Compressor comp, comp2;
    juce::SmoothedValue<float> in, out, mix;
    std::atomic<float> reduction { 0.0f };
    std::atomic<int> program { 0 };
    int maxBlock = 512;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Impressor(); }
