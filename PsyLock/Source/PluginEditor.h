#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "PluginProcessor.h"
#include "UiKit.h"

class PsyLockEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PsyLockEditor(PsyLockProcessor&);
    ~PsyLockEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void hint(juce::Component& c, const juce::String& text) { hints[&c] = text; }
    void showView(bool look);

    PsyLockProcessor& proc;
    ui::PsyLook look;

    ui::ScopeView scope;
    ui::LookView lookView;
    ui::MeterPanel meters;
    juce::ToggleButton tabScope, tabLook;

    juce::ComboBox presetBox;
    juce::TextButton autoSetupBtn;
    ui::ABSwitch ab;
    ui::HelpBar help;
    std::map<juce::Component*, juce::String> hints;
    juce::String lastHintShown;

    // Trigger
    ui::Panel pTrigger { "1  TRIGGER", "how the kick is detected" };
    ui::ComboCell cMode, cGrid;
    ui::KnobCell kThresh, kScFilter, kGridOffset;
    // Duck
    ui::Panel pDuck { "2  DUCK", "how the bass gets out of the kick's way" };
    ui::KnobCell kSubDepth, kTopDepth, kAttack, kHold, kRelease, kShape, kLook;
    // Bass
    ui::Panel pBass { "3  BASS", "sub / top split" };
    ui::KnobCell kXover, kMono, kTrim;
    // Align
    ui::Panel pAlign { "4  KICK / BASS PHASE", "line the waves up" };
    ui::ToggleCell tPolarity;
    ui::KnobCell kPhase, kPhaseHz, kSubDelay;
    ui::AlignCell alignCell;
    // Output
    ui::Panel pOut { "5  OUTPUT" };
    ui::KnobCell kMix, kOut;
    ui::ToggleCell tListen;

    juce::Rectangle<int> emblemRect;
    ui::AboutOverlay about { "PsyLock", "v1.1.0" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyLockEditor)
};
