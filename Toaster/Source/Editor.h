// The face: a rack unit in the same family as Stripper and Impressor.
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

class ToasterPanel : public juce::Component, private juce::Timer {
public:
    static constexpr int W = 760, H = 330;
    ToasterPanel (APVTS& state, std::atomic<float>& lvl, std::atomic<int>& programIn, std::function<void (int)> load)
        : apvts (state), peak (lvl), program (programIn) {
        setLookAndFeel (&look);
        using namespace face;
        const juce::Colour tape = ochre, tube = teal;
        knob ("drive", "DRIVE", tape, 78, 0);  knob ("bias", "BIAS", tape, 156, 0);
        knob ("wow", "WOW", tape, 234, 0);     knob ("hiss", "HISS", tape, 312, 0);
        knob ("triode", "TRIODE", tube, 412, 0); knob ("pentode", "PENTODE", tube, 484, 0); knob ("iron", "IRON", tube, 556, 0);
        knob ("mix", "MIX %", silver, 640, 0);
        knob ("out", "OUT dB", black, 708, 0);
        sw ("tapeOn", "TAPE", 48, 232);  sw ("fast", "30 IPS", 132, 232);  sw ("tubeOn", "TUBE", 380, 232);
        for (int i = 0; i < numPresets; ++i) menu.addItem (presets[i].name, i + 1);
        shown = program.load(); menu.setSelectedId (shown + 1, juce::dontSendNotification);
        menu.setColour (juce::ComboBox::backgroundColourId, black); menu.setColour (juce::ComboBox::textColourId, amber);
        menu.setColour (juce::ComboBox::arrowColourId, amber);
        menu.onChange = [this, load] { shown = menu.getSelectedId() - 1; load (shown); };
        menu.setBounds (562, 232, 160, 24); addAndMakeVisible (menu);
        sendLookAndFeelChange(); startTimerHz (30);
    }
    ~ToasterPanel() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics& g) override {
        using namespace face;
        g.setGradientFill ({ metal, 0, 0, metalLo, 0, (float) H, false }); g.fillAll();
        juce::Random rnd (7);
        for (int y = 0; y < H; y += 2) { g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * 0.035f)); g.fillRect (0, y, W, 1); }
        g.setColour (black); g.fillRect (28, 0, 2, H); g.fillRect (W - 30, 0, 2, H);
        for (float x : { 14.0f, (float) W - 14 }) for (float y : { 22.0f, (float) H - 22 }) {
            g.setColour (silver.darker (0.3f)); g.fillEllipse (x - 7, y - 7, 14, 14);
            g.setColour (black); g.drawLine (x - 4, y - 3, x + 4, y + 3, 1.6f); }
        g.setColour (ink); g.setFont (font (22.0f)); g.drawText ("TOASTER", 48, 14, 200, 26, juce::Justification::centredLeft);
        g.setColour (dim); g.setFont (font (10.0f));
        g.drawText ("TAPE", 48, 62, 100, 12, juce::Justification::centredLeft);
        g.drawText ("TUBE", 380, 62, 100, 12, juce::Justification::centredLeft);
        g.drawText ("PRESET", 562, 218, 80, 12, juce::Justification::centredLeft);
        g.setColour (black); g.fillRect (360, 60, 2, 150);
        const juce::Colour on = lit > -1.5f ? juce::Colour (0xffff4b3e) : lit > -6.0f ? amber : juce::Colour (0xff6fd66a);
        g.setColour (on.withAlpha (lit > -40.0f ? 1.0f : 0.15f)); g.fillEllipse (700, 24, 12, 12);
        g.setColour (dim); g.drawText ("LEVEL", 640, 22, 54, 14, juce::Justification::centredRight);
    }
private:
    void knob (const char* id, const char* caption, juce::Colour cap, int cx, int, bool = false) {
        auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        s->setColour (juce::Slider::rotarySliderFillColourId, cap);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 15);
        s->setBounds (cx - 36, 90, 72, 100); addAndMakeVisible (s);
        sliders.add (new APVTS::SliderAttachment (apvts, id, *s));
        s->textFromValueFunction = [] (double v) { return juce::String (v, 1); }; s->updateText();
        auto* l = captions.add (new juce::Label ({}, caption));
        l->setFont (face::font (11.0f)); l->setColour (juce::Label::textColourId, face::ink);
        l->setJustificationType (juce::Justification::centred); l->setBounds (cx - 40, 76, 80, 14); addAndMakeVisible (l);
    }
    void sw (const char* id, const char* text, int x, int y) {
        auto* b = toggles.add (new juce::ToggleButton (text)); b->setBounds (x, y, 76, 24); addAndMakeVisible (b);
        buttons.add (new APVTS::ButtonAttachment (apvts, id, *b));
    }
    void timerCallback() override {
        if (const int p = program.load(); p != shown) { shown = p; menu.setSelectedId (p + 1, juce::dontSendNotification); }
        const float now = juce::Decibels::gainToDecibels (peak.exchange (0.0f), -100.0f);
        lit = juce::jmax (now, lit - 1.2f); repaint (696, 20, 22, 20);
    }
    APVTS& apvts; std::atomic<float>& peak; std::atomic<int>& program; int shown = 0; float lit = -100;
    face::Look look;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<juce::Label> captions; juce::OwnedArray<juce::ToggleButton> toggles;
    juce::ComboBox menu;
    juce::OwnedArray<APVTS::SliderAttachment> sliders; juce::OwnedArray<APVTS::ButtonAttachment> buttons;
};

class ToasterEditor : public juce::AudioProcessorEditor {
public:
    ToasterEditor (juce::AudioProcessor& p, APVTS& state, std::atomic<float>& lvl, std::atomic<int>& program, std::function<void (int)> load)
        : AudioProcessorEditor (p), panel (state, lvl, program, std::move (load)) {
        addAndMakeVisible (panel); panel.setSize (ToasterPanel::W, ToasterPanel::H);
        setResizable (true, true); setResizeLimits (570, 248, 1520, 660);
        getConstrainer()->setFixedAspectRatio ((double) ToasterPanel::W / ToasterPanel::H);
        setSize (ToasterPanel::W, ToasterPanel::H);
    }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / ToasterPanel::W)); }
private:
    ToasterPanel panel;
};
