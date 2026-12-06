// DroneTypes.h — the DRONE TYPE selector: 16 extra synthesized drone / texture engines.
// Type 0 ("Classic Saws") is the original Torment drone and lives in Voice::render, untouched,
// so every existing session and preset sounds exactly the same. Everything here is synthesized:
// no samples. Framework-free like DreadEngine.h.
//
// Each engine reads three things besides pitch:
//   twist  = the DRONE "TWIST" knob (was DETUNE): each type's own "make it more wrong" control
//   dread  = the TORMENT macro (0..1): pushes every type further toward unstable / sick
//   time   = seconds since the note started, for slow evolutions
#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace dread
{
enum DroneType
{
    kDroneClassic = 0, kDroneGrave, kDronePulse, kDroneHull, kDroneBowedRust, kDroneMachine, kDroneRitual, kDroneChoir, kDroneThroat, kDroneWraith, kDroneVoid, kDroneBoneFlute, kDroneAbyss, kDroneDescent, kDroneGlass, kDroneLocust, kDroneRadio,
    kNumDroneTypes
};

inline const char* droneTypeName (int t)
{
    static const char* const names[kNumDroneTypes] = {
        "Classic Saws", "Grave Pressure", "Dread Pulse", "Hull Groan", "Bowed Rust", "Dying Machine", "Ritual Hum", "Choir of the Damned", "Throat of Hell", "Wraith Wail", "Void Breath", "Bone Flute", "Abyss Cluster", "Endless Descent", "Glass Specter", "Locust Swarm", "Dead Radio" };
    return (t >= 0 && t < kNumDroneTypes) ? names[t] : names[0];
}

// Two-pole resonator (modal filter), peak gain roughly normalised
struct Reso2
{
    float b1 = 0, b2 = 0, g = 0, y1 = 0, y2 = 0;
    void set (float f, float decaySec, float sr)
    {
        f = clampf (f, 10.0f, sr * 0.45f);
        const float r = std::exp (-1.0f / (std::max (0.002f, decaySec) * sr));
        const float w = kTwoPi * f / sr;
        b1 = 2.0f * r * std::cos (w); b2 = -r * r;
        g  = (1.0f - r) * 2.0f * std::max (0.02f, std::sin (w));
    }
    float tick (float x) { const float y = g * x + b1 * y1 + b2 * y2; y2 = y1; y1 = y; return y; }
    void reset() { y1 = y2 = 0; }
};

class DroneBank
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        lineA.init ((int) (sr / 12.0f) + 8); lineB.init ((int) (sr / 12.0f) + 8);
    }

    // Called when the voice starts from silence; 'seed' is fixed per key (same key = same sound).
    void start (uint32_t seed, bool fresh)
    {
        rng = Rng (seed);
        for (auto& x : rnd) x = rng.uni();
        if (! fresh) return;
        t = 0; ctl = 0; flip = false; glide = 0; glideTgt = 0; nextJump = 0.3f; glide2 = 0; glideTgt2 = 0; nextJump2 = 1.1f;
        shep = 0; pulsePh = 0; burst = 0; creak = 0; hold = 0; holdCount = 0; dropT = 0;
        for (auto& p : ph) p = rng.uni();
        for (auto& d : dr) d.reset();
        for (size_t k = 0; k < sawA.size(); ++k) { sawA[k].phase = rng.uni(); sawB[k].phase = sawA[k].phase + 0.15f; if (sawB[k].phase >= 1) sawB[k].phase -= 1; }
        for (auto& m : modes) m.reset();
        for (auto& f : flt) f.reset();
        lineA.clear(); lineB.clear();
        lp1 = lp2 = lp4 = 0; lp3 = 1;
    }

    // Renders one stereo sample of drone type 'type' (1..16) at pitch f.
    void tick (int type, float f, float twist, float dread, float& l, float& r)
    {
        const bool control = (ctl-- <= 0);
        if (control) ctl = 31;
        t += 1.0f / sr;
        switch (type)
        {
            case kDroneGrave:      grave (f, twist, dread, l, r); break;
            case kDroneBowedRust:  bowedRust (f, twist, dread, control, l, r); break;
            case kDroneChoir:      choir (f, twist, dread, control, l, r); break;
            case kDroneRitual:     ritual (f, twist, dread, l, r); break;
            case kDroneLocust:     locust (f, twist, dread, control, l, r); break;
            case kDroneHull:       hull (f, twist, dread, control, l, r); break;
            case kDronePulse:      pulse (f, twist, dread, l, r); break;
            case kDroneAbyss:      abyss (f, twist, dread, l, r); break;
            case kDroneDescent:    descent (f, twist, dread, l, r); break;
            case kDroneBoneFlute:  boneFlute (f, twist, dread, control, l, r); break;
            case kDroneRadio:      radio (f, twist, dread, control, l, r); break;
            case kDroneThroat:     throat (f, twist, dread, control, l, r); break;
            case kDroneMachine:    machine (f, twist, dread, l, r); break;
            case kDroneGlass:      glass (f, twist, dread, control, l, r); break;
            case kDroneVoid:       voidBreath (f, twist, dread, control, l, r); break;
            case kDroneWraith:     wraith (f, twist, dread, l, r); break;
            default: l = r = 0; break;
        }
        l *= kGain[type]; r *= kGain[type];
    }

    // Per-type level trims so every type sits near the Classic drone's loudness (measured by test/drone_types_test.cpp)
    static constexpr float kGain[kNumDroneTypes] = {
        1.0f, 1.2f, 0.834f, 2.122f, 2.146f, 0.907f, 0.419f, 0.355f, 0.712f, 0.966f, 2.291f, 6.417f, 0.875f, 0.986f, 1.426f, 4.139f, 0.944f };

private:
    // ---------- helpers
    float osc (int i, float hz) { float& p = ph[(size_t) i]; p += hz / sr; p -= std::floor (p); return std::sin (kTwoPi * p); }
    float noise() { return rng.bi(); }
    float slow (int i, float hz) { dr[(size_t) i].setRate (hz, sr); return dr[(size_t) i].tick (rng); }   // smooth random -1..1
    static float tanhSat (float x, float k) { return std::tanh (x * k) / std::tanh (k); }

    // GRAVE PRESSURE: near-infrasonic beating sines an octave under the note, a rumbling floor and slow pressure swells
    void grave (float f, float tw, float d, float& l, float& r)
    {
        const float beat = 0.25f + tw * 3.2f + d * 1.5f;
        const float swell = 0.6f + 0.4f * slow (0, 0.07f);
        const float s0 = osc (0, f * 0.5f), s1 = osc (1, f * 0.5f + beat), s2 = osc (2, f * 0.5f + beat * 1.13f);
        const float s3 = osc (3, f), s4 = osc (4, f + beat * 1.7f), s5 = osc (5, f * 2.0f + beat * 0.6f);
        lp1 += (noise() - lp1) * (70.0f / sr) * kTwoPi; lp2 += (lp1 - lp2) * (70.0f / sr) * kTwoPi;
        const float rumble = lp2 * 9.0f * (0.5f + 0.5f * swell);
        const float bl = 0.55f * s0 + 0.45f * s1 + 0.32f * s3 + 0.26f * s4 + 0.08f * s5;
        const float br = 0.55f * s0 + 0.45f * s2 + 0.32f * s3 + 0.26f * osc (6, f - beat * 1.4f) + 0.08f * s5;
        l = tanhSat ((bl * swell + rumble) * 0.7f, 1.6f);
        r = tanhSat ((br * swell + rumble) * 0.7f, 1.6f);
    }

    // BOWED RUST: a stick-slip bow catching and slipping on a rusted string / rail, ringing a half-harmonic,
    //   half-inharmonic modal body, with rust grains grinding under the bow
    void bowedRust (float f, float tw, float d, bool control, float& l, float& r)
    {
        static constexpr float ratio[6] = { 1.0f, 2.01f, 2.76f, 3.03f, 5.40f, 7.14f };
        static constexpr float dec[6]   = { 0.9f, 0.6f, 0.7f, 0.45f, 0.35f, 0.25f };
        const float press = 0.55f + 0.45f * slow (0, 0.18f + tw * 0.4f);
        if (control)
            for (int k = 0; k < 6; ++k) modes[(size_t) k].set (f * ratio[k] * (1.0f + 0.004f * (rnd[(size_t) k] - 0.5f)), dec[k], sr);
        // slip pulses: the bow's period jitters, and sometimes it skips (catches) a cycle
        const float jit = 1.0f + (tw * 0.03f + d * 0.02f) * slow (1, 9.0f);
        Saw& s = sawA[0]; const float prev = s.phase;
        float v = s.tick (f * jit / sr);
        if (s.phase < prev) { flip = rng.uni() < (0.04f + tw * 0.25f + d * 0.15f); }
        if (flip) v *= 0.15f;
        // rust grains: crackling bursts riding on the bow pressure
        if (rng.uni() < (40.0f + tw * 300.0f) / sr) burst = 1.0f;
        burst *= 0.995f;
        const float grain = noise() * burst * (0.4f + tw * 0.6f);
        const float exc = v * press * 0.6f + grain + noise() * 0.05f * press;
        float sl = 0, sr2 = 0;
        for (int k = 0; k < 6; ++k)
        {
            const float y = modes[(size_t) k].tick (exc);
            if (k & 1) sr2 += y; else sl += y;
            if (k == 0) { sl += y * 0.5f; sr2 += y * 0.5f; }
        }
        lp1 += (v * press - lp1) * 0.05f;
        l = tanhSat (sl * 0.9f + lp1 * 0.25f, 1.3f);
        r = tanhSat (sr2 * 0.9f + lp1 * 0.25f, 1.3f);
    }

    // CHOIR OF THE DAMNED: a low male choir of 6 detuned voices (with an octave below and a fifth that turns
    //   into a tritone as TWIST rises), moaning and sagging out of pitch, through morphing dark vowels
    void choir (float f, float tw, float d, bool control, float& l, float& r)
    {
        if (control)
        {
            const float v = 0.5f + 0.5f * slow (0, 0.05f + tw * 0.06f);    // vowel morph u -> o -> a
            static constexpr float U[3] = { 300, 870, 2240 }, O[3] = { 570, 840, 2410 }, A[3] = { 730, 1090, 2440 };
            for (int k = 0; k < 3; ++k)
            {
                const float fr = (v < 0.5f ? U[k] + (O[k] - U[k]) * v * 2.0f : O[k] + (A[k] - O[k]) * (v - 0.5f) * 2.0f) * 0.82f;
                flt[(size_t) k].set (fr * 0.98f, 7.0f + (float) k * 2.0f, sr);
                flt[(size_t) k + 3].set (fr * 1.03f, 7.0f + (float) k * 2.0f, sr);
            }
        }
        static constexpr float baseRatio[6] = { 1.0f, 1.0f, 1.0f, 0.5f, 0.5f, 1.5f };
        float vl = 0, vr = 0;
        for (int k = 0; k < 6; ++k)
        {
            float ratio = baseRatio[k];
            if (k == 5) ratio = tw > 0.5f ? 1.4142f : 1.5f;                   // fifth -> tritone
            const float spread = (rnd[(size_t) k] - 0.5f) * (10.0f + tw * 35.0f);
            const float moan   = slow (2 + k, 0.08f + 0.03f * (float) k) * (15.0f + tw * 60.0f + d * 80.0f) - (tw + d) * 20.0f;
            const float vib    = osc (k, 4.6f + rnd[(size_t) k]) * 12.0f;
            const float hz = f * ratio * centsToRatio (spread + moan + vib);
            const float s = sawA[(size_t) k].tick (hz / sr) * (k == 5 ? 0.5f : 1.0f);
            if (k & 1) vr += s; else vl += s;
        }
        const float breathL = noise() * 0.25f, breathR = noise() * 0.25f;
        const float xl = vl * 0.6f + vr * 0.25f + breathL, xr = vr * 0.6f + vl * 0.25f + breathR;
        l = flt[0].bp (xl) * 1.0f + flt[1].bp (xl) * 0.55f + flt[2].bp (xl) * 0.25f;
        r = flt[3].bp (xr) * 1.0f + flt[4].bp (xr) * 0.55f + flt[5].bp (xr) * 0.25f;
    }

    // RITUAL HUM: a transformer/mains-like harmonic hum on warped tape (wow + flutter), throbbing like a
    //   slow chant, with tape saturation, hiss and dropouts
    void ritual (float f, float tw, float d, float& l, float& r)
    {
        const float wowL = slow (0, 0.35f) * (6.0f + tw * 45.0f + d * 40.0f) + osc (12, 6.8f) * 4.0f;
        const float wowR = slow (1, 0.31f) * (6.0f + tw * 45.0f + d * 40.0f) + osc (13, 7.3f) * 4.0f;
        auto hum = [&] (int pi, float hz)
        {
            float& p = ph[(size_t) pi]; p += hz / sr; p -= std::floor (p);
            float s = 0;
            for (int k = 1; k <= 9; ++k)
            {
                if (hz * (float) k > sr * 0.45f) break;
                s += std::sin (kTwoPi * p * (float) k) * ((k & 1) ? 1.6f : 1.0f) / (float) k;
            }
            return s;
        };
        const float hl = hum (0, f * centsToRatio (wowL)), hr = hum (1, f * centsToRatio (wowR));
        const float chant = std::sin (kTwoPi * (0.42f + tw * 0.2f) * t);
        const float throb = 0.5f + 0.5f * chant * chant * chant * chant;
        // tape dropouts
        if (dropT <= 0 && rng.uni() < (0.1f + tw * 0.6f) / sr) dropT = 0.05f + rng.uni() * 0.2f;
        if (dropT > 0) dropT -= 1.0f / sr;
        lp3 += ((dropT > 0 ? 0.15f : 1.0f) - lp3) * 0.002f;
        const float hiss = (noise() - lp4) * 0.03f; lp4 += (noise() - lp4) * 0.5f;
        l = tanhSat (hl * 0.45f * throb * lp3, 1.8f) + hiss;
        r = tanhSat (hr * 0.45f * throb * lp3, 1.8f) + hiss;
    }

    // LOCUST SWARM: ten buzzing insects (band-limited pulse buzz + wingbeat flutter) circling and diving past,
    //   with chittering static
    void locust (float f, float tw, float d, bool control, float& l, float& r)
    {
        if (control) { flt[0].set (2600.0f, 0.9f, sr); flt[1].set (2900.0f, 0.9f, sr); flt[2].set (5000.0f, 0.7f, sr); }
        float bl = 0, br = 0;
        for (int k = 0; k < 10; ++k)
        {
            const float base = 1.4f + 2.2f * rnd[(size_t) k];
            const float dive = slow (k, 0.25f + 0.12f * (float) k) * (60.0f + tw * 500.0f + d * 300.0f);
            const float hz = clampf (f * base * centsToRatio (dive), 60.0f, sr * 0.2f);
            const float buzz = sawA[(size_t) k].tick (hz / sr) - sawB[(size_t) k].tick (hz / sr);
            const float wing = 0.55f + 0.45f * osc (k, 17.0f + 30.0f * rnd[(size_t) (k + 6) % 16]);
            const float near = 0.5f + 0.5f * slow (10 + (k % 6), 0.3f + 0.1f * (float) k);
            const float a = buzz * wing * near * near;
            const float pan = 0.5f + 0.45f * std::sin (kTwoPi * (rnd[(size_t) k] + t * (0.05f + 0.03f * (float) k)));
            bl += a * (1.0f - pan); br += a * pan;
        }
        if (rng.uni() < (150.0f + tw * 900.0f) / sr) burst = 1.0f;
        burst *= 0.97f;
        const float chit = flt[2].hp (noise()) * burst * 0.5f;
        l = tanhSat ((flt[0].bp (bl) * 1.2f + bl * 0.12f) * 0.5f + chit, 1.5f);
        r = tanhSat ((flt[1].bp (br) * 1.2f + br * 0.12f) * 0.5f + chit, 1.5f);
    }

    // HULL GROAN: a steel hull / tank under pressure an octave below the note: plate modes bending as stress
    //   rises and falls, with creaking stick-slip rivets
    void hull (float f, float tw, float d, bool control, float& l, float& r)
    {
        static constexpr float ratio[6] = { 1.0f, 1.59f, 2.14f, 2.65f, 3.91f, 5.40f };
        const float stress = 0.5f + 0.5f * slow (0, 0.12f + tw * 0.1f);
        if (control)
        {
            const float bend = slow (1, 0.06f + tw * 0.08f) * (80.0f + tw * 600.0f + d * 400.0f) - stress * 120.0f;
            for (int k = 0; k < 6; ++k) modes[(size_t) k].set (f * 0.5f * ratio[k] * centsToRatio (bend * (1.0f + 0.2f * (float) k)), 1.6f - 0.18f * (float) k, sr);
        }
        lp1 += (noise() - lp1) * 0.02f;
        float exc = lp1 * stress * stress * 60.0f;
        // creaks: short stick-slip impulse trains
        if (creak <= 0 && rng.uni() < (0.3f + tw * 2.0f + d) / sr) { creak = 0.15f + rng.uni() * 0.4f; pulsePh = 0; }
        if (creak > 0)
        {
            creak -= 1.0f / sr;
            pulsePh += (25.0f + 40.0f * rnd[0] + 20.0f * stress) / sr;
            if (pulsePh >= 1.0f) { pulsePh -= 1.0f; exc += 30.0f * (0.5f + rng.uni()); }
        }
        float sl = 0, sr2 = 0;
        for (int k = 0; k < 6; ++k)
        {
            const float y = modes[(size_t) k].tick (exc);
            sl += y * (k & 1 ? 0.5f : 1.0f); sr2 += y * (k & 1 ? 1.0f : 0.5f);
        }
        l = tanhSat (sl, 1.4f); r = tanhSat (sr2, 1.4f);
    }

    // DREAD PULSE: a throbbing sub pulse an octave down (each throb drops in pitch), uneven like a failing
    //   heart-machine, over a low growling bed
    void pulse (float f, float tw, float d, float& l, float& r)
    {
        const float rate = 0.55f + tw * 2.2f + d * 0.8f;
        pulsePh += rate * (1.0f + glide) / sr;
        if (pulsePh >= 1.0f) { pulsePh -= 1.0f; glide = (rng.uni() - 0.5f) * (0.05f + tw * 0.4f); }
        const float env = std::exp (-pulsePh * (3.0f + tw * 3.0f));
        const float hz = f * 0.5f * (1.0f + 1.2f * std::exp (-pulsePh * 25.0f));
        const float body = osc (0, hz) * env;
        const float bed = osc (1, f * 0.5f) * 0.22f + osc (2, f * 0.5f + 0.7f) * 0.15f;
        const float growl = tanhSat ((body + bed) * 2.2f, 2.0f) * 0.35f;
        const float top = osc (3, f) * env * 0.25f;
        l = body * 0.75f + bed + growl + top * 0.8f;
        r = body * 0.75f + bed + growl + top * 1.2f;
        l = tanhSat (l * 0.8f, 1.2f); r = tanhSat (r * 0.8f, 1.2f);
    }

    // ABYSS CLUSTER: seven voices piled on minor seconds and a tritone around the note, microtonally
    //   sour and beating (TWIST: quarter-tone smear -> wide semitone/tritone mess)
    void abyss (float f, float tw, float d, float& l, float& r)
    {
        static constexpr float semis[7] = { 0, 1, -1, 6, -12, 13, -11 };
        static constexpr float pan[7]   = { 0.5f, 0.2f, 0.8f, 0.35f, 0.5f, 0.9f, 0.1f };
        float bl = 0, br = 0;
        for (int k = 0; k < 7; ++k)
        {
            const float c = semis[k] * (0.35f + 0.65f * tw) * 100.0f + (rnd[(size_t) k] - 0.5f) * (10.0f + 30.0f * tw + 30.0f * d);
            const float hz = f * centsToRatio (c);
            float& p = ph[(size_t) k]; p += hz / sr; p -= std::floor (p);
            const float s = std::sin (kTwoPi * p) + 0.18f * std::sin (kTwoPi * p * 3.0f) + 0.08f * std::sin (kTwoPi * p * 2.0f);
            const float a = 0.55f + 0.45f * slow (k, 0.05f + 0.025f * (float) k);
            bl += s * a * (1.0f - pan[k]); br += s * a * pan[k];
        }
        l = tanhSat (bl * 0.45f, 1.3f); r = tanhSat (br * 0.45f, 1.3f);
    }

    // ENDLESS DESCENT: a Shepard-Risset glissando that falls forever and never arrives
    //   (TWIST = how fast it falls; TORMENT speeds it up)
    void descent (float f, float tw, float d, float& l, float& r)
    {
        const float speed = 0.02f + tw * 0.14f + d * 0.06f;      // octaves per second
        shep -= speed / sr; if (shep < 0) shep += 1.0f;
        float bl = 0, br = 0;
        for (int k = 0; k < 8; ++k)
        {
            float o = (float) k + shep * 1.0f; if (o >= 8.0f) o -= 8.0f;  // octave position 0..8, falling
            const float hz = f * 0.125f * std::pow (2.0f, o);
            const float x = (o - 4.0f) / 1.6f;
            const float a = std::exp (-0.5f * x * x);
            float& p = ph[(size_t) k]; p += hz / sr; p -= std::floor (p);
            const float s = (hz < sr * 0.4f) ? (std::sin (kTwoPi * p) + 0.25f * std::sin (kTwoPi * p * 2.0f)) * a : 0.0f;
            if (k & 1) { bl += s * 0.35f; br += s * 0.65f; } else { bl += s * 0.65f; br += s * 0.35f; }
        }
        // a second, detuned descent a tritone away for extra unease
        float b2 = 0;
        for (int k = 0; k < 6; ++k)
        {
            float o = (float) k * (8.0f / 6.0f) + shep * (8.0f / 6.0f) * 0.75f; o = std::fmod (o + 8.0f, 8.0f);
            const float hz = f * 0.1768f * std::pow (2.0f, o);
            const float x = (o - 4.0f) / 1.4f;
            float& p = ph[(size_t) (8 + k)]; p += hz / sr; p -= std::floor (p);
            b2 += (hz < sr * 0.4f) ? std::sin (kTwoPi * p) * std::exp (-0.5f * x * x) : 0.0f;
        }
        l = (bl + b2 * 0.18f * tw) * 0.55f; r = (br + b2 * 0.18f * tw) * 0.55f;
    }

    // BONE FLUTE: a breathy hollow pipe (noise-blown waveguide) that wavers, chokes and overblows
    void boneFlute (float f, float tw, float d, bool control, float& l, float& r)
    {
        const float gust   = 0.5f + 0.5f * slow (0, 0.2f + tw * 0.3f);
        const float waver  = slow (1, 3.0f + tw * 4.0f) * (5.0f + tw * 30.0f + d * 30.0f) + slow (2, 0.15f) * (10.0f + tw * 40.0f);
        const float over   = clampf (slow (3, 0.1f + tw * 0.15f) * 1.5f + tw - 0.6f, 0.0f, 1.0f);   // overblow to the octave
        if (control) { flt[0].set (f * 2.5f, 0.8f, sr); }
        const float hz = f * centsToRatio (waver);
        const float breath = noise() * (0.25f + 0.75f * gust);
        const float jet = flt[0].bp (breath);
        const float ya = lineA.read (sr / hz), yb = lineB.read (sr / (hz * 2.0f));
        lp1 += (ya - lp1) * 0.45f; lp2 += (yb - lp2) * 0.45f;
        lineA.push (std::tanh (jet * 0.35f + lp1 * (0.975f - over * 0.06f)));
        lineB.push (std::tanh (jet * 0.35f * over + lp2 * (0.90f + over * 0.08f)));
        const float tone = lp1 * (1.0f - over * 0.5f) + lp2 * over;
        const float air = breath * 0.06f;
        l = (tone * 1.2f + air) * gust; r = (tone * 1.2f - air) * gust;
    }

    // DEAD RADIO: shortwave static, a heterodyne whistle sweeping the dial, a fading carrier at the note,
    //   ghost voices muttering through the noise and dropouts
    void radio (float f, float tw, float d, bool control, float& l, float& r)
    {
        if (control)
        {
            const float sy = slow (2, 3.5f + tw * 3.0f);
            flt[0].set (1800.0f, 0.7f, sr);
            flt[1].set (500.0f + 350.0f * sy, 6.0f, sr);
            flt[2].set (1400.0f - 500.0f * sy, 7.0f, sr);
            flt[3].set (2200.0f, 0.7f, sr);
        }
        // choppy static: noise through a band, amplitude sample-and-held at ~30 Hz
        if (--holdCount <= 0) { holdCount = (int) (sr / (20.0f + 40.0f * rng.uni())); hold = 0.3f + 0.7f * rng.uni(); }
        const float statL = flt[0].bp (noise()) * hold, statR = flt[3].bp (noise()) * hold;
        // heterodyne whine sweeping the dial
        const float sweep = 0.5f + 0.5f * slow (0, 0.05f + tw * 0.25f + d * 0.2f);
        const float whine = osc (0, 300.0f + 2800.0f * sweep * sweep) * 0.1f;
        // carrier hum at the note, fading in and out
        const float fade = clampf (0.5f + 0.8f * slow (1, 0.12f), 0.0f, 1.0f);
        const float carrier = (osc (1, f) + 0.3f * osc (2, f * 3.0f) + 0.15f * osc (3, f * 0.5f)) * fade * 0.45f;
        // ghost voices: breathy formant mumbles in bursts
        const float talk = clampf (slow (3, 0.15f) + tw * 0.6f - 0.1f, 0.0f, 1.0f);
        const float syl  = std::max (0.0f, osc (4, 3.0f + 2.0f * rnd[2]));
        const float vn = noise() + 0.6f * sawA[0].tick (f * 1.5f / sr);
        const float ghost = (flt[1].bp (vn) + flt[2].bp (vn) * 0.6f) * syl * talk * 0.9f;
        if (dropT <= 0 && rng.uni() < (0.2f + tw * 0.8f) / sr) dropT = 0.03f + rng.uni() * 0.25f;
        if (dropT > 0) dropT -= 1.0f / sr;
        lp3 += ((dropT > 0 ? 0.05f : 1.0f) - lp3) * 0.01f;
        const float s = carrier + whine + ghost;
        l = tanhSat ((s + statL * 0.7f) * lp3, 1.4f);
        r = tanhSat ((s + statR * 0.7f) * lp3, 1.4f);
    }

    // THROAT OF HELL: a vocal-fry growl an octave down, with period doubling (every other pulse weaker),
    //   jittery glottis and huge, low demon formants
    void throat (float f, float tw, float d, bool control, float& l, float& r)
    {
        if (control)
        {
            const float o = 0.5f + 0.5f * slow (0, 0.07f);
            flt[0].set (330.0f + 120.0f * o, 5.0f, sr); flt[1].set (620.0f + 180.0f * o, 6.0f, sr); flt[2].set (1500.0f + 300.0f * o, 7.0f, sr);
            flt[3].set (345.0f + 120.0f * o, 5.0f, sr); flt[4].set (650.0f + 180.0f * o, 6.0f, sr); flt[5].set (1580.0f + 300.0f * o, 7.0f, sr);
        }
        const float jit = 1.0f + (0.01f + tw * 0.04f + d * 0.04f) * slow (1, 25.0f);
        const float hz = f * 0.5f * jit;
        const float before = sawA[0].phase;
        float pls = sawA[0].tick (hz / sr) - sawB[0].tick (hz / sr);
        if (sawA[0].phase < before) flip = ! flip;
        const float sub = 0.3f + tw * 0.65f;
        if (flip) pls *= 1.0f - sub;
        const float rasp = noise() * (0.2f + 0.3f * tw) * std::max (0.0f, pls);
        const float x = pls + rasp;
        l = flt[0].bp (x) * 1.0f + flt[1].bp (x) * 0.6f + flt[2].bp (x) * 0.3f + pls * 0.08f;
        r = flt[3].bp (x) * 1.0f + flt[4].bp (x) * 0.6f + flt[5].bp (x) * 0.3f + pls * 0.08f;
        l = tanhSat (l * 1.4f, 1.6f); r = tanhSat (r * 1.4f, 1.6f);
    }

    // DYING MACHINE: an FM motor drone with a wandering, non-harmonic gear ratio, a lurching rotation
    //   that sags and stalls, and a ring-modulated bearing whine
    void machine (float f, float tw, float d, float& l, float& r)
    {
        const float ratio = 1.4142f + slow (0, 0.03f) * (0.05f + tw * 0.4f + d * 0.3f);
        const float index = (1.2f + 2.2f * (0.5f + 0.5f * slow (1, 0.1f))) * (0.4f + tw * 0.8f);
        const float m = osc (0, f * ratio);
        float& pc = ph[1]; pc += f / sr; pc -= std::floor (pc);
        const float car = std::sin (kTwoPi * pc + index * m);
        const float rot = 2.0f + 5.0f * tw * (0.6f + 0.4f * slow (2, 0.07f));
        const float rp = osc (2, rot);
        const float lurch = 0.65f + 0.25f * rp + 0.1f * osc (3, rot * 2.0f);
        if (dropT <= 0 && rng.uni() < (0.05f + tw * 0.3f + d * 0.3f) / sr) dropT = 0.2f + rng.uni() * 0.5f;
        if (dropT > 0) dropT -= 1.0f / sr;
        lp3 += ((dropT > 0 ? 0.25f : 1.0f) - lp3) * 0.0005f;
        const float whine = osc (4, f * 0.5f) * osc (5, f * 2.97f) * 0.25f;
        const float s = (car * lurch + whine) * lp3;
        l = tanhSat (s * 0.6f + osc (6, f * 0.5f) * 0.15f, 1.5f);
        r = tanhSat (s * 0.6f + osc (7, f * 0.5f + 0.5f) * 0.15f, 1.5f);
    }

    // GLASS SPECTER: a phantom glass harmonica an octave up: wet-finger glass modes with twin partials
    //   shimmering against each other, each swelling in and out on its own
    void glass (float f, float tw, float d, bool control, float& l, float& r)
    {
        static constexpr float ratio[4] = { 1.0f, 2.61f, 4.83f, 7.6f };
        static constexpr float amp[4]   = { 1.0f, 0.45f, 0.2f, 0.08f };
        const float beat = 0.3f + tw * 4.0f + d * 2.0f;
        if (control) flt[0].set (f * 2.0f, 25.0f, sr);
        float bl = 0, br = 0;
        for (int k = 0; k < 4; ++k)
        {
            const float hz = f * 2.0f * ratio[k];
            if (hz > sr * 0.4f) break;
            const float a = amp[k] * (0.55f + 0.45f * slow (k, 0.06f + 0.05f * (float) k));
            bl += (osc (2 * k, hz) * 0.6f + osc (2 * k + 1, hz + beat * (1.0f + 0.3f * (float) k)) * 0.4f) * a;
            br += (osc (2 * k, hz) * 0.4f + osc (2 * k + 1, hz + beat * (1.0f + 0.3f * (float) k)) * 0.6f) * a;
        }
        const float rub = flt[0].bp (noise()) * 0.25f;
        l = (bl + rub) * 0.6f; r = (br + rub) * 0.6f;
    }

    // VOID BREATH: something enormous breathing in the dark: pitched, resonant breath that inhales
    //   bright and exhales low, on a slow, uneven cycle
    void voidBreath (float f, float tw, float d, bool control, float& l, float& r)
    {
        pulsePh += (0.11f + tw * 0.18f + d * 0.12f) * (1.0f + 0.3f * slow (0, 0.05f)) / sr;
        if (pulsePh >= 1.0f) pulsePh -= 1.0f;
        const bool inhale = pulsePh < 0.4f;
        const float cyc = inhale ? pulsePh / 0.4f : (pulsePh - 0.4f) / 0.6f;
        const float env = std::sin (kPi * cyc); const float e2 = env * env;
        if (control)
        {
            flt[0].set (inhale ? 900.0f + 2200.0f * cyc : 1400.0f - 900.0f * cyc, 1.2f, sr);
            flt[1].set (inhale ? 1000.0f + 2400.0f * cyc : 1500.0f - 950.0f * cyc, 1.2f, sr);
        }
        const float nl = flt[0].bp (noise()) * e2 * (inhale ? 0.7f : 1.0f);
        const float nr = flt[1].bp (noise()) * e2 * (inhale ? 0.7f : 1.0f);
        // pitched resonance: the breath rings a giant throat tuned to the note (and an octave down)
        const float ya = lineA.read (sr / f), yb = lineB.read (sr / (f * 0.5f));
        lp1 += (ya - lp1) * 0.35f; lp2 += (yb - lp2) * 0.25f;
        const float fb = 0.90f + 0.07f * env;
        lineA.push (nl * 0.5f + lp1 * fb);
        lineB.push (nr * 0.5f + lp2 * fb);
        const float growl = osc (0, f * 0.25f) * e2 * (inhale ? 0.0f : 0.25f) * (0.3f + tw);
        l = tanhSat (nl * 0.6f + lp1 * 0.9f + lp2 * 0.5f + growl, 1.3f);
        r = tanhSat (nr * 0.6f + lp2 * 0.9f + lp1 * 0.5f + growl, 1.3f);
    }

    // WRAITH WAIL: two theremin-like ghosts an octave up, sliding between mournful intervals with slow,
    //   blooming vibrato, and a hollow partner an octave below
    void wraith (float f, float tw, float d, float& l, float& r)
    {
        static constexpr float steps[8] = { 0, -1, -3, 1, -5, -6, 2, -2 };
        auto jump = [&] (float& tgt, float& next)
        {
            next -= 1.0f / sr;
            if (next <= 0)
            {
                tgt  = steps[(size_t) (rng.next() & 7u)] * (0.5f + tw * 1.5f + d * 0.5f);
                next = 1.2f + 2.8f * rng.uni();
            }
        };
        jump (glideTgt, nextJump); jump (glideTgt2, nextJump2);
        const float gk = 1.0f - std::exp (-1.0f / (0.45f * sr));
        glide += (glideTgt - glide) * gk; glide2 += (glideTgt2 - glide2) * gk;
        const float bloom = clampf (t * 0.4f, 0.0f, 1.0f);
        const float vib = osc (8, 5.3f) * (12.0f + 40.0f * tw) * bloom, vib2 = osc (9, 4.7f) * (12.0f + 40.0f * tw) * bloom;
        const float h1 = f * 2.0f * centsToRatio (glide * 100.0f + vib);
        const float h2 = f * 2.0f * centsToRatio (glide2 * 100.0f + vib2 + 7.0f);
        auto voice = [&] (int i, float hz) { const float s = osc (i, hz); return s + 0.12f * s * s * s; };
        const float a1 = 0.6f + 0.4f * slow (0, 0.13f), a2 = 0.6f + 0.4f * slow (1, 0.11f);
        const float w1 = voice (0, h1) * a1, w2 = voice (1, h2) * a2;
        const float low = osc (2, f * centsToRatio (glide * 50.0f)) * 0.3f;
        l = (w1 * 0.75f + w2 * 0.3f + low) * 0.7f;
        r = (w2 * 0.75f + w1 * 0.3f + low) * 0.7f;
    }

    float sr = 48000, t = 0, glide = 0, glideTgt = 0, nextJump = 0.3f, glide2 = 0, glideTgt2 = 0, nextJump2 = 1.1f;
    float shep = 0, pulsePh = 0, burst = 0, creak = 0, hold = 0, dropT = 0;
    float lp1 = 0, lp2 = 0, lp3 = 1, lp4 = 0;
    int ctl = 0, holdCount = 0; bool flip = false;
    Rng rng;
    std::array<float, 16> ph {}, rnd {};
    std::array<Drift, 16> dr;
    std::array<Saw, 10> sawA, sawB;
    std::array<Reso2, 6> modes;
    std::array<SVF, 6> flt;
    DelayLine lineA, lineB;
};
} // namespace dread
