// The desk-strip face. Drawn in code, in a fixed 380 x 800 space, then scaled to the window.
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

class StripPanel : public juce::Component, private juce::Timer {
public:
    StripPanel (APVTS& state, std::atomic<float>& peakIn, std::atomic<int>& programIn, std::function<void (int)> load)
        : apvts (state), peak (peakIn), program (programIn) {
        setLookAndFeel (&look);
        for (int i = 0; i < numPresets; ++i) menu.addItem (presets[i].name, i + 1);
        shown = program.load();
        menu.setSelectedId (shown + 1, juce::dontSendNotification);
        menu.setJustificationType (juce::Justification::centred);
        menu.setColour (juce::ComboBox::backgroundColourId, face::black);
        menu.setColour (juce::ComboBox::textColourId, face::amber);
        menu.setColour (juce::ComboBox::arrowColourId, face::amber);
        menu.onChange = [this, load] { shown = menu.getSelectedId() - 1; load (shown); label (presets[shown].name); };
        menu.setBounds (100, 41, 180, 22);
        addAndMakeVisible (menu);
        using namespace face;
        // id, caption, cap colour, centre x, top y
        knob ("in", "INPUT", silver, 85, 78);     knob ("hpFreq", "HIGH PASS", black, 190, 78);
        knob ("lpFreq", "LOW PASS", black, 295, 78);
        button ("hpOn", "IN", 190, 170);          button ("lpOn", "IN", 295, 170);

        knob ("hfGain", "dB", ivory, 85, 213);    knob ("hfFreq", "FREQ", ivory, 190, 213);
        button ("hfBell", "BELL", 295, 244);
        knob ("hmGain", "dB", ochre, 85, 313);    knob ("hmFreq", "FREQ", ochre, 190, 313);
        knob ("hmQ", "Q", ochre, 295, 313);
        knob ("lmGain", "dB", teal, 85, 413);     knob ("lmFreq", "FREQ", teal, 190, 413);
        knob ("lmQ", "Q", teal, 295, 413);
        knob ("lfGain", "dB", oxblood, 85, 513);  knob ("lfFreq", "FREQ", oxblood, 190, 513);
        button ("lfBell", "BELL", 295, 535);
        button ("eqOn", "EQ IN", 295, 570);  button ("eMode", "E CURVE", 85, 650);

        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        fader.setBounds (165, 616, 50, 134);
        addAndMakeVisible (fader);
        sliders.add (new APVTS::SliderAttachment (apvts, "out", fader));
        format (fader, "out");

        tape.setText (apvts.state.getProperty ("tape", "NAME ME").toString(), juce::dontSendNotification);
        tape.setEditable (true);
        tape.setJustificationType (juce::Justification::centred);
        tape.setFont (font (17.0f));
        tape.setColour (juce::Label::backgroundColourId, juce::Colour (0xfff0ead2));
        tape.setColour (juce::Label::textColourId, black);
        tape.setColour (juce::Label::textWhenEditingColourId, black);
        tape.onTextChange = [this] { apvts.state.setProperty ("tape", tape.getText(), nullptr); };
        tape.setBounds (60, 762, 260, 26);
        addAndMakeVisible (tape);
        sendLookAndFeelChange(); // so the value readouts pick up our style
        startTimerHz (30);
    }
    ~StripPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override {
        using namespace face;
        g.setGradientFill ({ metal, 0, 0, metalLo, 0, 800, false });
        g.fillAll();
        juce::Random rnd (7); // brushed grain
        for (int y = 0; y < 800; y += 2) {
            g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * 0.035f));
            g.fillRect (24, y, 332, 1);
        }
        for (int x : { 0, 356 }) { // wooden cheeks
            g.setGradientFill ({ juce::Colour (0xff7a4a26), (float) x, 0, juce::Colour (0xff3f2412), (float) x + 24, 0, false });
            g.fillRect (x, 0, 24, 800);
            for (int i = 0; i < 9; ++i) {
                g.setColour (juce::Colours::black.withAlpha (0.18f));
                const float gx = (float) x + 2 + rnd.nextFloat() * 20;
                juce::Path p; p.startNewSubPath (gx, 0);
                p.cubicTo (gx + 5, 260, gx - 5, 520, gx + 2, 800);
                g.strokePath (p, juce::PathStrokeType (1.0f));
            }
        }
        for (float x : { 38.0f, 342.0f }) for (float y : { 16.0f, 784.0f }) screw (g, x, y);

        g.setColour (ink);
        g.setFont (font (22.0f));
        g.drawText ("STRIPPER", 0, 14, 380, 24, juce::Justification::centred);
        rule (g, 66, "IN / FILTERS");  rule (g, 201, "HIGH");     rule (g, 301, "HIGH MID");
        rule (g, 401, "LOW MID");      rule (g, 501, "LOW");      rule (g, 601, "OUTPUT");

        g.setColour (dim);
        g.setFont (font (9.0f));
        for (int d : { 20, 10, 0, -10, -20 }) {
            const float y = fader.getY() + 11 + (20 - d) / 40.0f * (fader.getHeight() - 16 - 22);
            g.drawText (juce::String (d), 130, (int) y - 6, 28, 12, juce::Justification::centredRight);
        }
        // output meter, peak dBFS
        const float marks[] = { 0, -3, -6, -9, -12, -18, -24, -30, -42 };
        for (int i = 0; i < 9; ++i) {
            const juce::Rectangle<float> seg (238, 622.0f + i * 13.0f, 14, 9);
            const auto on = i == 0 ? juce::Colour (0xffff4b3e) : i < 3 ? amber : juce::Colour (0xff6fd66a);
            g.setColour (level >= marks[i] ? on : on.withAlpha (0.14f));
            g.fillRoundedRectangle (seg, 2);
            g.setColour (dim);
            g.drawText (juce::String ((int) marks[i]), 256, (int) seg.getY() - 2, 24, 12, juce::Justification::centredLeft);
        }
    }

private:
    static void screw (juce::Graphics& g, float x, float y) {
        g.setColour (face::silver.darker (0.3f));
        g.fillEllipse (x - 5, y - 5, 10, 10);
        g.setColour (face::black);
        g.drawLine (x - 3, y - 2, x + 3, y + 2, 1.4f);
    }
    static void rule (juce::Graphics& g, int y, const juce::String& name) {
        g.setColour (face::black);          g.fillRect (30, y, 320, 2);
        g.setColour (face::ink.withAlpha (0.18f)); g.fillRect (30, y + 2, 320, 1);
        g.setColour (face::dim);            g.setFont (face::font (9.0f));
        g.drawText (name, 32, y + 4, 90, 11, juce::Justification::centredLeft);
    }
    void format (juce::Slider& s, const juce::String& id) {
        s.textFromValueFunction = [id] (double v) -> juce::String {
            if (id.endsWith ("Freq")) return v >= 1000 ? juce::String (v / 1000, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
            if (id.endsWith ("Q")) return juce::String (v, 2);
            return (v > 0.05 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB";
        };
        s.updateText();
    }
    void knob (const char* id, const char* caption, juce::Colour cap, int cx, int y) {
        auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        s->setColour (juce::Slider::rotarySliderFillColourId, cap);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 66, 14);
        s->setBounds (cx - 34, y + 10, 68, 76);
        addAndMakeVisible (s);
        sliders.add (new APVTS::SliderAttachment (apvts, id, *s));
        format (*s, id);
        auto* l = captions.add (new juce::Label ({}, caption));
        l->setFont (face::font (10.0f));
        l->setColour (juce::Label::textColourId, face::ink);
        l->setJustificationType (juce::Justification::centred);
        l->setBounds (cx - 45, y, 90, 13);
        addAndMakeVisible (l);
    }
    void button (const char* id, const char* text, int cx, int y) {
        auto* b = toggles.add (new juce::ToggleButton (text));
        b->setBounds (cx - 29, y, 58, 21);
        addAndMakeVisible (b);
        buttons.add (new APVTS::ButtonAttachment (apvts, id, *b));
    }
    void label (const juce::String& text) {
        tape.setText (text.toUpperCase(), juce::dontSendNotification);
        apvts.state.setProperty ("tape", tape.getText(), nullptr);
    }
    void timerCallback() override {
        if (const int p = program.load(); p != shown) { // picked from the host's own menu
            shown = p;
            menu.setSelectedId (p + 1, juce::dontSendNotification);
            label (presets[p].name);
        }
        const float now = juce::Decibels::gainToDecibels (peak.exchange (0.0f), -100.0f);
        level = juce::jmax (now, level - 1.5f);
        repaint (230, 615, 55, 135);
    }

    APVTS& apvts;
    std::atomic<float>& peak;
    std::atomic<int>& program;
    int shown = 0;
    juce::ComboBox menu;
    float level = -100.0f;
    face::Look look; // declared before the controls so it outlives them
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::Label> captions;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::Slider fader;
    juce::Label tape;
    juce::OwnedArray<APVTS::SliderAttachment> sliders;
    juce::OwnedArray<APVTS::ButtonAttachment> buttons;
};

class StripEditor : public juce::AudioProcessorEditor {
public:
    StripEditor (juce::AudioProcessor& p, APVTS& state, std::atomic<float>& peak,
                 std::atomic<int>& program, std::function<void (int)> load)
        : AudioProcessorEditor (p), panel (state, peak, program, std::move (load)) {
        addAndMakeVisible (panel);
        panel.setSize (380, 800);
        setResizable (true, true);
        setResizeLimits (285, 600, 570, 1200);
        getConstrainer()->setFixedAspectRatio (380.0 / 800.0);
        setSize (361, 760);
    }
    void resized() override { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / 380.0f)); }
private:
    StripPanel panel;
};
