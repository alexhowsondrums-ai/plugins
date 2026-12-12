#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "ToastDSP.h"
#include "Presets.h"
using APVTS = juce::AudioProcessorValueTreeState;
#include "Editor.h"

class Toaster : public juce::AudioProcessor {
public:
    Toaster()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          params (*this, nullptr, "Toaster", layout()) {}

    static APVTS::ParameterLayout layout() {
        APVTS::ParameterLayout l;
        auto num = [&l] (const char* id, const char* name, float lo, float hi, float def) {
            l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                       juce::NormalisableRange<float> (lo, hi, 0.1f), def));
        };
        auto sw = [&l] (const char* id, const char* name, bool def) {
            l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
        };
        num ("drive", "Drive", 0, 10, 3);  num ("bias", "Bias", 0, 10, 5);  num ("wow", "Wow flutter", 0, 10, 0);
        num ("hiss", "Hiss", 0, 10, 0);    num ("triode", "Triode", 0, 10, 0);  num ("pentode", "Pentode", 0, 10, 0);
        num ("iron", "Iron", 0, 10, 0);    num ("mix", "Mix %", 0, 100, 100);
        num ("in", "Input", -20, 20, 0);   num ("out", "Output", -20, 20, 0);
        sw ("tapeOn", "Tape on", true);  sw ("tubeOn", "Tube on", true);  sw ("fast", "30 ips", false);
        return l;
    }

    void prepareToPlay (double rate, int blockSize) override {
        over = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) getTotalNumOutputChannels(), 2,
                   juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        over->initProcessing ((size_t) juce::jmax (1, blockSize));
        maxBlock = juce::jmax (1, blockSize);
        sat.prepare (rate * 4);
        setLatencySamples (juce::roundToInt (over->getLatencyInSamples()) + juce::roundToInt (sat.latency() / 4.0));
        for (auto* g : { &in, &out, &mix }) g->reset (rate * 4, 0.02);
        in.setCurrentAndTargetValue (db ("in")); out.setCurrentAndTargetValue (db ("out"));
        mix.setCurrentAndTargetValue (raw ("mix") / 100.0f);
        dry.setSize (2, maxBlock); delayed.assign (2, std::vector<float> ((size_t) sat.latency() / 4 + 2 + 64, 0.0f));
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override {
        const auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        toast::Settings s;
        s.tapeOn = raw ("tapeOn") > 0.5f; s.tubeOn = raw ("tubeOn") > 0.5f; s.fast = raw ("fast") > 0.5f;
        s.drive = raw ("drive"); s.bias = raw ("bias"); s.wow = raw ("wow"); s.hiss = raw ("hiss");
        s.triode = raw ("triode"); s.pentode = raw ("pentode"); s.iron = raw ("iron");
        sat.set (s);
        in.setTargetValue (db ("in")); out.setTargetValue (db ("out")); mix.setTargetValue (raw ("mix") / 100.0f);

        const int n = buffer.getNumSamples(), chans = juce::jmin (2, buffer.getNumChannels());
        juce::dsp::AudioBlock<float> whole (buffer);
        float peakNow = 0;
        for (size_t start = 0; start < (size_t) n; start += (size_t) maxBlock) {
            auto block = whole.getSubBlock (start, juce::jmin ((size_t) maxBlock, (size_t) n - start));
            // keep a dry copy and delay it by the processor's own latency so the mix stays in time
            for (int c = 0; c < chans; ++c)
                for (size_t i = 0; i < block.getNumSamples(); ++i) {
                    auto& d = delayed[(size_t) c];
                    d.push_back (block.getSample (c, (int) i)); // simple FIFO, trimmed below
                    dry.setSample (c, (int) i, d[d.size() - 1 - (size_t) dryDelay()]);
                    d.erase (d.begin());
                }
            auto up = over->processSamplesUp (block);
            for (size_t i = 0; i < up.getNumSamples(); ++i) {
                const float gi = in.getNextValue(), go = out.getNextValue();
                double x[2] {};
                for (int c = 0; c < chans; ++c) x[c] = up.getSample (c, (int) i) * gi;
                sat.process (x, chans);
                for (int c = 0; c < chans; ++c) up.setSample (c, (int) i, (float) (x[c] * go));
            }
            over->processSamplesDown (block);
            const float m = mix.getCurrentValue(); mix.skip ((int) block.getNumSamples() * 4);
            for (int c = 0; c < chans; ++c)
                for (size_t i = 0; i < block.getNumSamples(); ++i) {
                    const float w = block.getSample (c, (int) i) * m + dry.getSample (c, (int) i) * (1 - m);
                    block.setSample (c, (int) i, w);
                    peakNow = juce::jmax (peakNow, std::abs (w));
                }
        }
        level.store (juce::jmax (level.load(), peakNow));
    }

    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return program.load(); }
    void setCurrentProgram (int i) override { if (i != program.load()) loadPreset (i); }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void loadPreset (int i) {
        if (! juce::isPositiveAndBelow (i, numPresets)) return;
        const auto& p = presets[i];
        auto set = [this] (const char* id, float v) { auto* q = params.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        set ("tapeOn", p.tape); set ("tubeOn", p.tube); set ("fast", p.fast);
        set ("drive", p.drive); set ("bias", p.bias); set ("wow", p.wow); set ("hiss", p.hiss);
        set ("triode", p.triode); set ("pentode", p.pentode); set ("iron", p.iron); set ("mix", 100);
        program = i; params.state.setProperty ("preset", i, nullptr);
    }
    juce::AudioProcessorEditor* createEditor() override {
        return new ToasterEditor (*this, params, level, program, [this] (int i) {
            loadPreset (i); updateHostDisplay (ChangeDetails().withProgramChanged (true)); });
    }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Toaster"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    void getStateInformation (juce::MemoryBlock& d) override { if (auto xml = params.copyState().createXml()) copyXmlToBinary (*xml, d); }
    void setStateInformation (const void* data, int size) override {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (params.state.getType())) {
                params.replaceState (juce::ValueTree::fromXml (*xml));
                program = juce::jlimit (0, numPresets - 1, (int) params.state.getProperty ("preset", 0));
            }
    }

private:
    int dryDelay() const { return juce::roundToInt (sat.latency() / 4.0) + juce::roundToInt (over->getLatencyInSamples()); }
    float raw (const char* id) const { return params.getRawParameterValue (id)->load(); }
    float db (const char* id) const { return juce::Decibels::decibelsToGain (raw (id)); }
    APVTS params;
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    toast::Saturator sat;
    juce::SmoothedValue<float> in, out, mix;
    juce::AudioBuffer<float> dry;
    std::vector<std::vector<float>> delayed;
    std::atomic<float> level { 0.0f };
    std::atomic<int> program { 0 };
    int maxBlock = 512;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Toaster(); }
