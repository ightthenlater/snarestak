#include "BuiltinSamples.h"
#include "TransientDetector.h" // Biquad

#include <random>

namespace shellshok
{

namespace
{
constexpr double twoPi = 6.283185307179586;

void normalize (juce::AudioBuffer<float>& b, float targetDb = -1.0f)
{
    float peak = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        peak = std::max (peak, b.getMagnitude (ch, 0, b.getNumSamples()));
    if (peak > 0.0f) b.applyGain (juce::Decibels::decibelsToGain (targetDb) / peak);
}

void fadeTail (juce::AudioBuffer<float>& b, double fs, double fadeSec = 0.02)
{
    const int len = b.getNumSamples();
    const int f = std::min (len, (int) (fadeSec * fs));
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        b.applyGainRamp (ch, len - f, f, 1.0f, 0.0f);
}

// ---- close drums -------------------------------------------------------------------

struct ToneRecipe
{
    double f0, fStart, pitchTau, decay;        // main membrane mode
    double m2Ratio, m2Gain, m2Decay;           // second (inharmonic) mode
    double clickGain, clickDecay, clickHp;     // stick / beater impact
    double noiseGain, noiseDecay, noiseLp;     // shell + air
    double drive, length;
};

juce::AudioBuffer<float> renderTone (const ToneRecipe& r, double fs, unsigned seed)
{
    const int len = (int) (r.length * fs);
    juce::AudioBuffer<float> out (2, len);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    Biquad clickHp, noiseLp;
    clickHp.setHighpass (fs, r.clickHp, 0.7071);
    noiseLp.setLowpass (fs, std::min (r.noiseLp, fs * 0.45), 0.7071);

    double ph1 = 0.0, ph2 = 0.0;
    auto* L = out.getWritePointer (0);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / fs;
        const double f = r.f0 + (r.fStart - r.f0) * std::exp (-t / r.pitchTau);
        ph1 += twoPi * f / fs;
        ph2 += twoPi * f * r.m2Ratio / fs;
        // slightly curved decay: holds a little, then falls (sounds less "synthy" than pure exp)
        const double env1 = std::exp (-t / r.decay) * (1.0 + 0.6 * std::exp (-t / (r.decay * 0.25)));
        const double body = std::sin (ph1) * env1 + r.m2Gain * std::sin (ph2) * std::exp (-t / r.m2Decay);
        const float n = uni (rng);
        const double click = r.clickGain * clickHp.process (n) * std::exp (-t / r.clickDecay);
        const double air = r.noiseGain * noiseLp.process (n) * std::exp (-t / r.noiseDecay);
        double x = (body + click + air) * std::min (1.0, t / 0.0002);
        x = std::tanh (r.drive * x) / std::tanh (r.drive);
        L[i] = (float) x;
    }
    out.copyFrom (1, 0, out, 0, 0, len);
    fadeTail (out, fs);
    normalize (out);
    return out;
}

juce::AudioBuffer<float> synthSnareCrack (double fs, unsigned seed, double f0 = 215.0, double wireDecay = 0.15)
{
    const int len = (int) (0.55 * fs);
    juce::AudioBuffer<float> out (2, len);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    Biquad hp1, hp2, lp, stickHp;
    hp1.setHighpass (fs, 1800.0, 0.7071);
    hp2.setHighpass (fs, 1800.0, 0.7071);
    lp.setLowpass (fs, std::min (9500.0, fs * 0.45), 0.7071);
    stickHp.setHighpass (fs, 1000.0, 0.7071);
    double ph1 = 0, ph2 = 0;
    auto* L = out.getWritePointer (0);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / fs;
        const double f = f0 + (f0 * 1.4 - f0) * std::exp (-t / 0.006);
        ph1 += twoPi * f / fs;
        ph2 += twoPi * f * 1.72 / fs;
        const double body = std::sin (ph1) * std::exp (-t / 0.08) + 0.45 * std::sin (ph2) * std::exp (-t / 0.05);
        const float n = uni (rng);
        const double wires = 1.1 * lp.process (hp2.process (hp1.process (n))) * std::exp (-t / wireDecay);
        const double stick = 0.9 * stickHp.process (n) * std::exp (-t / 0.0025);
        double x = (body + wires + stick) * std::min (1.0, t / 0.00015);
        x = std::tanh (1.4 * x) / std::tanh (1.4);
        L[i] = (float) x;
    }
    out.copyFrom (1, 0, out, 0, 0, len);
    fadeTail (out, fs);
    normalize (out);
    return out;
}

juce::AudioBuffer<float> synthesizeClose (int drum, double fs)
{
    switch (drum)
    {
        case 0: // kick: big pitch drop, beater click, short air
            return renderTone ({ 52.0, 165.0, 0.028, 0.11,  2.2, 0.12, 0.03,  0.55, 0.0018, 2500.0,  0.10, 0.02, 3000.0,  2.6, 0.60 }, fs, 11u);
        case 1:
            return synthSnareCrack (fs, 22u);
        case 2: // rack tom
            return renderTone ({ 148.0, 182.0, 0.045, 0.16,  1.58, 0.35, 0.07,  0.45, 0.0020, 1500.0,  0.08, 0.04, 4000.0,  1.7, 0.90 }, fs, 33u);
        default: // floor tom
            return renderTone ({ 86.0, 110.0, 0.060, 0.22,  1.60, 0.32, 0.10,  0.40, 0.0025, 1200.0,  0.08, 0.05, 3000.0,  1.8, 1.20 }, fs, 44u);
    }
}

// ---- room: a small Schroeder reverb, decorrelated per side -------------------------

struct Comb
{
    std::vector<float> buf; int pos = 0; float fb = 0.0f, damp = 0.3f, store = 0.0f;
    void init (int n, float feedback, float damping) { buf.assign ((size_t) std::max (1, n), 0.0f); fb = feedback; damp = damping; }
    float process (float x)
    {
        const float y = buf[(size_t) pos];
        store = y * (1.0f - damp) + store * damp;
        buf[(size_t) pos] = x + store * fb;
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
};

struct Allpass
{
    std::vector<float> buf; int pos = 0; float g = 0.5f;
    void init (int n, float gain) { buf.assign ((size_t) std::max (1, n), 0.0f); g = gain; }
    float process (float x)
    {
        const float b = buf[(size_t) pos];
        const float y = -x + b;
        buf[(size_t) pos] = x + b * g;
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
};

juce::AudioBuffer<float> makeRoom (const juce::AudioBuffer<float>& close, double fs, double rt60, double tailSec)
{
    const int inLen = close.getNumSamples();
    const int len = inLen + (int) (tailSec * fs);
    juce::AudioBuffer<float> out (2, len);
    out.clear();

    const double combMs[2][4] = { { 29.7, 37.1, 41.1, 43.7 }, { 31.3, 35.9, 42.7, 45.1 } };
    const double apMs[2][2]   = { { 5.0, 1.7 }, { 5.3, 1.9 } };
    const int predelay = (int) (0.009 * fs);

    for (int ch = 0; ch < 2; ++ch)
    {
        Comb combs[4];
        Allpass aps[2];
        for (int k = 0; k < 4; ++k)
        {
            const double d = combMs[ch][k] * 0.001;
            const float g = (float) std::pow (10.0, -3.0 * d / rt60);
            combs[k].init ((int) (d * fs), g, 0.35f);
        }
        for (int k = 0; k < 2; ++k) aps[k].init ((int) (apMs[ch][k] * 0.001 * fs), 0.5f);
        Biquad hp, lp;
        hp.setHighpass (fs, 90.0, 0.7071);
        lp.setLowpass (fs, std::min (6500.0, fs * 0.45), 0.7071);

        const float* in = close.getReadPointer (ch);
        float* o = out.getWritePointer (ch);
        for (int i = 0; i < len; ++i)
        {
            const int src = i - predelay;
            const float x = (src >= 0 && src < inLen) ? in[src] * 0.25f : 0.0f;
            float y = 0.0f;
            for (auto& c : combs) y += c.process (x);
            for (auto& a : aps) y = a.process (y);
            y = lp.process (hp.process (y));
            // a little of the direct sound, pushed back, so the room still has a transient
            const float direct = (i < inLen) ? in[i] * 0.18f : 0.0f;
            o[i] = y + direct;
        }
    }
    fadeTail (out, fs, 0.05);
    normalize (out);
    return out;
}

struct LegacySnare { const char* name; double f0, wireDecay; };
constexpr LegacySnare legacy[] = { { "Crack", 215.0, 0.13 }, { "Fat", 172.0, 0.22 }, { "Tight", 265.0, 0.08 }, { "Rimshot", 440.0, 0.06 } };
} // namespace

juce::AudioBuffer<float> synthesizeDrum (int drumIndex, bool room, double fs)
{
    auto close = synthesizeClose (juce::jlimit (0, 3, drumIndex), fs);
    if (! room) return close;
    const double rt60[] = { 0.55, 0.65, 0.75, 0.85 };
    return makeRoom (close, fs, rt60[juce::jlimit (0, 3, drumIndex)], 0.7);
}

int getNumSynthSnares() { return (int) std::size (legacy); }

juce::String getSynthSnareName (int index)
{
    return legacy[juce::jlimit (0, getNumSynthSnares() - 1, index)].name;
}

juce::AudioBuffer<float> makeSynthSnare (int index, double fs)
{
    const auto& l = legacy[juce::jlimit (0, getNumSynthSnares() - 1, index)];
    return synthSnareCrack (fs, (unsigned) (index + 1) * 7919u, l.f0, l.wireDecay);
}

} // namespace shellshok
