// Checks every DRONE TYPE: renders it (drone only, effects off), checks it's finite and stable at extreme
// settings and pitches, and that its loudness sits near the Classic drone's. Optionally writes one wav per type.
//   torment_drone_types_test [outdir]
#include "DreadEngine.h"
#include <cstdio>
#include <string>

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    uint32_t n = (uint32_t) L.size(), db = n * 4, riff = 36 + db, fl = 16, rate = (uint32_t) sr, bps = (uint32_t) sr * 4;
    uint16_t fm = 1, ch = 2, al = 4, bits = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&fl, 4, 1, f);
    std::fwrite (&fm, 2, 1, f); std::fwrite (&ch, 2, 1, f); std::fwrite (&rate, 4, 1, f); std::fwrite (&bps, 4, 1, f);
    std::fwrite (&al, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&db, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t s[2] = { (int16_t) (dread::clampf (L[i], -1, 1) * 32767), (int16_t) (dread::clampf (R[i], -1, 1) * 32767) };
        std::fwrite (s, 2, 2, f);
    }
    std::fclose (f);
}

struct Result { float rms = 0, peak = 0; bool finite = true; std::vector<float> L, R; };

static Result render (int type, std::vector<int> notes, float seconds, float twist, float fold, float dread, float sr = 48000.0f)
{
    dread::Engine e; const int B = 256; e.prepare (sr, B);
    auto& p = e.params;
    p.droneType = type; p.droneLevel = 0.8f; p.droneDetune = twist; p.droneFold = fold; p.droneSub = 0.3f;
    p.metalLevel = 0; p.airLevel = 0; p.dread = dread; p.torment = 0; p.ringMix = 0; p.wobble = 0; p.delayMix = 0; p.reverbMix = 0;
    p.cutoff = 16000; p.resonance = 0; p.envAmount = 0; p.attack = 0.05f; p.decay = 1; p.sustain = 1; p.release = 0.5f;
    for (int n : notes) e.noteOn (n, 0.8f);
    Result r; std::vector<float> l (B), rr (B); double sum = 0; size_t cnt = 0;
    const int blocks = (int) (seconds * sr / B);
    for (int b = 0; b < blocks; ++b)
    {
        e.process (l.data(), rr.data(), B, 100, -1);
        for (int i = 0; i < B; ++i)
        {
            if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (rr[(size_t) i])) r.finite = false;
            r.peak = std::max (r.peak, std::max (std::abs (l[(size_t) i]), std::abs (rr[(size_t) i])));
            if (b * B > (int) sr) { sum += l[(size_t) i] * l[(size_t) i] + rr[(size_t) i] * rr[(size_t) i]; cnt += 2; }
            r.L.push_back (l[(size_t) i]); r.R.push_back (rr[(size_t) i]);
        }
    }
    r.rms = (float) std::sqrt (sum / (double) std::max<size_t> (1, cnt));
    return r;
}

int main (int argc, char** argv)
{
    int failures = 0;
    const auto ref = render (0, { 45 }, 6.0f, 0.35f, 0.2f, 0.3f);
    std::printf ("%-22s rms %.4f\n", dread::droneTypeName (0), ref.rms);
    for (int t = 1; t < dread::kNumDroneTypes; ++t)
    {
        const auto r = render (t, { 45 }, 6.0f, 0.35f, 0.2f, 0.3f);
        const float db = 20.0f * std::log10 (r.rms / ref.rms);
        bool ok = r.finite && std::abs (db) < 4.0f;
        // torture: every knob at max, low + high notes, 96 kHz
        for (auto notes : { std::vector<int> { 24, 31 }, std::vector<int> { 84, 96 } })
            for (float sr : { 44100.0f, 96000.0f })
            {
                const auto x = render (t, notes, 3.0f, 1.0f, 1.0f, 1.0f, sr);
                if (! x.finite || x.rms < 1e-5f) { ok = false; std::printf ("   torture fail note %d sr %.0f finite %d rms %g\n", notes[0], sr, x.finite, x.rms); }
            }
        std::printf ("[%s] %-22s rms %.4f (%+.1f dB vs Classic) peak %.3f  -> gain fix x%.2f\n",
                     ok ? "PASS" : "FAIL", dread::droneTypeName (t), r.rms, db, r.peak, ref.rms / std::max (1e-6f, r.rms));
        if (! ok) ++failures;
        if (argc > 1)
        {
            const auto demo = render (t, { 45 }, 8.0f, 0.45f, 0.2f, 0.35f);
            char name[256]; std::snprintf (name, sizeof name, "%s/drone_%02d.wav", argv[1], t);
            writeWav (name, demo.L, demo.R, 48000);
        }
    }
    std::printf ("%d failure(s)\n", failures);
    return failures;
}
