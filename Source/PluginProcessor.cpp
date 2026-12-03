#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const int kMajor[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int kMinor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    // So bac thang am len/xuong cho tung "Chord Model"
    const int kAbove[4][2] = { { 2, 4 }, { 2, 5 }, { 4, 7 }, { 2, 6 } };
    const int kBelow[4][2] = { { -2, -4 }, { -3, -5 }, { -3, -7 }, { -3, -5 } };

    const float panBase[8]  = { -0.6f, 0.6f, -0.9f, 0.9f, -0.3f, 0.3f, -0.45f, 0.45f };
    const float lfoRate[8]  = { 4.6f, 5.1f, 4.9f, 5.4f, 5.0f, 4.7f, 5.2f, 4.8f };
    const float timeMs[8]   = { 9.f, 17.f, 23.f, 12.f, 6.f, 14.f, 20.f, 27.f };
    const float detBase[8]  = { 4.f, -5.f, 6.f, -7.f, 3.f, -3.f, 8.f, -8.f };
    const float levelBase[8] = { 0.8f, 0.7f, 0.8f, 0.7f, 0.55f, 0.55f, 0.6f, 0.6f };
}

juce::AudioProcessorValueTreeState::ParameterLayout ChoirMakerAudioProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Chord Model",
                 juce::StringArray { "Triad", "Gospel", "Fifths", "Jazz" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "key", 1 }, "Key",
                 juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "scale", 1 }, "Scale",
                 juce::StringArray { "Major", "Minor" }, 0));

    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "octUp", 1 }, "Octave Up", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "octDn", 1 }, "Octave Down", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "hAbove", 1 }, "Harmonies Above", true));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "hBelow", 1 }, "Harmonies Below", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));

    p.push_back (std::make_unique<F> (juce::ParameterID { "size", 1 },   "Choir Size", R (0.f, 1.f, 0.01f), 0.5f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "spread", 1 }, "Spread",     R (0.f, 1.f, 0.01f), 0.7f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "human", 1 },  "Humanize",   R (0.f, 1.f, 0.01f), 0.4f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "lowcut", 1 }, "Lo-Cut",     R (20.f, 800.f, 1.f, 0.4f), 120.f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "bright", 1 }, "Brightness", R (-9.f, 9.f, 0.1f), 2.f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "reverb", 1 }, "Reverb",     R (0.f, 1.f, 0.01f), 0.3f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "dry", 1 },    "Dry",        R (0.f, 1.f, 0.01f), 0.8f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "gain", 1 },   "Gain",       R (-24.f, 12.f, 0.1f), 0.f));
    return { p.begin(), p.end() };
}

ChoirMakerAudioProcessor::ChoirMakerAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool ChoirMakerAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return out == l.getMainInputChannelSet();
}

void ChoirMakerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (size_t i = 0; i < voices.size(); ++i)
    {
        voices[i].ps.prepare ((int) (0.25 * sampleRate));
        voices[i].lfo = 0.13f * (float) i;
        voices[i].ratio = voices[i].targetRatio = 1.f;
        voices[i].gain = 0.f;
    }
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    lowcut.prepare (spec);
    shelf.prepare (spec);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    wetBuf.setSize (2, samplesPerBlock);
    det.assign (2048, 0.f);
    cm.assign (1024, 1.f);
    ring.fill (0.f);
    rw = hop = 0;
    haveMidi = false;
    lastLow = lastBright = -999.f;
}

void ChoirMakerAudioProcessor::detectPitch()
{
    const int W = 768;
    const int tauMax = juce::jmin ((int) (sr / 80.0), 900);
    const int tauMin = juce::jmax (20, (int) (sr / 1000.0));
    const int N = W + tauMax;

    for (int i = 0; i < N; ++i)
        det[(size_t) i] = ring[(size_t) ((rw - N + i) & 4095)];

    float e = 0.f;
    for (int i = 0; i < W; ++i) { const float v = det[(size_t) (N - W + i)]; e += v * v; }
    if (std::sqrt (e / (float) W) < 0.01f) { detectedMidi = 0.f; return; }

    float runSum = 0.f;
    cm[0] = 1.f;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        float sum = 0.f;
        for (int j = 0; j < W; ++j)
        {
            const float d = det[(size_t) j] - det[(size_t) (j + tau)];
            sum += d * d;
        }
        runSum += sum;
        cm[(size_t) tau] = runSum > 0.f ? sum * (float) tau / runSum : 1.f;
    }

    int found = -1;
    for (int tau = tauMin; tau < tauMax; ++tau)
    {
        if (cm[(size_t) tau] < 0.15f)
        {
            while (tau + 1 < tauMax && cm[(size_t) (tau + 1)] < cm[(size_t) tau]) ++tau;
            found = tau;
            break;
        }
    }
    if (found < 0) { detectedMidi = 0.f; return; }

    float tauF = (float) found;
    if (found > 0 && found < tauMax)
    {
        const float a = cm[(size_t) (found - 1)], b = cm[(size_t) found], c = cm[(size_t) (found + 1)];
        const float denom = a - 2.f * b + c;
        if (std::abs (denom) > 1e-9f) tauF += 0.5f * (a - c) / denom;
    }
    const float f0 = (float) sr / tauF;
    if (f0 < 70.f || f0 > 1000.f) { detectedMidi = 0.f; return; }

    currentMidi = 69.f + 12.f * std::log2 (f0 / 440.f);
    haveMidi = true;
    detectedMidi = currentMidi;
}

void ChoirMakerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, n);

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    if (get ("bypass") > 0.5f) return;

    const int mode = (int) get ("mode"), key = (int) get ("key"), scaleIdx = (int) get ("scale");
    const float size = get ("size"), spread = get ("spread"), human = get ("human");
    const float dry = get ("dry"), outGain = juce::Decibels::decibelsToGain (get ("gain"));
    const float lowHz = get ("lowcut"), brightDb = get ("bright"), rev = get ("reverb");

    if (std::abs (lowHz - lastLow) > 0.5f)
    { *lowcut.state = *Coeffs::makeHighPass (sr, lowHz, 0.7071f); lastLow = lowHz; }
    if (std::abs (brightDb - lastBright) > 0.05f)
    { *shelf.state = *Coeffs::makeHighShelf (sr, 8000.f, 0.7071f, juce::Decibels::decibelsToGain (brightDb)); lastBright = brightDb; }

    // Muc do cua tung giong
    float tg[8];
    const bool hA = get ("hAbove") > 0.5f, hB = get ("hBelow") > 0.5f;
    tg[0] = hA ? levelBase[0] : 0.f;  tg[1] = hA ? levelBase[1] : 0.f;
    tg[2] = hB ? levelBase[2] : 0.f;  tg[3] = hB ? levelBase[3] : 0.f;
    tg[4] = get ("octUp") > 0.5f ? levelBase[4] : 0.f;
    tg[5] = get ("octDn") > 0.5f ? levelBase[5] : 0.f;
    tg[6] = levelBase[6] * juce::jmin (1.f, size * 2.f);
    tg[7] = levelBase[7] * juce::jmax (0.f, size * 2.f - 1.f);

    int active = 0;
    for (float g : tg) if (g > 0.01f) ++active;
    const float norm = 0.8f / std::sqrt ((float) juce::jmax (1, active));

    float gl[8], gr[8], extra[8];
    for (int v = 0; v < 8; ++v)
    {
        const float p = juce::jlimit (-1.f, 1.f, panBase[v] * spread * 1.4f);
        const float ang = (p + 1.f) * juce::MathConstants<float>::pi * 0.25f;
        gl[v] = std::cos (ang);
        gr[v] = std::sin (ang);
        extra[v] = timeMs[v] * 0.001f * (float) sr * human;
    }
    const float vibCents = human * 14.f;
    const float win = 0.045f * (float) sr;

    auto updateTargets = [&]()
    {
        const int* sc = scaleIdx == 0 ? kMajor : kMinor;
        int shift[8] = { 0, 0, 0, 0, 12, -12, 0, 0 };
        if (haveMidi)
        {
            const int nn = (int) std::lround (currentMidi);
            const int rel = (((nn - key) % 12) + 12) % 12;
            int d0 = 0, best = 99;
            for (int i = 0; i < 7; ++i)
            {
                int dist = std::abs (sc[i] - rel);
                dist = std::min (dist, 12 - dist);
                if (dist < best) { best = dist; d0 = i; }
            }
            auto sh = [&] (int steps)
            {
                const int idx = d0 + steps;
                const int oct = (int) std::floor ((double) idx / 7.0);
                const int m = ((idx % 7) + 7) % 7;
                return sc[m] + 12 * oct - sc[d0];
            };
            shift[0] = sh (kAbove[mode][0]);  shift[1] = sh (kAbove[mode][1]);
            shift[2] = sh (kBelow[mode][0]);  shift[3] = sh (kBelow[mode][1]);
        }
        for (int v = 0; v < 8; ++v)
        {
            const float semis = (float) shift[v] + detBase[v] * (0.3f + size) * 0.01f;
            voices[(size_t) v].targetRatio = std::exp2 (semis / 12.f);
        }
    };
    updateTargets();

    wetBuf.setSize (2, n, false, false, true);
    float* wl = wetBuf.getWritePointer (0);
    float* wr = wetBuf.getWritePointer (1);
    const float* inL = buffer.getReadPointer (0);
    const float* inR = numCh > 1 ? buffer.getReadPointer (1) : inL;
    const float tp = juce::MathConstants<float>::twoPi;

    for (int s = 0; s < n; ++s)
    {
        const float in = 0.5f * (inL[s] + inR[s]);
        ring[(size_t) rw] = in;
        rw = (rw + 1) & 4095;
        if (++hop >= 512) { hop = 0; detectPitch(); updateTargets(); }

        float l = 0.f, r = 0.f;
        for (int v = 0; v < 8; ++v)
        {
            auto& vo = voices[(size_t) v];
            vo.gain  += (tg[v] - vo.gain) * 0.002f;
            vo.ratio += (vo.targetRatio - vo.ratio) * 0.002f;
            vo.lfo   += lfoRate[v] / (float) sr;
            if (vo.lfo >= 1.f) vo.lfo -= 1.f;
            const float vib = std::exp2 (vibCents * std::sin (tp * vo.lfo) / 1200.f);
            float y = vo.ps.process (in, vo.ratio * vib, win, extra[v]);
            y *= vo.gain * norm;
            l += y * gl[v];
            r += y * gr[v];
        }
        wl[s] = l;
        wr[s] = r;
    }

    juce::dsp::AudioBlock<float> wb (wetBuf);
    juce::dsp::ProcessContextReplacing<float> ctx (wb);
    lowcut.process (ctx);
    shelf.process (ctx);

    if (rev > 0.01f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.75f; rp.damping = 0.5f; rp.width = 1.f;
        rp.wetLevel = rev * 0.45f; rp.dryLevel = 1.f; rp.freezeMode = 0.f;
        reverb.setParameters (rp);
        reverb.processStereo (wl, wr, n);
    }

    for (int ch = 0; ch < numCh; ++ch)
    {
        float* out = buffer.getWritePointer (ch);
        const float* w = wetBuf.getReadPointer (ch);
        for (int s = 0; s < n; ++s)
            out[s] = out[s] * dry + w[s] * outGain;
    }
}

juce::AudioProcessorEditor* ChoirMakerAudioProcessor::createEditor()
{
    return new ChoirMakerAudioProcessorEditor (*this);
}

void ChoirMakerAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void ChoirMakerAudioProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChoirMakerAudioProcessor();
}
