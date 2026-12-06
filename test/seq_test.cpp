// STEP SEQUENCER checks (no JUCE):
//  1. sequencer ON with every lane left neutral renders bit-identically to OFF (so the switch alone changes nothing)
//  2. every lane, alone and all together, stays finite and under full scale
//  3. worst case CPU: a DRONE lane with 16 different drone types under 8 held notes
#include "DreadEngine.h"
#include <chrono>
#include <cstdio>

using namespace dread;

static std::vector<float> render (const Params& p, int notes = 2, double secs = 6.0, double sr = 48000.0)
{
    Engine e; e.prepare (sr, 256); e.params = p;
    const int n = (int) (secs * sr);
    std::vector<float> out ((size_t) n * 2);
    std::vector<float> L (256), R (256);
    for (int k = 0; k < notes; ++k) e.noteOn (36 + k * 7, 0.9f);
    for (int pos = 0; pos < n; pos += 256)
    {
        const int m = std::min (256, n - pos);
        if (pos >= (int) (secs * 0.8 * sr) && pos < (int) (secs * 0.8 * sr) + 256) e.allNotesOff();
        e.process (L.data(), R.data(), m, 120.0, -1.0);
        for (int i = 0; i < m; ++i) { out[(size_t) (pos + i) * 2] = L[(size_t) i]; out[(size_t) (pos + i) * 2 + 1] = R[(size_t) i]; }
    }
    return out;
}

static bool sane (const std::vector<float>& v, const char* what)
{
    float peak = 0; bool finite = true; double sum = 0;
    for (float x : v) { finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); sum += (double) x * x; }
    const bool ok = finite && peak < 1.0f && sum > 1e-3;
    std::printf ("[%s] %-28s peak %.3f rms %.4f\n", ok ? "PASS" : "FAIL", what, peak, std::sqrt (sum / (double) v.size()));
    return ok;
}

int main()
{
    bool ok = true;
    Params base; base.droneType = kDroneChoir; base.gateDepth = 0.0f;
    {
        Params on = base; on.seq.on = true;
        ok = (render (base) == render (on)) && ok;
        std::printf ("[%s] seq ON with neutral lanes == OFF\n", ok ? "PASS" : "FAIL");
    }
    Params p = base; p.seq.on = true;
    struct Case { const char* name; void (*set) (SeqParams&, Params&); };
    const Case cases[] = {
        { "GATE", [] (SeqParams&, Params& x) { x.gateDepth = 1.0f; } },
        { "PAN", [] (SeqParams& s, Params&) { for (int i = 0; i < 16; ++i) s.pan[(size_t) i] = (i & 1) ? 1.0f : -1.0f; } },
        { "FILTER", [] (SeqParams& s, Params&) { for (int i = 0; i < 16; ++i) s.cut[(size_t) i] = (float) (i % 5) / 4.0f; } },
        { "PITCH", [] (SeqParams& s, Params&) { for (int i = 0; i < 16; ++i) s.pitch[(size_t) i] = (float) ((i * 7) % 25 - 12); } },
        { "DRONE", [] (SeqParams& s, Params&) { for (int i = 0; i < 16; ++i) s.drone[(size_t) i] = (i % 4 == 0) ? 0 : 1 + (i * 5) % kNumDroneTypes; } },
        { "CHANCE", [] (SeqParams& s, Params& x) { x.gateDepth = 1.0f; s.chance.fill (0.4f); } },
        { "RATCHET", [] (SeqParams& s, Params&) { for (int i = 0; i < 16; ++i) s.ratchet[(size_t) i] = 1 + i % 4; } },
        { "REVERSE", [] (SeqParams& s, Params&) { s.reverse = 0b0101010101010101; } },
        { "SWING + 7 STEPS", [] (SeqParams& s, Params& x) { x.gateDepth = 1.0f; s.swing = 1.0f; s.steps = 7; } },
    };
    Params all = p;
    for (const auto& c : cases)
    {
        Params x = p; c.set (x.seq, x); c.set (all.seq, all);
        ok = sane (render (x), c.name) && ok;
    }
    ok = sane (render (all), "ALL LANES") && ok;
    for (double sr : { 44100.0, 96000.0 }) ok = sane (render (all, 3, 3.0, sr), sr > 50000 ? "ALL LANES @96k" : "ALL LANES @44.1k") && ok;

    // worst case CPU: 16 different drone types in the lane, 8 voices
    {
        Params x = p; x.droneType = 0;
        for (int i = 0; i < 16; ++i) x.seq.drone[(size_t) i] = i + 2;
        const auto t0 = std::chrono::steady_clock::now();
        const auto v = render (x, 8, 10.0);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        ok = sane (v, "16 DRONE TYPES x 8 VOICES") && ok;
        std::printf ("       rendered 10 s in %.2f s (%.0f%% of one core)\n", el, el * 10.0);
        Params y = base; y.droneType = kDroneChoir;
        const auto t1 = std::chrono::steady_clock::now();
        render (y, 8, 10.0);
        const double el1 = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
        std::printf ("       (same 8 voices with the sequencer off: %.2f s)\n", el1);
    }
    std::printf (ok ? "ALL PASS\n" : "SOME FAILED\n");
    return ok ? 0 : 1;
}
