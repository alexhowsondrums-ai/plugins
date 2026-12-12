#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "StripDSP.h"

using APVTS = juce::AudioProcessorValueTreeState;
#include "Presets.h"
#include "PluginEditor.h"

class Stripper : public juce::AudioProcessor {
public:
    Stripper()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          params (*this, nullptr, "Stripper", layout()) {}

    static APVTS::ParameterLayout layout() {
        APVTS::ParameterLayout l;
        auto num = [&l] (const char* id, const char* name, float lo, float hi, float def, const char* unit, float mid = 0) {
            juce::NormalisableRange<float> r (lo, hi, 0.01f);
            if (mid > 0) r.setSkewForCentre (mid);
            l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
                       juce::AudioParameterFloatAttributes().withLabel (unit)));
        };
        auto sw = [&l] (const char* id, const char* name, bool def) {
            l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
        };
        num ("in", "Input trim", -20, 20, 0, "dB");
        sw  ("hpOn", "High-pass on", false);  num ("hpFreq", "High-pass", 20, 500, 80, "Hz", 100);
        sw  ("lpOn", "Low-pass on", false);   num ("lpFreq", "Low-pass", 3000, 22000, 18000, "Hz", 9000);
        sw  ("eqOn", "EQ on", true);  sw ("eMode", "E curves", true);
        num ("lfGain", "Low gain", -20, 20, 0, "dB");      num ("lfFreq", "Low freq", 40, 600, 100, "Hz", 150);
        sw  ("lfBell", "Low bell", false);
        num ("lmGain", "Low mid gain", -20, 20, 0, "dB");  num ("lmFreq", "Low mid freq", 200, 2000, 600, "Hz", 630);
        num ("lmQ", "Low mid Q", 0.5f, 2.5f, 1.2f, "");
        num ("hmGain", "High mid gain", -20, 20, 0, "dB"); num ("hmFreq", "High mid freq", 600, 7000, 3000, "Hz", 2000);
        num ("hmQ", "High mid Q", 0.5f, 2.5f, 1.2f, "");
        num ("hfGain", "High gain", -20, 20, 0, "dB");     num ("hfFreq", "High freq", 1500, 22000, 8000, "Hz", 6000);
        sw  ("hfBell", "High bell", false);
        num ("out", "Output trim", -20, 20, 0, "dB");
        return l;
    }

    // The filters run at twice the session rate so the top end keeps its shape.
    void prepareToPlay (double rate, int blockSize) override {
        fs = rate * 2;
        maxBlock = juce::jmax (1, blockSize);
        const auto channels = (size_t) getTotalNumOutputChannels();
        over = std::make_unique<juce::dsp::Oversampling<float>> (channels, 1,
                   juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        over->initProcessing ((size_t) maxBlock);
        setLatencySamples (juce::roundToInt (over->getLatencyInSamples()));
        chain.reset();
        current = read();
        inGain.reset (rate, 0.02);  outGain.reset (rate, 0.02);
        inGain.setCurrentAndTargetValue (db ("in"));
        outGain.setCurrentAndTargetValue (db ("out"));
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& b) const override {
        const auto o = b.getMainOutputChannelSet();
        return o == b.getMainInputChannelSet()
            && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        juce::dsp::AudioBlock<float> whole (buffer);
        inGain.setTargetValue (db ("in"));
        outGain.setTargetValue (db ("out"));
        const auto target = read();

        // Short slices, so knob moves glide instead of stepping.
        for (size_t start = 0; start < whole.getNumSamples();) {
            const auto n = juce::jmin ((size_t) juce::jmin (32, maxBlock), whole.getNumSamples() - start);
            auto block = whole.getSubBlock (start, n);
            block.multiplyBy (inGain);

            glide (current, target);
            chain.update (current, fs);

            auto up = over->processSamplesUp (block);
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch) {
                auto* d = up.getChannelPointer (ch);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (float) chain.run ((int) ch, d[i]);
            }
            over->processSamplesDown (block);
            block.multiplyBy (outGain);
            start += n;
        }
        peak.store (juce::jmax (peak.load(), buffer.getMagnitude (0, buffer.getNumSamples())));
    }

    juce::AudioProcessorEditor* createEditor() override { return new StripEditor (*this, params, peak, program, [this] (int i) {
        loadPreset (i);
        updateHostDisplay (ChangeDetails().withProgramChanged (true));
    }); }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Stripper"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return program.load(); }
    // Hosts re-send the current number after loading a song, which must not wipe your tweaks.
    void setCurrentProgram (int i) override { if (i != program.load()) loadPreset (i); }
    const juce::String getProgramName (int i) override {
        return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : "";
    }

    // Leaves input trim and output fader alone, so levels stay where you set them.
    void loadPreset (int i) {
        if (! juce::isPositiveAndBelow (i, numPresets)) return;
        const auto& p = presets[i];
        auto set = [this] (const char* id, float v) {
            auto* q = params.getParameter (id);
            q->setValueNotifyingHost (q->convertTo0to1 (v));
        };
        set ("hpOn", p.hp > 0 ? 1.0f : 0.0f);  set ("hpFreq", p.hp > 0 ? p.hp : 80.0f);
        set ("lpOn", p.lp > 0 ? 1.0f : 0.0f);  set ("lpFreq", p.lp > 0 ? p.lp : 18000.0f);
        set ("eqOn", 1.0f);
        set ("lfGain", p.lfGain);  set ("lfFreq", p.lfFreq);  set ("lfBell", p.lfBell ? 1.0f : 0.0f);
        set ("lmGain", p.lmGain);  set ("lmFreq", p.lmFreq);  set ("lmQ", p.lmQ);
        set ("hmGain", p.hmGain);  set ("hmFreq", p.hmFreq);  set ("hmQ", p.hmQ);
        set ("hfGain", p.hfGain);  set ("hfFreq", p.hfFreq);  set ("hfBell", p.hfBell ? 1.0f : 0.0f);
        program = i;
        params.state.setProperty ("preset", i, nullptr);
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& dest) override {
        if (auto xml = params.copyState().createXml()) copyXmlToBinary (*xml, dest);
    }
    void setStateInformation (const void* data, int size) override {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (params.state.getType()))
            {
                params.replaceState (juce::ValueTree::fromXml (*xml));
                program = juce::jlimit (0, numPresets - 1, (int) params.state.getProperty ("preset", 0));
            }
    }

private:
    float raw (const char* id) const { return params.getRawParameterValue (id)->load(); }
    float db (const char* id) const { return juce::Decibels::decibelsToGain (raw (id)); }

    strip::Settings read() const {
        strip::Settings s;
        s.hpOn = raw ("hpOn") > 0.5f;  s.lpOn = raw ("lpOn") > 0.5f;  s.eqOn = raw ("eqOn") > 0.5f;
        s.eMode = raw ("eMode") > 0.5f;  s.lfBell = raw ("lfBell") > 0.5f;  s.hfBell = raw ("hfBell") > 0.5f;
        s.hpFreq = raw ("hpFreq");  s.lpFreq = raw ("lpFreq");
        s.lfGain = raw ("lfGain");  s.lfFreq = raw ("lfFreq");
        s.lmGain = raw ("lmGain");  s.lmFreq = raw ("lmFreq");  s.lmQ = raw ("lmQ");
        s.hmGain = raw ("hmGain");  s.hmFreq = raw ("hmFreq");  s.hmQ = raw ("hmQ");
        s.hfGain = raw ("hfGain");  s.hfFreq = raw ("hfFreq");
        return s;
    }

    static void glide (strip::Settings& a, const strip::Settings& b) {
        auto to = [] (double& x, double y) { x += 0.2 * (y - x); };
        a.hpOn = b.hpOn; a.lpOn = b.lpOn; a.eqOn = b.eqOn; a.lfBell = b.lfBell; a.eMode = b.eMode; a.hfBell = b.hfBell;
        to (a.hpFreq, b.hpFreq); to (a.lpFreq, b.lpFreq);
        to (a.lfGain, b.lfGain); to (a.lfFreq, b.lfFreq);
        to (a.lmGain, b.lmGain); to (a.lmFreq, b.lmFreq); to (a.lmQ, b.lmQ);
        to (a.hmGain, b.hmGain); to (a.hmFreq, b.hmFreq); to (a.hmQ, b.hmQ);
        to (a.hfGain, b.hfGain); to (a.hfFreq, b.hfFreq);
    }

    APVTS params;
    std::atomic<float> peak { 0.0f };
    std::atomic<int> program { 0 };
    std::unique_ptr<juce::dsp::Oversampling<float>> over;
    strip::Chain chain;
    strip::Settings current;
    juce::SmoothedValue<float> inGain, outGain;
    double fs = 88200;
    int maxBlock = 512;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Stripper(); }
