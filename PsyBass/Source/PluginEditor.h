#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "PluginProcessor.h"
#include "UiKit.h"

class PsyBassEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PsyBassEditor(PsyBassProcessor&);
    ~PsyBassEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void hint(juce::Component& c, const juce::String& text) { hints[&c] = text; }
    float raw(const char* id) const { return proc.apvts.getRawParameterValue(id)->load(); }
    void enable(juce::Component& c, bool on) { c.setEnabled(on); c.setAlpha(on ? 1.0f : 0.38f); }

    PsyBassProcessor& proc;
    ui::PsyLook look;
    ui::BassScope scope;
    ui::BassMeter meters;
    juce::ComboBox presetBox;
    juce::TextButton bPlay { "HOLD TO PLAY" };
    ui::ABSwitch ab;
    ui::HelpBar help;
    std::map<juce::Component*, juce::String> hints;
    juce::String lastHintShown;

    ui::Panel pSub { "1  SUB", "pure low end, always mono" };
    ui::KnobCell kSubLevel, kSubDrive, kSplit;
    ui::ComboCell cSubShape, cSubOct;

    ui::Panel pOsc { "2  MID OSCILLATOR", "the buzzy part above the sub" };
    ui::ComboCell cWave;
    ui::KnobCell kMidLevel, kUnison, kDetune, kWidth, kPw, kFmAmt, kFmRatio;

    ui::Panel pFilter { "3  FILTER + TONE", "shape and movement" };
    ui::ComboCell cFilter;
    ui::KnobCell kCutoff, kRes, kVowel, kEnvAmt, kEnvDecay, kDrive, kClick;

    ui::Panel pPlay { "4  PLAY", "feel and tuning" };
    ui::KnobCell kGlide, kAttack, kRelease, kStartPhase, kFine, kOut;
    ui::ToggleCell tPhaseReset;

    ui::Panel pRoll { "5  AUTO ROLL", "hold ONE note" };
    ui::ComboCell cRoll, cRollOct;
    ui::KnobCell kRollGate, kRollAccent, kRollOffset;

    ui::Panel pKick { "6  KICK LOCK", "bass steps aside for the kick" };
    ui::ComboCell cMode, cGrid;
    ui::KnobCell kKickNote, kGridOffset, kThresh, kScFilter, kSubDepth, kMidDepth, kDuckAttack, kHold, kDuckRelease, kShape;
    ui::AlignCell autoCell;

    juce::Rectangle<int> emblemRect;
    ui::AboutOverlay about { "PsyBass", "v1.1.0" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyBassEditor)
};
