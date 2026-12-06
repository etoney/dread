// StepSequencer.h — Torment's STEP SEQUENCER (1.15.0), ported from Possessed's.
// Eight lanes over the same 16 steps, tempo-synced to the DAW (free-runs at the host tempo when stopped):
//   GATE    (the original Torment gate: unlit steps drop the volume by DEPTH)
//   PAN     (bounce the sound between the speakers)
//   FILTER  (a resonant low-pass per step)
//   PITCH   (re-pitch the drone, sub and metal +-12 semitones per step)
//   DRONE   (hand a step to another DRONE TYPE; empty steps play the type set on the DRONE plate)
//   CHANCE  (how likely each step is to fire)
//   RATCHET (retrigger the step 2-4 times)
//   REVERSE (lit steps play the moment just before them backwards)
// plus SWING (delays every second step) and STEPS (pattern length).
// With the sequencer OFF (the default) Torment renders exactly as before. Framework-free (no JUCE).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dread
{
struct SeqParams
{
    bool on = false;
    int steps = 16;                       // pattern length 1..16
    float swing = 0.0f;                   // 0..1: every second step starts later (1 = 3:1)
    std::array<float, 16> pan    {};      // -1 (left) .. +1 (right)
    std::array<float, 16> cut    {};      // FILTER lane, 0 (dark) .. 1 (open)
    std::array<float, 16> pitch  {};      // semitones, -12 .. +12
    std::array<float, 16> chance {};      // 0 .. 1
    std::array<int, 16>   drone  {};      // 0 = as set, else drone type + 1
    std::array<int, 16>   ratchet {};     // 1 .. 4
    uint16_t reverse = 0;                 // REVERSE lane
    SeqParams() { cut.fill (1.0f); chance.fill (1.0f); ratchet.fill (1); }
};

struct SeqStep
{
    int step = 0;           // 0..steps-1
    long long index = 0;    // absolute step count (CHANCE rolls the same way at the same song position)
    double phase = 0;       // 0..1 through the step
    double lenSamples = 1;  // this step's length (swing makes odd and even steps differ)
    bool fires = true;      // CHANCE said yes
};

// Where the step grid is at song position 'beat' (quarter notes). rate: 0 1/8, 1 1/16, 2 1/32, 3 1/16T (the GATE RATE menu).
// With swing 0 and 16 steps this is the original gate's step = floor (beat / len) & 15.
inline SeqStep seqStepAt (const SeqParams& p, int rate, double beat, double bpm, double sr)
{
    static constexpr double stepBeats[4] = { 0.5, 0.25, 0.125, 1.0 / 6.0 };
    const double len = stepBeats[std::clamp (rate, 0, 3)];
    const double s = 0.5 * (double) std::clamp (p.swing, 0.0f, 1.0f);
    SeqStep sp;
    double lenBeats = len;
    if (s <= 0.0)
    {
        const double fl = std::floor (beat / len);
        sp.index = (long long) fl;
        sp.phase = (beat - fl * len) / len;
    }
    else
    {
        const double pair = 2.0 * len, first = len * (1.0 + s);
        const long long pi = (long long) std::floor (beat / pair);
        const double inPair = beat - (double) pi * pair;
        if (inPair < first) { sp.index = pi * 2;     lenBeats = first;           sp.phase = inPair / first; }
        else                { sp.index = pi * 2 + 1; lenBeats = len * (1.0 - s); sp.phase = (inPair - first) / lenBeats; }
    }
    sp.phase = std::clamp (sp.phase, 0.0, 0.999999);
    sp.lenSamples = std::max (1.0, lenBeats * 60.0 / bpm * sr);
    const int steps = std::clamp (p.steps, 1, 16);
    sp.step = (int) (((sp.index % steps) + steps) % steps);
    const float ch = p.chance[(size_t) sp.step];
    if (ch < 0.999f)
    {
        // a fixed roll per absolute step, so a bounce renders the same way every time
        uint64_t z = (uint64_t) sp.index + 0x9E3779B97F4A7C15ull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        sp.fires = (float) (z >> 40) * (1.0f / 16777216.0f) < ch;
    }
    return sp;
}

// The lanes that work on the mixed sound (RATCHET, REVERSE, FILTER, PAN). Runs where the GATE always ran:
// after the distortion, before wobble, delay and reverb, so the echoes and the room ring on between the steps.
class SeqFx
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        histSize = std::max (4, (int) (sr * 6.5));
        hl.assign ((size_t) histSize, 0.0f); hr.assign ((size_t) histSize, 0.0f); hw = 0;
        xfadeCoef = 1.0f - std::exp (-1.0f / (float) (sr * 0.006));
        smoothC   = 1.0f - std::exp (-1.0f / (float) (sr * 0.003));
        panS = 0.0f; cutS = 1.0f; rtMix = 0.0f; filtCount = 0;
        for (auto& f : filt) f = {};
    }

    // RATCHET / REVERSE: the step's sound retriggered 2-4 times, and/or played backwards
    void ratchetReverse (const SeqParams& p, const SeqStep& sp, bool live, float& a, float& b)
    {
        hl[(size_t) hw] = a; hr[(size_t) hw] = b; if (++hw >= histSize) hw = 0;
        const int n = live ? std::clamp (p.ratchet[(size_t) sp.step], 1, 4) : 1;
        const bool rev = live && ((p.reverse >> sp.step) & 1u);
        rtMix += (((n > 1 || rev) ? 1.0f : 0.0f) - rtMix) * xfadeCoef;
        if (rtMix <= 1e-4f) return;
        const double L = sp.lenSamples, pos = sp.phase * L;
        const double S = L / (double) n;                         // one retrigger
        const int k = std::min (n - 1, (int) (pos / S));
        const double inSub = pos - (double) k * S;
        // forwards: replay the step's first slice; backwards: the slice just before the step, reversed
        double d = rev ? pos + inSub : (double) k * S;
        d = std::clamp (d, 0.0, (double) histSize - 4.0);
        float ra, rb; read ((double) hw - 1.0 - d, ra, rb);
        const double fade = std::min (sr * 0.003, S * 0.25);
        const float win = (float) std::min ({ 1.0, inSub / fade, (S - inSub) / fade });
        a += (ra * win - a) * rtMix; b += (rb * win - b) * rtMix;
    }

    // FILTER then PAN
    void filterPan (const SeqParams& p, const SeqStep& sp, bool live, float& a, float& b)
    {
        {
            const float target = live ? std::clamp (p.cut[(size_t) sp.step], 0.0f, 1.0f) : 1.0f;
            cutS += (target - cutS) * smoothC;
            const float wet = std::clamp ((1.0f - cutS) / 0.04f, 0.0f, 1.0f);
            if (wet > 1e-4f || filt[0].active)
            {
                if (filtCount-- <= 0)
                {
                    filtCount = 7;
                    const float hz = 80.0f * std::pow (16000.0f / 80.0f, cutS);
                    for (auto& f : filt) f.set (sr, hz, 2.2f);
                }
                const float fa = filt[0].lp (a), fb = filt[1].lp (b);
                a += (fa - a) * wet; b += (fb - b) * wet;
                filt[0].active = filt[1].active = wet > 1e-4f;
                if (! filt[0].active) { filt[0].reset(); filt[1].reset(); }
            }
        }
        {
            const float target = live ? std::clamp (p.pan[(size_t) sp.step], -1.0f, 1.0f) : 0.0f;
            panS += (target - panS) * smoothC;
            if (std::abs (panS) > 1e-4f)
            {
                // the far side folds in, so nothing is lost
                const float r = std::max (0.0f, panS), l = std::max (0.0f, -panS);
                const float na = a * (1.0f - r) + b * l, nb = b * (1.0f - l) + a * r;
                const float g = 1.0f / (1.0f + 0.29f * std::abs (panS));
                a = na * g; b = nb * g;
            }
        }
    }

private:
    void read (double pos, float& a, float& b) const
    {
        while (pos < 0.0) pos += (double) histSize;
        const double fl = std::floor (pos);
        const int i0 = (int) fl % histSize, i1 = (i0 + 1) % histSize;
        const float f = (float) (pos - fl);
        a = hl[(size_t) i0] + (hl[(size_t) i1] - hl[(size_t) i0]) * f;
        b = hr[(size_t) i0] + (hr[(size_t) i1] - hr[(size_t) i0]) * f;
    }

    struct LP // TPT state-variable low-pass
    {
        float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0; bool active = false;
        void set (double rate, float hz, float q)
        {
            hz = std::clamp (hz, 20.0f, (float) rate * 0.45f);
            const float g = std::tan (3.14159265f * hz / (float) rate), k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() { ic1 = ic2 = 0; }
        float lp (float x)
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
            return v2;
        }
    };

    double sr = 48000;
    std::vector<float> hl, hr; int histSize = 4, hw = 0;
    float xfadeCoef = 0.01f, smoothC = 0.01f, panS = 0.0f, cutS = 1.0f, rtMix = 0.0f; int filtCount = 0;
    std::array<LP, 2> filt;
};
} // namespace dread
