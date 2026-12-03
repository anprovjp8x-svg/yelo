#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ChoirLnF : public juce::LookAndFeel_V4
{
public:
    ChoirLnF()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0x33ffffff));
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0x66ffb0da));
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffff9acb));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff3a1236));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffff4fa3));
        setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffffe3f1));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, juce::Colour (0xffffc2e0));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 3.f, r - 3.f, 0.f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x33ffffff));
        g.strokePath (track, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 3.f, r - 3.f, 0.f, startAngle, angle, true);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff3d9a), c.x - r, c.y + r,
                                                 juce::Colour (0xffffc2e0), c.x + r, c.y - r, false));
        g.strokePath (val, juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - 10.f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a1640), c.x, c.y - br,
                                                 juce::Colour (0xff240a20), c.x, c.y + br, false));
        g.fillEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f);
        g.setColour (juce::Colour (0x55ffb0da));
        g.drawEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f, 1.f);

        juce::Path ptr;
        ptr.addRoundedRectangle (-1.5f, -br + 3.f, 3.f, br * 0.45f, 1.5f);
        ptr.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        g.setColour (juce::Colour (0xffffe3f1));
        g.fillPath (ptr);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        const bool on = b.getToggleState();
        g.setColour (on ? juce::Colour (0xffff4fa3) : juce::Colour (0x33ffffff));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? juce::Colours::white : juce::Colour (0xffe9b6d3));
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }
};

class ChoirMakerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor&);
    ~ChoirMakerAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void addKnob (const juce::String& id, const juce::String& name, const juce::String& suffix);
    void addCombo (const juce::String& id, const juce::String& name);
    void addToggle (const juce::String& id, const juce::String& text);

    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a;
    };
    struct Combo
    {
        juce::ComboBox c;
        juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> a;
    };
    struct Toggle
    {
        juce::ToggleButton b;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> a;
    };

    ChoirMakerAudioProcessor& proc;
    ChoirLnF lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Combo>> combos;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<juce::Rectangle<int>> panelRects;
    juce::Rectangle<int> headerRect;
    juce::String detectedText = "--";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessorEditor)
};
