#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
// Factory presets: { paramID, value } pairs applied over the defaults.
namespace
{
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Init (Clean)", { { "droneLevel", 0.8f }, { "droneDetune", 0.2f }, { "droneFold", 0.0f }, { "droneSub", 0.3f },
                            { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "dread", 0.0f }, { "torment", 0.0f },
                            { "ringMix", 0.0f }, { "wobble", 0.0f }, { "gateDepth", 0.0f }, { "distDrive", 0.0f },
                            { "delayMix", 0.0f }, { "reverbMix", 0.0f }, { "cutoff", 16000.0f }, { "resonance", 0.0f },
                            { "envAmount", 0.0f }, { "attack", 0.05f }, { "decay", 1.0f }, { "sustain", 1.0f }, { "release", 0.5f } } },
        { "Unease", {} },
        { "Basement Hum", { { "dread", 0.25f }, { "droneDetune", 0.15f }, { "droneSub", 0.7f }, { "metalLevel", 0.1f },
                            { "airLevel", 0.1f }, { "cutoff", 700.0f }, { "reverbMix", 0.25f }, { "torment", 0.3f } } },
        { "Bowed Morgue", { { "dread", 0.5f }, { "droneLevel", 0.2f }, { "metalLevel", 1.0f }, { "metalResonance", 0.92f },
                            { "metalTone", 0.7f }, { "airLevel", 0.15f }, { "reverbMix", 0.55f }, { "reverbSize", 0.9f } } },
        { "Whispers Behind You", { { "dread", 0.6f }, { "droneLevel", 0.15f }, { "metalLevel", 0.1f }, { "airLevel", 0.9f },
                                   { "airMotion", 0.85f }, { "cutoff", 6000.0f }, { "wobble", 0.4f }, { "delayMix", 0.35f } } },
        { "Heartbeat Gate", { { "dread", 0.4f }, { "gateDepth", 1.0f }, { "gateRate", 0.0f }, { "attack", 0.01f },
                              { "torment", 0.55f }, { "droneSub", 0.8f }, { "cutoff", 900.0f }, { "reverbMix", 0.2f } } },
        { "Asylum Pulse", { { "dread", 0.7f }, { "gateDepth", 0.95f }, { "gateRate", 3.0f }, { "ringMix", 0.45f },
                            { "ringFreq", 41.0f }, { "metalLevel", 0.6f }, { "delayMix", 0.3f }, { "delayTime", 3.0f } } },
        { "Total Dread", { { "dread", 1.0f }, { "droneFold", 0.6f }, { "metalLevel", 0.7f }, { "airLevel", 0.5f },
                           { "torment", 0.45f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "release", 8.0f } } },
        { "Shock Stabs", { { "dread", 0.55f }, { "attack", 0.005f }, { "decay", 0.4f }, { "sustain", 0.0f }, { "release", 1.5f },
                           { "envAmount", 0.8f }, { "resonance", 0.6f }, { "torment", 0.6f }, { "stingLevel", 1.0f } } },
        { "Broken Piano", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "pianoLevel", 1.0f },
                            { "pianoBreak", 0.65f }, { "dread", 0.25f }, { "attack", 0.002f }, { "sustain", 1.0f },
                            { "release", 1.2f }, { "cutoff", 9000.0f }, { "envAmount", 0.0f }, { "wobble", 0.3f },
                            { "reverbMix", 0.4f }, { "reverbSize", 0.6f }, { "delayMix", 0.12f } } },
        { "Demonic Whispers", { { "droneLevel", 0.0f }, { "metalLevel", 0.15f }, { "airLevel", 0.0f }, { "whisperLevel", 1.0f },
                                { "whisperDemon", 0.75f }, { "airMotion", 0.6f }, { "dread", 0.5f }, { "attack", 0.3f },
                                { "sustain", 1.0f }, { "release", 2.5f }, { "cutoff", 12000.0f }, { "envAmount", 0.0f },
                                { "reverbMix", 0.45f }, { "delayMix", 0.25f }, { "wobble", 0.2f } } },
        { "Haunted Parlor", { { "droneLevel", 0.15f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "pianoLevel", 0.9f },
                              { "pianoBreak", 0.5f }, { "whisperLevel", 0.5f }, { "whisperDemon", 0.5f }, { "dread", 0.4f },
                              { "attack", 0.002f }, { "sustain", 1.0f }, { "release", 2.0f }, { "cutoff", 8000.0f },
                              { "envAmount", 0.0f }, { "wobble", 0.35f }, { "reverbMix", 0.5f } } },
        { "Rusty Chains", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "chainLevel", 1.0f },
                            { "chainRattle", 0.45f }, { "chainRust", 0.6f }, { "dread", 0.2f }, { "attack", 0.05f },
                            { "sustain", 1.0f }, { "release", 1.5f }, { "cutoff", 14000.0f }, { "envAmount", 0.0f },
                            { "reverbMix", 0.45f }, { "reverbSize", 0.65f }, { "delayMix", 0.08f } } },
        { "Dungeon", { { "droneLevel", 0.35f }, { "droneSub", 0.6f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f },
                       { "chainLevel", 0.8f }, { "chainRattle", 0.25f }, { "chainRust", 0.8f }, { "whisperLevel", 0.35f },
                       { "whisperDemon", 0.7f }, { "dread", 0.55f }, { "cutoff", 5000.0f }, { "reverbMix", 0.6f },
                       { "reverbSize", 0.95f }, { "release", 4.0f } } },
        { "Twisted Strings", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "symphonyLevel", 1.0f },
                                { "symphonyTwist", 0.55f }, { "dread", 0.35f }, { "attack", 0.6f },
                                { "sustain", 1.0f }, { "release", 2.5f }, { "cutoff", 9000.0f }, { "envAmount", 0.0f },
                                { "wobble", 0.25f }, { "reverbMix", 0.55f }, { "reverbSize", 0.85f }, { "delayMix", 0.08f } } },
        { "Funeral Bells", { { "droneLevel", 0.2f }, { "droneSub", 0.6f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f },
                             { "bellLevel", 1.0f }, { "bellSinister", 0.45f }, { "symphonyLevel", 0.35f }, { "symphonyTwist", 0.35f },
                             { "dread", 0.3f }, { "attack", 0.002f }, { "sustain", 1.0f }, { "release", 9.0f },
                             { "cutoff", 9000.0f }, { "envAmount", 0.0f }, { "reverbMix", 0.55f }, { "reverbSize", 0.95f } } },
        { "Hell's Bells", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "bellLevel", 1.0f },
                            { "bellSinister", 0.85f }, { "dread", 0.35f }, { "attack", 0.002f }, { "sustain", 1.0f },
                            { "release", 10.0f }, { "cutoff", 12000.0f }, { "envAmount", 0.0f }, { "wobble", 0.15f },
                            { "reverbMix", 0.55f }, { "reverbSize", 1.0f }, { "delayMix", 0.12f } } },
        { "Church Bells (Clean)", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "bellLevel", 1.0f },
                                    { "bellSinister", 0.0f }, { "dread", 0.0f }, { "torment", 0.0f }, { "wobble", 0.0f }, { "attack", 0.002f },
                                    { "sustain", 1.0f }, { "release", 10.0f }, { "cutoff", 16000.0f }, { "envAmount", 0.0f },
                                    { "reverbMix", 0.4f }, { "reverbSize", 0.85f } } },
        { "Satanic Strings", { { "droneLevel", 0.25f }, { "droneSub", 0.7f }, { "droneDetune", 0.5f }, { "metalLevel", 0.0f },
                               { "airLevel", 0.0f }, { "symphonyLevel", 1.0f }, { "symphonyTwist", 0.8f },
                               { "whisperLevel", 0.35f }, { "whisperDemon", 0.85f }, { "airMotion", 0.35f }, { "dread", 0.6f },
                               { "torment", 0.3f }, { "distDrive", 0.25f }, { "distType", 0.0f }, { "distMix", 0.6f },
                               { "ringMix", 0.12f }, { "ringFreq", 33.0f }, { "attack", 0.45f }, { "sustain", 1.0f },
                               { "release", 3.5f }, { "cutoff", 6500.0f }, { "envAmount", 0.0f }, { "wobble", 0.3f },
                               { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "delayMix", 0.1f } } },
        { "Ghost Piano", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "ghostLevel", 1.0f },
                           { "ghostBreak", 0.6f }, { "dread", 0.25f }, { "attack", 0.002f }, { "sustain", 1.0f },
                           { "release", 1.4f }, { "cutoff", 9000.0f }, { "envAmount", 0.0f }, { "wobble", 0.3f },
                           { "reverbMix", 0.45f }, { "reverbSize", 0.7f }, { "delayMix", 0.15f } } },
        { "Demented Organ", { { "droneLevel", 0.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "organLevel", 1.0f },
                              { "organDement", 0.6f }, { "organStops", 0.75f }, { "dread", 0.25f }, { "attack", 0.03f },
                              { "sustain", 1.0f }, { "release", 1.6f }, { "cutoff", 12000.0f }, { "envAmount", 0.0f },
                              { "wobble", 0.15f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f } } },
        { "Heartbeat", { { "droneLevel", 0.25f }, { "droneSub", 0.4f }, { "droneDetune", 0.3f }, { "metalLevel", 0.0f },
                         { "airLevel", 0.0f }, { "heartLevel", 1.0f }, { "heartRate", 62.0f }, { "heartPanic", 0.1f },
                         { "dread", 0.25f }, { "attack", 0.01f }, { "sustain", 1.0f }, { "release", 1.0f },
                         { "cutoff", 3000.0f }, { "envAmount", 0.0f }, { "reverbMix", 0.2f }, { "reverbSize", 0.5f } } },
        { "Panic Attack", { { "droneLevel", 0.3f }, { "droneSub", 0.5f }, { "metalLevel", 0.2f }, { "airLevel", 0.3f },
                            { "heartLevel", 1.0f }, { "heartRate", 88.0f }, { "heartPanic", 0.85f }, { "dread", 0.6f },
                            { "torment", 0.25f }, { "attack", 0.01f }, { "sustain", 1.0f }, { "release", 1.5f },
                            { "cutoff", 4000.0f }, { "envAmount", 0.0f }, { "wobble", 0.35f }, { "reverbMix", 0.35f } } },
        // ---- DRONE TYPES (1.14.0): one preset per drone type, then three combos
        { "Grave Pressure", { { "droneType", 1.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneLevel", 0.9f }, { "droneDetune", 0.4f }, { "droneFold", 0.1f }, { "droneSub", 0.45f }, { "airLevel", 0.08f }, { "dread", 0.3f }, { "cutoff", 2500.0f }, { "attack", 2.0f }, { "release", 5.0f }, { "wobble", 0.1f }, { "reverbMix", 0.35f }, { "reverbSize", 0.9f }, { "delayMix", 0.0f }, { "outputDb", -3.2f } } },
        { "Rusted Cello", { { "droneType", 4.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.45f }, { "droneFold", 0.2f }, { "droneSub", 0.2f }, { "dread", 0.3f }, { "cutoff", 7000.0f }, { "attack", 0.4f }, { "release", 3.0f }, { "wobble", 0.1f }, { "reverbMix", 0.45f }, { "reverbSize", 0.8f } } },
        { "Choir of the Damned", { { "droneType", 7.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.55f }, { "droneFold", 0.1f }, { "droneSub", 0.3f }, { "airLevel", 0.1f }, { "dread", 0.35f }, { "cutoff", 6000.0f }, { "attack", 1.5f }, { "release", 6.0f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "delayMix", 0.1f } } },
        { "Ritual Chamber", { { "droneType", 6.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.5f }, { "droneFold", 0.3f }, { "droneSub", 0.35f }, { "airLevel", 0.15f }, { "metalLevel", 0.1f }, { "dread", 0.3f }, { "cutoff", 4000.0f }, { "attack", 1.0f }, { "release", 4.0f }, { "reverbMix", 0.5f }, { "reverbSize", 0.85f }, { "outputDb", -3.3f } } },
        { "Locusts", { { "droneType", 15.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.5f }, { "droneFold", 0.25f }, { "droneSub", 0.0f }, { "airLevel", 0.2f }, { "dread", 0.4f }, { "cutoff", 9000.0f }, { "attack", 1.0f }, { "release", 3.0f }, { "reverbMix", 0.4f }, { "reverbSize", 0.7f } } },
        { "Ghost Ship", { { "droneType", 3.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.5f }, { "droneSub", 0.4f }, { "metalLevel", 0.2f }, { "airLevel", 0.3f }, { "airMotion", 0.3f }, { "dread", 0.4f }, { "cutoff", 3500.0f }, { "attack", 1.5f }, { "release", 6.0f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "outputDb", -4.5f } } },
        { "Dread Pulse", { { "droneType", 2.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.3f }, { "droneFold", 0.35f }, { "droneSub", 0.3f }, { "torment", 0.25f }, { "dread", 0.25f }, { "cutoff", 2000.0f }, { "attack", 0.3f }, { "release", 3.0f }, { "reverbMix", 0.3f }, { "reverbSize", 0.7f }, { "outputDb", -3.9f } } },
        { "The Abyss", { { "droneType", 12.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.6f }, { "droneFold", 0.15f }, { "droneSub", 0.4f }, { "dread", 0.5f }, { "cutoff", 3000.0f }, { "attack", 2.0f }, { "release", 6.0f }, { "wobble", 0.2f }, { "reverbMix", 0.55f }, { "reverbSize", 0.95f }, { "outputDb", -9.4f } } },
        { "Endless Descent", { { "droneType", 13.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.35f }, { "droneFold", 0.1f }, { "droneSub", 0.2f }, { "dread", 0.2f }, { "cutoff", 9000.0f }, { "attack", 1.5f }, { "release", 5.0f }, { "reverbMix", 0.55f }, { "reverbSize", 0.95f }, { "delayMix", 0.15f } } },
        { "Bone Flute Lament", { { "droneType", 11.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.45f }, { "droneFold", 0.05f }, { "droneSub", 0.0f }, { "airLevel", 0.1f }, { "dread", 0.3f }, { "cutoff", 9000.0f }, { "attack", 0.6f }, { "release", 4.0f }, { "reverbMix", 0.6f }, { "reverbSize", 0.95f }, { "delayMix", 0.2f } } },
        { "Dead Radio", { { "droneType", 16.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.5f }, { "droneFold", 0.3f }, { "droneSub", 0.1f }, { "dread", 0.3f }, { "cutoff", 8000.0f }, { "attack", 0.5f }, { "release", 3.0f }, { "wobble", 0.2f }, { "reverbMix", 0.3f }, { "reverbSize", 0.6f } } },
        { "Throat of Hell", { { "droneType", 8.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.6f }, { "droneFold", 0.3f }, { "droneSub", 0.35f }, { "dread", 0.4f }, { "torment", 0.3f }, { "cutoff", 5000.0f }, { "attack", 0.8f }, { "release", 4.0f }, { "reverbMix", 0.45f }, { "reverbSize", 0.9f } } },
        { "Dying Machine", { { "droneType", 5.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.55f }, { "droneFold", 0.25f }, { "droneSub", 0.3f }, { "metalLevel", 0.2f }, { "dread", 0.35f }, { "cutoff", 5000.0f }, { "attack", 1.0f }, { "release", 4.0f }, { "ringMix", 0.1f }, { "ringFreq", 31.0f }, { "reverbMix", 0.4f }, { "reverbSize", 0.8f }, { "outputDb", -3.9f } } },
        { "Glass Specter", { { "droneType", 14.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.35f }, { "droneFold", 0.0f }, { "droneSub", 0.0f }, { "dread", 0.25f }, { "cutoff", 14000.0f }, { "attack", 2.0f }, { "release", 6.0f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "delayMix", 0.25f } } },
        { "Void Breath", { { "droneType", 10.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.3f }, { "droneFold", 0.1f }, { "droneSub", 0.35f }, { "dread", 0.3f }, { "cutoff", 6000.0f }, { "attack", 1.0f }, { "release", 5.0f }, { "reverbMix", 0.55f }, { "reverbSize", 1.0f } } },
        { "Wraith Wail", { { "droneType", 9.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.5f }, { "droneFold", 0.05f }, { "droneSub", 0.1f }, { "dread", 0.3f }, { "cutoff", 9000.0f }, { "attack", 1.2f }, { "release", 5.0f }, { "reverbMix", 0.6f }, { "reverbSize", 1.0f }, { "delayMix", 0.3f }, { "outputDb", -4.0f } } },
        { "Black Mass", { { "droneType", 7.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.7f }, { "droneSub", 0.5f }, { "bellLevel", 0.5f }, { "bellSinister", 0.75f }, { "organLevel", 0.25f }, { "organDement", 0.6f }, { "dread", 0.5f }, { "cutoff", 5000.0f }, { "attack", 1.5f }, { "release", 8.0f }, { "reverbMix", 0.65f }, { "reverbSize", 1.0f }, { "outputDb", -8.7f } } },
        { "Possession Ritual", { { "droneType", 6.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.65f }, { "droneFold", 0.35f }, { "droneSub", 0.4f }, { "whisperLevel", 0.55f }, { "whisperDemon", 0.85f }, { "airMotion", 0.5f }, { "dread", 0.55f }, { "torment", 0.2f }, { "cutoff", 5000.0f }, { "attack", 1.0f }, { "release", 5.0f }, { "reverbMix", 0.55f }, { "reverbSize", 0.95f }, { "delayMix", 0.15f }, { "outputDb", -10.9f } } },
        { "Swarm in the Walls", { { "droneType", 15.0f }, { "metalLevel", 0.0f }, { "airLevel", 0.0f }, { "envAmount", 0.0f }, { "sustain", 1.0f }, { "droneDetune", 0.75f }, { "droneFold", 0.3f }, { "droneSub", 0.2f }, { "chainLevel", 0.3f }, { "chainRattle", 0.6f }, { "chainRust", 0.8f }, { "dread", 0.6f }, { "cutoff", 6000.0f }, { "attack", 2.0f }, { "release", 4.0f }, { "wobble", 0.25f }, { "reverbMix", 0.45f }, { "reverbSize", 0.85f }, { "outputDb", -8.2f } } },
    };
    return p;
}
} // namespace

//==============================================================================
APVTS::ParameterLayout TormentProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto add = [&] (const char* id, const char* name, float lo, float hi, float def, float skewCentre = -1.0f, const char* suffix = "")
    {
        NormalisableRange<float> r (lo, hi);
        if (skewCentre > 0) r.setSkewForCentre (skewCentre);
        const String sfx (suffix);
        auto toText = [sfx] (float v, int) -> String
        {
            if (sfx == "Hz") return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (juce::roundToInt (v)) + " Hz";
            if (sfx == "s")  return v < 1.0f ? String (juce::roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s";
            if (sfx == "dB") return String (v, 1) + " dB";
            if (sfx == "BPM") return String (juce::roundToInt (v)) + " BPM";
            return String (juce::roundToInt (v * 100.0f)) + "%";
        };
        auto fromText = [sfx] (const String& t) -> float
        {
            const float v = t.retainCharacters ("0123456789.-").getFloatValue();
            if (sfx == "Hz") return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
            if (sfx == "s")  return t.containsIgnoreCase ("ms") ? v / 1000.0f : v;
            if (sfx == "dB" || sfx == "BPM") return v;
            return v / 100.0f;
        };
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                             AudioParameterFloatAttributes().withLabel (suffix)
                                                                 .withStringFromValueFunction (toText)
                                                                 .withValueFromStringFunction (fromText)));
    };

    add ("droneLevel", "Drone Level", 0, 1, 0.8f);
    add ("droneDetune", "Drone Twist", 0, 1, 0.35f);   // Classic: detune. Other drone types: their own "more wrong" control
    add ("droneFold", "Drone Fold", 0, 1, 0.2f);
    add ("droneSub", "Drone Sub", 0, 1, 0.3f);
    add ("metalLevel", "Metal Level", 0, 1, 0.4f);
    add ("metalResonance", "Metal Resonance", 0, 1, 0.7f);
    add ("metalTone", "Metal Tone", 0, 1, 0.5f);
    add ("airLevel", "Air Level", 0, 1, 0.25f);
    add ("airMotion", "Air Motion", 0, 1, 0.4f);

    add ("pianoLevel", "Piano Level", 0, 1, 0);
    add ("pianoBreak", "Piano Break", 0, 1, 0.5f);
    add ("whisperLevel", "Whisper Level", 0, 1, 0);
    add ("whisperDemon", "Whisper Demon", 0, 1, 0.4f);
    add ("bellLevel", "Hell's Bells Level", 0, 1, 0);
    add ("bellSinister", "Hell's Bells Sinister", 0, 1, 0.3f);

    add ("symphonyLevel", "Twisted Strings Level", 0, 1, 0);
    add ("symphonyTwist", "Twisted Strings Sinister", 0, 1, 0.3f);
    add ("ghostLevel", "Ghost Piano Level", 0, 1, 0);
    add ("ghostBreak", "Ghost Piano Break", 0, 1, 0.5f);
    add ("organLevel", "Organ Level", 0, 1, 0);
    add ("organDement", "Organ Dement", 0, 1, 0.5f);
    add ("organStops", "Organ Stops", 0, 1, 0.5f);
    add ("heartLevel", "Heartbeat Level", 0, 1, 0);
    add ("heartRate", "Heartbeat Rate", 30, 200, 70, 80, "BPM");
    add ("heartPanic", "Heartbeat Panic", 0, 1, 0.2f);
    add ("chainLevel", "Chains Level", 0, 1, 0);
    add ("chainRattle", "Chains Rattle", 0, 1, 0.4f);
    add ("chainRust", "Chains Rust", 0, 1, 0.5f);

    add ("cutoff", "Cutoff", 40, 16000, 2500, 1200, "Hz");
    add ("resonance", "Resonance", 0, 1, 0.25f);
    add ("envAmount", "Filter Env", 0, 1, 0.3f);
    add ("attack", "Attack", 0.001f, 10, 1.2f, 0.8f, "s");
    add ("decay", "Decay", 0.01f, 10, 1.0f, 1.0f, "s");
    add ("sustain", "Sustain", 0, 1, 0.8f);
    add ("release", "Release", 0.01f, 15, 3.0f, 2.0f, "s");

    add ("dread", "TORMENT", 0, 1, 0.3f);
    add ("torment", "CRUSH", 0, 1, 0.15f);

    add ("ringMix", "Ring Mix", 0, 1, 0);
    add ("ringFreq", "Ring Freq", 5, 2000, 120, 150, "Hz");
    add ("wobble", "Wobble", 0, 1, 0.15f);
    add ("gateDepth", "Gate Depth", 0, 1, 0);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "gateRate", 1 }, "Gate Rate",
                                                         StringArray { "1/8", "1/16", "1/32", "1/16T" }, 1));
    const bool defSteps[16] = { 1,0,1,1, 0,1,0,1, 1,0,0,1, 0,1,1,0 };
    for (int i = 0; i < 16; ++i)
        ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "gate" + String (i), 1 },
                                                           "Gate Step " + String (i + 1), defSteps[i]));
    add ("distDrive", "Distortion Drive", 0, 1, 0);
    add ("distTone", "Distortion Tone", 0, 1, 0.7f);
    add ("distMix", "Distortion Mix", 0, 1, 1.0f);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "distType", 1 }, "Distortion Type",
                                                         StringArray { "Tube", "Tape", "Fuzz", "Wavefold", "Bitcrush", "Blown Speaker" }, 0));
    add ("delayMix", "Delay Mix", 0, 1, 0.15f);
    add ("delayFeedback", "Delay Feedback", 0, 0.95f, 0.45f);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "delayTime", 1 }, "Delay Time",
                                                         StringArray { "1/4", "1/8.", "1/8", "1/16" }, 1));
    add ("reverbMix", "Reverb Mix", 0, 1, 0.35f);
    add ("reverbSize", "Reverb Size", 0, 1, 0.7f);
    add ("stingLevel", "Sting Level", 0, 1, 0.8f);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "stingType", 1 }, "Sting Type",
                                                         StringArray { "Slam", "Shriek Stabs", "Sub Boom", "Metal Crash" }, 0));
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "stingZone", 1 }, "Sting Zone (C6+)", true));
    add ("outputDb", "Output", -36, 6, -6, -1, "dB");
    // appended last (1.14.0) so old sessions/presets load with the default = Classic Saws, the original drone
    {
        StringArray names;
        for (int t = 0; t < dread::kNumDroneTypes; ++t) names.add (dread::droneTypeName (t));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "droneType", 1 }, "Drone Type", names, 0));
    }

    return { ps.begin(), ps.end() };
}

//==============================================================================
TormentProcessor::TormentProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TORMENT", createLayout())
{
    for (int i = 0; i < 16; ++i) gatePtrs[(size_t) i] = apvts.getRawParameterValue ("gate" + juce::String (i));
    refreshUserPresets();
    setCurrentProgram (0);   // new instances open on "Init (Clean)": one plain sound, every effect off
}

bool TormentProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TormentProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void TormentProcessor::pullParams()
{
    auto& p = engine.params;
    p.droneLevel = get ("droneLevel"); p.droneDetune = get ("droneDetune"); p.droneFold = get ("droneFold"); p.droneSub = get ("droneSub");
    p.droneType = (int) get ("droneType");
    p.metalLevel = get ("metalLevel"); p.metalResonance = get ("metalResonance"); p.metalTone = get ("metalTone");
    p.airLevel = get ("airLevel"); p.airMotion = get ("airMotion");
    p.pianoLevel = get ("pianoLevel"); p.pianoBreak = get ("pianoBreak");
    p.whisperLevel = get ("whisperLevel"); p.whisperDemon = get ("whisperDemon");
    p.bellLevel = get ("bellLevel"); p.bellSinister = get ("bellSinister");
    p.cutoff = get ("cutoff"); p.resonance = get ("resonance"); p.envAmount = get ("envAmount");
    p.attack = get ("attack"); p.decay = get ("decay"); p.sustain = get ("sustain"); p.release = get ("release");
    p.dread = get ("dread"); p.torment = get ("torment");
    p.ringMix = get ("ringMix"); p.ringFreq = get ("ringFreq"); p.wobble = get ("wobble");
    p.gateDepth = get ("gateDepth"); p.gateRate = (int) get ("gateRate");
    for (int i = 0; i < 16; ++i) p.gateSteps[(size_t) i] = gatePtrs[(size_t) i]->load() > 0.5f;
    p.distDrive = get ("distDrive"); p.distTone = get ("distTone"); p.distMix = get ("distMix"); p.distType = (int) get ("distType");
    p.delayMix = get ("delayMix"); p.delayFeedback = get ("delayFeedback"); p.delayTime = (int) get ("delayTime");
    p.reverbMix = get ("reverbMix"); p.reverbSize = get ("reverbSize");
    p.symphonyLevel = get ("symphonyLevel"); p.symphonyTwist = get ("symphonyTwist");
    p.ghostLevel = get ("ghostLevel"); p.ghostBreak = get ("ghostBreak");
    p.organLevel = get ("organLevel"); p.organDement = get ("organDement"); p.organStops = get ("organStops");
    p.heartLevel = get ("heartLevel"); p.heartRate = get ("heartRate"); p.heartPanic = get ("heartPanic");
    p.chainLevel = get ("chainLevel"); p.chainRattle = get ("chainRattle"); p.chainRust = get ("chainRust");
    p.stingType = (int) get ("stingType");
    p.stingLevel = get ("stingLevel"); p.stingZone = get ("stingZone") > 0.5f;
    p.outputDb = get ("outputDb");
}

void TormentProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullParams();

    // Merge on-screen keyboard
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    double bpm = 120.0, ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) ppq = *q;
        }

    const int numSamples = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    juce::HeapBlock<float> monoR;
    if (R == nullptr) { monoR.allocate ((size_t) numSamples, true); R = monoR.get(); }

    const double samplesToBeats = bpm / 60.0 / getSampleRate();
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        if (end > pos)
        {
            const double q = ppq >= 0.0 ? ppq + pos * samplesToBeats : -1.0;
            engine.process (L + pos, R + pos, end - pos, bpm, q);
            pos = end;
        }
    };

    for (const auto meta : midi)
    {
        renderTo (std::min (meta.samplePosition, numSamples));
        const auto m = meta.getMessage();
        if (m.isNoteOn())                         engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())                   engine.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo (numSamples);

    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < numSamples; ++i) L[i] = 0.5f * (L[i] + R[i]);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);
}

//==============================================================================
//==============================================================================
// Programs = factory presets followed by the user's saved presets.
int TormentProcessor::getNumFactoryPresets() const { return (int) presets().size(); }

// Same location scheme as Possessed:
//   macOS:   ~/Library/Application Support/Castle Danger/Torment/Presets
//   Windows: %APPDATA%\Castle Danger\Torment\Presets
juce::File TormentProcessor::getUserPresetFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory); // ~/Library on macOS, %APPDATA% on Windows
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Castle Danger").getChildFile ("Torment").getChildFile ("Presets");
}

// v1.5.0 saved presets in Documents/Castle Danger Music Company/DREAD/Presets.
// Move any found there into the new folder (never overwriting), then tidy up empty folders.
static void migrateOldPresetFolder (const juce::File& newFolder)
{
    const auto company = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Castle Danger Music Company");
    const auto oldFolder = company.getChildFile ("DREAD").getChildFile ("Presets");
    if (! oldFolder.isDirectory()) return;
    newFolder.createDirectory();
    for (const auto& f : oldFolder.findChildFiles (juce::File::findFiles, false, "*.dreadpreset"))
    {
        const auto dest = newFolder.getChildFile (f.getFileName());
        if (! dest.exists()) f.moveFileTo (dest);
    }
    for (auto dir : { oldFolder, oldFolder.getParentDirectory(), company })
        if (dir.isDirectory() && dir.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
            dir.deleteFile();
}

juce::File TormentProcessor::fileForPreset (const juce::String& name) const
{
    return getUserPresetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".dreadpreset");
}

void TormentProcessor::refreshUserPresets()
{
    migrateOldPresetFolder (getUserPresetFolder());
    juce::StringArray names;
    for (const auto& f : getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.dreadpreset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    const juce::ScopedLock sl (presetLock);
    userPresets = names;
}

juce::StringArray TormentProcessor::getUserPresetNames() const { const juce::ScopedLock sl (presetLock); return userPresets; }

bool TormentProcessor::userPresetExists (const juce::String& name) const { return fileForPreset (name).existsAsFile(); }

int TormentProcessor::getNumPrograms()
{
    const juce::ScopedLock sl (presetLock);
    return getNumFactoryPresets() + userPresets.size();
}

const juce::String TormentProcessor::getProgramName (int index)
{
    const int f = getNumFactoryPresets();
    if (juce::isPositiveAndBelow (index, f)) return presets()[(size_t) index].name;
    const juce::ScopedLock sl (presetLock);
    return userPresets[index - f];
}

void TormentProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const int f = getNumFactoryPresets();

    if (index < f)
    {
        currentProgram = index;
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (! rp->getParameterID().startsWith ("gate") || rp->getParameterID() == "gateDepth" || rp->getParameterID() == "gateRate")
                    rp->setValueNotifyingHost (rp->getDefaultValue());
        for (auto& [id, v] : presets()[(size_t) index].values)
            if (auto* rp = apvts.getParameter (id))
                rp->setValueNotifyingHost (rp->convertTo0to1 (v));
        return;
    }

    // user preset: read every PARAM from the file and push it to the host-visible parameters
    const auto file = fileForPreset (getProgramName (index));
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return;
    currentProgram = index;
    const auto tree = juce::ValueTree::fromXml (*xml);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto child = tree.getChildWithProperty ("id", rp->getParameterID());
            const float v = child.isValid() ? (float) child.getProperty ("value") : rp->convertFrom0to1 (rp->getDefaultValue());
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
        }
}

bool TormentProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty()) return false;
    const auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return false;
    auto state = apvts.copyState();
    state.setProperty ("presetName", name, nullptr);
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (fileForPreset (name))) return false;
    refreshUserPresets();
    selectProgramByName (fileForPreset (name).getFileNameWithoutExtension());
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
    return true;
}

bool TormentProcessor::deleteUserPreset (int index)
{
    if (! isUserPreset (index)) return false;
    const bool ok = fileForPreset (getProgramName (index)).deleteFile();
    refreshUserPresets();
    if (currentProgram >= getNumPrograms()) currentProgram = 0;
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
    return ok;
}

void TormentProcessor::selectProgramByName (const juce::String& name)
{
    for (int i = getNumPrograms(); --i >= 0;)
        if (getProgramName (i) == name) { currentProgram = i; return; }
}

void TormentProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("programName", getProgramName (currentProgram), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TormentProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentProgram = vt.getProperty ("program", 0);
            const juce::String name = vt.getProperty ("programName", "");
            if (name.isNotEmpty()) selectProgramByName (name);   // user presets may have moved in the list
            apvts.replaceState (vt);
        }
}

juce::String TormentProcessor::raiseHell()
{
    const auto roll = dread::rollHell ((uint32_t) juce::Random::getSystemRandom().nextInt(), lastHellCharacter);
    lastHellCharacter = roll.primary;
    for (const auto& [id, value] : roll.values)
        if (auto* rp = apvts.getParameter (id))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }
    return roll.character;
}

juce::AudioProcessorEditor* TormentProcessor::createEditor() { return new TormentEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TormentProcessor(); }
