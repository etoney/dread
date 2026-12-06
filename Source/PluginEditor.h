#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "CDUpdate.h"

class DreadLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DreadLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;

private:
    juce::Image rustDisc;
};

// The STEP SEQUENCER's lane editor (ported from Possessed): a row of lane tabs (GATE, PAN, FILTER, PITCH, DRONE,
// CHANCE, RATCHET, REVERSE) over 16 steps of the selected lane. Click or drag across the steps to paint values;
// double-click (or right-click) a step to reset it; CLEAR resets the whole lane. DRONE: click a step to pick its
// drone type from a menu, drag from a step to copy its drone across.
class StepLaneEditor : public juce::Component, public juce::TooltipClient
{
public:
    enum Lane { Gate, Pan, Filter, Pitch, Drone, Chance, Ratchet, Reverse, NumLanes };
    explicit StepLaneEditor (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    // called by the editor's timer: repaints only when the playhead or a value changed
    void update (int currentStep, int numSteps, bool running);
    void setLane (int l) { lane = juce::jlimit (0, (int) NumLanes - 1, l); repaint(); }
    int getLane() const { return lane; }

private:
    juce::RangedAudioParameter* param (int ln, int step) const { return params[(size_t) ln][(size_t) step]; }
    float plain (int ln, int step) const;
    void setPlain (int ln, int step, float v);
    bool laneUsed (int ln) const;
    int stepAtX (float x) const;
    float valueForY (float y) const;   // 0 (bottom) .. 1 (top) inside the grid
    void paintAt (juce::Point<float>, bool first);
    void resetStep (int step);
    void showDroneMenu (int step);
    juce::Rectangle<float> cellBounds (int step) const;
    juce::String valueText (int ln, int step) const;

    juce::AudioProcessorValueTreeState& state;
    std::array<std::array<juce::RangedAudioParameter*, 16>, NumLanes> params {};
    int lane = Gate, cur = -1, len = 16, hover = -1, downStep = -1;
    bool running = false, dragging = false, movedOff = false;
    float dragValue = 0.0f;   // toggle lanes and DRONE: the value a drag paints
    juce::int64 lastHash = 0;
    juce::Rectangle<int> tabArea, clearArea, grid, labelCol, footer;
    std::array<juce::Rectangle<int>, NumLanes> tabs;
    juce::Point<float> lastMouse;
};

class TormentEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TormentEditor (TormentProcessor&);
    ~TormentEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        bool big = false;
    };
    struct Section { juce::String title; std::vector<Knob*> knobs; juce::Rectangle<int> bounds; };

    Knob* makeKnob (const juce::String& id, const juce::String& text, bool big = false);
    void layoutSection (Section&, juce::Rectangle<int>);
    void buildBackdrop();
    void rebuildPresetMenu();
    void presetMenuChanged();
    void showSaveDialog();
    void showConfirm (const juce::String& title, const juce::String& message, const juce::String& okText, std::function<void()> onOk);
    void closeDialog();
    void timerCallback() override;

    TormentProcessor& proc;
    DreadLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;

    juce::TextButton saveButton { "SAVE" };
    juce::TextButton hellButton { "RAISE HELL" };
    juce::String hellText;
    float hellFade = 0.0f;
    std::unique_ptr<juce::AlertWindow> dialog;
    int lastPresetId = 1;
    static constexpr int kShowFolderId = 9001, kDeleteId = 9002, kRefreshId = 9003;
    juce::ComboBox presetBox, gateRateBox, delayTimeBox, distTypeBox, stingTypeBox, droneTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> gateRateAtt, delayTimeAtt, distTypeAtt, stingTypeAtt, droneTypeAtt;
    juce::TextButton dronePrev { "<" }, droneNext { ">" };   // step through the drone types
    void stepDroneType (int delta);
    // STEP SEQUENCER (replaces the old GATE row; its 16 gate steps are the GATE lane)
    StepLaneEditor laneEditor { proc.apvts };
    juce::ToggleButton seqOnButton { "On" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> seqOnAtt;
    juce::TooltipWindow tooltips { this, 700 };
    juce::ToggleButton stingZone { "Sting zone C6+" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stingZoneAtt;
    juce::Rectangle<int> logoArea, badgeArea, emblemArea, crestArea, presetArea, stripeArea;
    // "UPDATE" lamp on the Castle Danger plate, shown when the site lists a newer version
    cdupdate::Badge updateBadge { "torment", JucePlugin_VersionString, "https://castledangermusic.com/project/torment/#download" };
    juce::MidiKeyboardComponent keyboard;
    juce::Image backdrop, logoImage;
    float flicker = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TormentEditor)
};
