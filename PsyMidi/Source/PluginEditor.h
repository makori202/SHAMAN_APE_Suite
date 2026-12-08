#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "PluginProcessor.h"
#include "UiKit.h"
#include "MidiUi.h"

class PsyMidiEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PsyMidiEditor(PsyMidiProcessor&);
    ~PsyMidiEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void hint(juce::Component& c, const juce::String& text) { hints[&c] = text; }
    void showDefaultHint();
    void saveMidi();
    void copyPath();

    PsyMidiProcessor& proc;
    ui::PsyLook look;
    ui::HelpBar help;
    std::map<juce::Component*, juce::String> hints;
    juce::String lastHint;

    ui::ChipRow rStyle, rBars, rGrid, rSynth, rLive, rRoot, rScale;
    ui::PianoRoll roll;
    ui::SlotSwitch ab;
    juce::TextButton bUndo { "UNDO" }, bRedo { "REDO" }, bGen { "GENERATE" }, bSave { "SAVE .MID" }, bCopy { "COPY PATH" }, bFolder { "OPEN FOLDER" };
    ui::LockBar lockBar;
    ui::DragButton drag;

    ui::Panel pShape { "PATTERN FEEL", "shape the part after you pick style, scale and part" };
    ui::KnobCell kOct, kDensity, kVar, kLen, kSwing, kHuman;
    ui::ComboCell cAccent;
    ui::ToggleCell tHole;

    ui::Panel pNote { "NOTE CONTROL", "what notes are played: range, colour, jumps, repeats, glides" };
    ui::KnobCell kRange, kTension, kJumps, kRepeat, kSlide, kDyn;
    ui::ComboCell cFx;

    ui::Panel pOut { "EXPORT", "play live or take the file" };
    ui::ToggleCell tOut;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> emblemRect;
    ui::AboutOverlay about { "PsyMidi", "v1.0.0" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyMidiEditor)
};
