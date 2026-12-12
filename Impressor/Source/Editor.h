// The face: a rack unit to sit beside Stripper.
#pragma once

namespace face {
const juce::Colour metal   (0xff3d4246), metalLo (0xff2c3033), ink (0xffe9e4d6), dim (0xffa5a196);
const juce::Colour silver  (0xffb9bcbd), black (0xff17181a), ivory (0xffded5bd), ochre (0xffc98f2b);
const juce::Colour teal    (0xff2f7f7a), oxblood (0xff8c3330), amber (0xffffb23e);
inline juce::Font font (float h, bool bold = true) {
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour (juce::Slider::textBoxTextColourId, ink);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, teal);
    }
    juce::Label* createSliderTextBox (juce::Slider& s) override {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (font (11.0f, false));
        return l;
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override {
        const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = (float) juce::jmin (w, h) * 0.5f - 6.0f, a = a0 + pos * (a1 - a0);
        g.setColour (dim);
        for (int i = 0; i <= 10; ++i) {
            const float t = a0 + (a1 - a0) * (float) i / 10.0f;
            g.drawLine ({ c.getPointOnCircumference (r + 2.0f, t), c.getPointOnCircumference (r + 5.5f, t) }, 1.0f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c.translated (1.5f, 3.0f)));
        g.setGradientFill ({ juce::Colour (0xff4a4d50), c.x, c.y - r, black, c.x, c.y + r, false });
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
        const auto cap = s.findColour (juce::Slider::rotarySliderFillColourId);
        const float cr = r * 0.72f;
        g.setGradientFill ({ cap.brighter (0.25f), c.x, c.y - cr, cap.darker (0.25f), c.x, c.y + cr, false });
        g.fillEllipse (juce::Rectangle<float> (cr * 2, cr * 2).withCentre (c));
        g.setColour (cap.getPerceivedBrightness() > 0.6f ? black : juce::Colours::white);
        g.drawLine ({ c.getPointOnCircumference (cr * 0.2f, a), c.getPointOnCircumference (r - 1.0f, a) }, 2.6f);
    }
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override {
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour (black);
        g.fillRoundedRectangle (cx - 3, (float) y, 6, (float) h, 3);
        juce::Rectangle<float> cap (cx - 17, pos - 11, 34, 22);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (cap.translated (1, 3), 3);
        g.setGradientFill ({ silver.brighter (0.4f), cx, cap.getY(), silver.darker (0.4f), cx, cap.getBottom(), false });
        g.fillRoundedRectangle (cap, 3);
        g.setColour (black);
        g.fillRect (cap.getX() + 3, pos - 1, cap.getWidth() - 6, 2.0f);
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override {
        auto r = b.getLocalBounds().toFloat().reduced (1);
        g.setColour (black);
        g.fillRoundedRectangle (r, 3);
        g.setColour ((over ? metal.brighter (0.2f) : metal));
        g.fillRoundedRectangle (r.reduced (1.5f), 2);
        auto led = juce::Rectangle<float> (7, 7).withCentre ({ r.getX() + 9, r.getCentreY() });
        if (b.getToggleState()) { g.setColour (amber.withAlpha (0.3f)); g.fillEllipse (led.expanded (3)); }
        g.setColour (b.getToggleState() ? amber : black);
        g.fillEllipse (led);
        g.setColour (ink);
        g.setFont (font (10.0f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (14), juce::Justification::centred);
    }
};
} // namespace face

class ImpressorPanel : public juce::Component, private juce::Timer {
public:
    static constexpr int W = 760, H = 300;
    ImpressorPanel (APVTS& state, std::atomic<float>& grIn, std::atomic<int>& programIn, std::function<void (int)> load)
        : apvts (state), gr (grIn), program (programIn) {
        setLookAndFeel (&look);
        knob ("input", "INPUT", 100);  knob ("attack", "ATTACK", 240);  knob ("release", "RELEASE", 380);
        knob ("output", "OUTPUT", 520);  knob ("mix", "MIX %", 660);
        const char* names[] = { "1:1", "2:1", "3:1", "4:1", "6:1", "OPTO", "20:1", "SMASH" };
        ratioParam = apvts.getParameter ("ratio");
        for (int i = 0; i < 8; ++i) {
            auto* b = ratios.add (new juce::ToggleButton (names[i]));
            b->setBounds (48 + i * 84, 204, 76, 24);
            b->onClick = [this, i] {
                ratioParam->beginChangeGesture();
                ratioParam->setValueNotifyingHost (ratioParam->convertTo0to1 ((float) i));
                ratioParam->endChangeGesture();
            };
            addAndMakeVisible (b);
        }
        sw ("link", "LINK", 216);
        sw ("detHp", "DET HP", 48);  sw ("band", "6K PUSH", 132);
        sw ("audioHp", "LOW CUT", 300);  sw ("warm2", "WARM 2", 384);  sw ("warm3", "WARM 3", 468);
        for (int i = 0; i < numPresets; ++i) menu.addItem (presets[i].name, i + 1);
        shown = program.load();
        menu.setSelectedId (shown + 1, juce::dontSendNotification);
        menu.setColour (juce::ComboBox::backgroundColourId, face::black);
        menu.setColour (juce::ComboBox::textColourId, face::amber);
        menu.setColour (juce::ComboBox::arrowColourId, face::amber);
        menu.onChange = [this, load] { shown = menu.getSelectedId() - 1; load (shown); };
        menu.setBounds (562, 254, 148, 24);
        addAndMakeVisible (menu);
        sendLookAndFeelChange();
        timerCallback();
        startTimerHz (30);
    }
    ~ImpressorPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override {
        using namespace face;
        g.setGradientFill ({ metal, 0, 0, metalLo, 0, (float) H, false });
        g.fillAll();
        juce::Random rnd (7);
        for (int y = 0; y < H; y += 2) {
            g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * 0.035f));
            g.fillRect (0, y, W, 1);
        }
        g.setColour (black);
        g.fillRect (28, 0, 2, H);  g.fillRect (W - 30, 0, 2, H);
        for (float x : { 14.0f, (float) W - 14 }) for (float y : { 22.0f, (float) H - 22 }) { // rack screws
            g.setColour (silver.darker (0.3f)); g.fillEllipse (x - 7, y - 7, 14, 14);
            g.setColour (black); g.drawLine (x - 4, y - 3, x + 4, y + 3, 1.6f);
        }
        g.setColour (ink); g.setFont (font (22.0f));
        g.drawText ("IMPRESSOR", 48, 14, 200, 26, juce::Justification::centredLeft);
        g.setColour (dim); g.setFont (font (10.0f));
        g.drawText ("RATIO", 48, 188, 80, 12, juce::Justification::centredLeft);
        g.drawText ("DETECTOR", 48, 240, 80, 12, juce::Justification::centredLeft);
        g.drawText ("AUDIO", 300, 240, 80, 12, juce::Justification::centredLeft);
        g.drawText ("PRESET", 562, 240, 80, 12, juce::Justification::centredLeft);
        // gain reduction lamps
        const float marks[] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 14, 17, 20, 25 };
        g.drawText ("GAIN REDUCTION dB", 292, 12, 128, 12, juce::Justification::centredLeft);
        for (int i = 0; i < 13; ++i) {
            const float x = 292.0f + i * 32.0f;
            g.setColour (level >= marks[i] ? amber : amber.withAlpha (0.14f));
            g.fillRoundedRectangle (x, 27, 24, 9, 2);
            g.setColour (dim);
            g.drawText (juce::String ((int) marks[i]), (int) x - 3, 38, 30, 12, juce::Justification::centred);
        }
    }

private:
    void knob (const char* id, const char* caption, int cx) {
        auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        s->setColour (juce::Slider::rotarySliderFillColourId, juce::String (id) == "mix" ? face::silver : face::black);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        s->setBounds (cx - 55, 74, 110, 108);
        addAndMakeVisible (s);
        sliders.add (new APVTS::SliderAttachment (apvts, id, *s));
        s->textFromValueFunction = [] (double v) { return juce::String (v, 1); };
        s->updateText();
        auto* l = captions.add (new juce::Label ({}, caption));
        l->setFont (face::font (12.0f));
        l->setColour (juce::Label::textColourId, face::ink);
        l->setJustificationType (juce::Justification::centred);
        l->setBounds (cx - 55, 60, 110, 14);
        addAndMakeVisible (l);
    }
    void sw (const char* id, const char* text, int x) {
        auto* b = toggles.add (new juce::ToggleButton (text));
        b->setBounds (x, 254, 76, 24);
        addAndMakeVisible (b);
        buttons.add (new APVTS::ButtonAttachment (apvts, id, *b));
    }
    void timerCallback() override {
        const int r = (int) apvts.getRawParameterValue ("ratio")->load();
        for (int i = 0; i < ratios.size(); ++i) ratios[i]->setToggleState (i == r, juce::dontSendNotification);
        if (const int p = program.load(); p != shown) { shown = p; menu.setSelectedId (p + 1, juce::dontSendNotification); }
        level = juce::jmax (gr.exchange (0.0f), level - 1.2f);
        repaint (288, 24, 424, 28);
    }
    APVTS& apvts;
    std::atomic<float>& gr;
    std::atomic<int>& program;
    int shown = 0;
    float level = 0;
    face::Look look;
    juce::RangedAudioParameter* ratioParam = nullptr;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::Label> captions;
    juce::OwnedArray<juce::ToggleButton> toggles, ratios;
    juce::ComboBox menu;
    juce::OwnedArray<APVTS::SliderAttachment> sliders;
    juce::OwnedArray<APVTS::ButtonAttachment> buttons;
};

class ImpressorEditor : public juce::AudioProcessorEditor {
public:
    ImpressorEditor (juce::AudioProcessor& p, APVTS& state, std::atomic<float>& gr,
                 std::atomic<int>& program, std::function<void (int)> load)
        : AudioProcessorEditor (p), panel (state, gr, program, std::move (load)) {
        addAndMakeVisible (panel);
        panel.setSize (ImpressorPanel::W, ImpressorPanel::H);
        setResizable (true, true);
        setResizeLimits (570, 225, 1520, 600);
        getConstrainer()->setFixedAspectRatio ((double) ImpressorPanel::W / ImpressorPanel::H);
        setSize (ImpressorPanel::W, ImpressorPanel::H);
    }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / ImpressorPanel::W)); }
private:
    ImpressorPanel panel;
};
