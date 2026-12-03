#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>

// Bo doi cao do kieu hai diem tre (delay line) voi cua so cosine
struct PitchShifter
{
    std::vector<float> buf;
    int size = 0, w = 0;
    float phase = 0.f;

    void prepare (int n) { size = n; buf.assign ((size_t) n, 0.f); w = 0; phase = 0.f; }

    float readAt (float d) const
    {
        float r = (float) w - d;
        while (r < 0.f) r += (float) size;
        int i0 = (int) r;
        const float fr = r - (float) i0;
        if (i0 >= size) i0 -= size;
        int i1 = i0 + 1;
        if (i1 >= size) i1 = 0;
        return buf[(size_t) i0] * (1.f - fr) + buf[(size_t) i1] * fr;
    }

    float process (float in, float ratio, float win, float extra)
    {
        buf[(size_t) w] = in;
        phase += (1.f - ratio) / win;
        while (phase >= 1.f) phase -= 1.f;
        while (phase < 0.f)  phase += 1.f;
        float p2 = phase + 0.5f;
        if (p2 >= 1.f) p2 -= 1.f;
        const float tp = juce::MathConstants<float>::twoPi;
        const float g1 = 0.5f - 0.5f * std::cos (tp * phase);
        const float g2 = 0.5f - 0.5f * std::cos (tp * p2);
        const float out = readAt (phase * win + extra) * g1 + readAt (p2 * win + extra) * g2;
        if (++w >= size) w = 0;
        return out;
    }
};

class ChoirMakerAudioProcessor : public juce::AudioProcessor
{
public:
    ChoirMakerAudioProcessor();
    ~ChoirMakerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Choir Maker"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> detectedMidi { 0.f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void detectPitch();

    struct Voice
    {
        PitchShifter ps;
        float ratio = 1.f, targetRatio = 1.f, lfo = 0.f, gain = 0.f;
    };

    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    using Duplicator = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;

    std::array<Voice, 8> voices;
    Duplicator lowcut, shelf;
    juce::Reverb reverb;
    juce::AudioBuffer<float> wetBuf;

    std::array<float, 4096> ring {};
    int rw = 0, hop = 0;
    std::vector<float> det, cm;
    float currentMidi = 60.f;
    bool haveMidi = false;
    double sr = 44100.0;
    float lastLow = -999.f, lastBright = -999.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessor)
};
