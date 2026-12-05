#pragma once

#include <map>
#include "PluginProcessor.h"
#include "UiKit.h"
#include "RollUi.h"

// PsyRoll editor, SHAMAN APE design: emblem header with the preset bar, chip rows for style / key / scale,
// and four knob panels. Only the look lives here; the sound engine and the processor are untouched.
class PsyRollEditor : public juce::AudioProcessorEditor
{
public:
    explicit PsyRollEditor (PsyRollProcessor&);
    ~PsyRollEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void hint (juce::Component& c, const juce::String& text) { hints[&c] = text; }
    void showDefaultHint();
    void refreshPresetList();
    void presetChosen();
    void stepPreset (int delta);
    void savePreset();
    void deletePreset();

    PsyRollProcessor& proc;
    ui::PsyLook look;
    ui::HelpBar help;
    std::map<juce::Component*, juce::String> hints;
    juce::String lastHint;

    // header: preset bar
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, deleteButton { "DELETE" };
    juce::ComboBox presetBox;
    juce::TextEditor nameEditor;

    ui::ChipRow rStyle, rKey, rScale;

    ui::Panel pPattern { "PATTERN", "what the bass plays" };
    ui::KnobCell kVar, kSeed, kFirst, kOct;
    ui::ComboCell cMode;
    ui::ToggleCell tAuto;

    ui::Panel pFilter { "TONE & FILTER", "the sound of every note" };
    ui::ComboCell cWave;
    ui::KnobCell kCutoff, kReso, kEnvAmt, kFDecay, kKeyTrack;

    ui::Panel pOut { "SUB & OUTPUT" };
    ui::KnobCell kSub, kDrive, kAnalog, kGain;
    ui::ToggleCell tRetrig;

    ui::Panel pEnv { "ENVELOPE & GROOVE", "length, decay and feel of the notes" };
    ui::KnobCell kAttack, kADecay, kLength, kRelease, kAccent, kGlide;

    juce::StringArray factoryNames, userNames;
    static constexpr int userIdBase = 1000;

    juce::Rectangle<int> emblemRect;
    ui::AboutOverlay about { "PsyRoll", "v0.5.0" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyRollEditor)
};
