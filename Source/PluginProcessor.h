#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DreadEngine.h"
#include "RaiseHell.h"

class TormentProcessor : public juce::AudioProcessor,
                         private juce::AsyncUpdater
{
public:
    TormentProcessor();
    ~TormentProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Torment"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;   // the HOST's program change (guarded, see .cpp)
    void loadProgram (int index);                   // our own preset menu: always loads the preset
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- user presets (saved as files in Documents/Castle Danger Music Company/Torment/Presets)
    static juce::File getUserPresetFolder();
    int getNumFactoryPresets() const;
    juce::StringArray getUserPresetNames() const;
    void refreshUserPresets();
    bool userPresetExists (const juce::String& name) const;
    bool saveUserPreset (const juce::String& name);      // saves current settings, selects it
    bool deleteUserPreset (int programIndex);
    bool isUserPreset (int programIndex) const { return programIndex >= getNumFactoryPresets(); }

    // RAISE HELL: re-roll every effect (randomly, but within musical rules). Returns the character name.
    juce::String raiseHell();

    // the STEP SEQUENCER's playhead (-1 while it's off), for the editor
    int getCurrentStep() const { return engine.currentStep.load (std::memory_order_relaxed); }

private:
    int lastHellCharacter = -1;
public:
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    void pullParams();
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    dread::Engine engine;
    std::array<std::atomic<float>*, 16> gatePtrs {};
    struct SeqLanePtrs { std::atomic<float>* pan = nullptr, * cut = nullptr, * pitch = nullptr, * drone = nullptr, * chance = nullptr, * ratchet = nullptr, * rev = nullptr; };
    std::array<SeqLanePtrs, 16> seqPtrs {};
    void fixMissingSeqOn (const juce::ValueTree&);   // call when a loaded session or preset has no seqOn
    int currentProgram = 0;
    juce::uint32 stateRestoredAtMs = 0;         // when the host last restored a saved session (0 = never)
    void handleAsyncUpdate() override;          // tells the host which preset is current
    juce::StringArray userPresets;              // sorted names, guarded by presetLock
    mutable juce::CriticalSection presetLock;
    juce::File fileForPreset (const juce::String& name) const;
    void selectProgramByName (const juce::String& name);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TormentProcessor)
};
