#include "PluginEditor.h"

namespace
{
    const char* kPanelTitles[4] = { "CHORD", "CHOIR", "POST FX", "MIX" };
    constexpr int cw = 76, pad = 14, gap = 10;
}

ChoirMakerAudioProcessorEditor::ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    addCombo ("mode", "CHORD MODEL");
    addCombo ("key", "KEY");
    addCombo ("scale", "SCALE");

    addToggle ("octUp", "OCT UP");
    addToggle ("octDn", "OCT DOWN");
    addToggle ("hAbove", "HARM ABOVE");
    addToggle ("hBelow", "HARM BELOW");
    addToggle ("bypass", "BYPASS");

    addKnob ("size",   "CHOIR SIZE", "");
    addKnob ("spread", "SPREAD", "");
    addKnob ("human",  "HUMANIZE", "");
    addKnob ("lowcut", "LO-CUT", " Hz");
    addKnob ("bright", "BRIGHTNESS", " dB");
    addKnob ("reverb", "REVERB", "");
    addKnob ("dry",    "DRY", "");
    addKnob ("gain",   "GAIN", " dB");

    setSize (1010, 410);
    startTimerHz (15);
}

ChoirMakerAudioProcessorEditor::~ChoirMakerAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChoirMakerAudioProcessorEditor::addKnob (const juce::String& id, const juce::String& name, const juce::String& suffix)
{
    auto k = std::make_unique<Knob>();
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    k->s.setTextValueSuffix (suffix);
    k->l.setText (name, juce::dontSendNotification);
    k->l.setJustificationType (juce::Justification::centred);
    k->l.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
    addAndMakeVisible (k->s);
    addAndMakeVisible (k->l);
    k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    knobs.push_back (std::move (k));
}

void ChoirMakerAudioProcessorEditor::addCombo (const juce::String& id, const juce::String& name)
{
    auto c = std::make_unique<Combo>();
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->c.addItemList (prm->choices, 1);
    c->l.setText (name, juce::dontSendNotification);
    c->l.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
    addAndMakeVisible (c->c);
    addAndMakeVisible (c->l);
    c->a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->c);
    combos.push_back (std::move (c));
}

void ChoirMakerAudioProcessorEditor::addToggle (const juce::String& id, const juce::String& text)
{
    auto t = std::make_unique<Toggle>();
    t->b.setButtonText (text);
    addAndMakeVisible (t->b);
    t->a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t->b);
    toggles.push_back (std::move (t));
}

void ChoirMakerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20, 16);
    headerRect = area.removeFromTop (70);
    area.removeFromTop (8);
    auto body = area.removeFromTop (300);

    toggles[4]->b.setBounds (headerRect.withTrimmedLeft (headerRect.getWidth() - 100).withSizeKeepingCentre (100, 30));

    const int widths[4] = { 250, 3 * cw + 2 * pad, 3 * cw + 2 * pad, 2 * cw + 2 * pad };
    int total = gap * 3;
    for (int w : widths) total += w;
    int x = body.getX() + (body.getWidth() - total) / 2;

    panelRects.clear();
    for (int i = 0; i < 4; ++i)
    {
        panelRects.push_back (juce::Rectangle<int> (x, body.getY(), widths[i], body.getHeight()));
        x += widths[i] + gap;
    }

    // Panel CHORD: 3 combo + 4 nut bat tat
    auto r0 = panelRects[0];
    const int cx = r0.getX() + pad, cwid = r0.getWidth() - 2 * pad;
    int y = r0.getY() + 40;
    for (auto& c : combos)
    {
        c->l.setBounds (cx, y, cwid, 16);
        c->c.setBounds (cx, y + 18, cwid, 30);
        y += 56;
    }
    const int tw = (cwid - 8) / 2;
    for (int i = 0; i < 4; ++i)
        toggles[(size_t) i]->b.setBounds (cx + (i % 2) * (tw + 8), y + 4 + (i / 2) * 34, tw, 28);

    // Cac panel nut xoay: CHOIR (0-2), POST FX (3-5), MIX (6-7)
    const int first[3] = { 0, 3, 6 };
    const int count[3] = { 3, 3, 2 };
    for (int g = 0; g < 3; ++g)
    {
        auto r = panelRects[(size_t) g + 1];
        for (int k = 0; k < count[g]; ++k)
        {
            auto& kn = knobs[(size_t) (first[g] + k)];
            const int kx = r.getX() + pad + k * cw;
            kn->l.setBounds (kx, r.getY() + 44, cw, 16);
            kn->s.setBounds (kx, r.getY() + 64, cw, 150);
        }
    }
}

void ChoirMakerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b0b26), 0.f, 0.f,
                                             juce::Colour (0xff5a1647), (float) getWidth(), (float) getHeight(), false));
    g.fillAll();
    g.setColour (juce::Colour (0x22ff5fb0));
    g.fillEllipse ((float) getWidth() - 320.f, -170.f, 460.f, 460.f);
    g.setColour (juce::Colour (0x14ffc2e0));
    g.fillEllipse (-140.f, (float) getHeight() - 200.f, 380.f, 380.f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (32.f, juce::Font::bold)));
    g.drawText ("CHOIR", 28, 22, 150, 40, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffff4fa3));
    g.drawText ("MAKER", 160, 22, 150, 40, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffffc2e0));
    g.setFont (juce::Font (juce::FontOptions (13.f)));
    g.drawText ("one voice, many singers", 30, 58, 320, 20, juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
    g.setColour (juce::Colour (0xffff9acb));
    g.drawText ("DETECTED  " + detectedText, getWidth() / 2 - 100, 28, 200, 30, juce::Justification::centred);

    for (size_t i = 0; i < panelRects.size(); ++i)
    {
        auto r = panelRects[i].toFloat();
        g.setColour (juce::Colour (0x1affffff));
        g.fillRoundedRectangle (r, 18.f);
        g.setColour (juce::Colour (0x44ffb0da));
        g.drawRoundedRectangle (r.reduced (0.5f), 18.f, 1.f);
        g.setColour (juce::Colour (0xffff9acb));
        g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
        g.drawText (kPanelTitles[i], panelRects[i].withHeight (36).withTrimmedLeft (pad),
                    juce::Justification::centredLeft);
    }
}

void ChoirMakerAudioProcessorEditor::timerCallback()
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float m = proc.detectedMidi.load();
    juce::String t = "--";
    if (m > 0.f)
    {
        const int n = (int) std::lround (m);
        t = juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
    }
    if (t != detectedText)
    {
        detectedText = t;
        repaint (headerRect);
    }
}
