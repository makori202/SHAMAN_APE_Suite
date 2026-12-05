#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <vector>
#include "MidiGen.h"

struct GenPattern { pm::Pattern pat; int role = 0; int style = 0; };

class PsyMidiProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater {
public:
    PsyMidiProcessor();
    ~PsyMidiProcessor() override;

    void prepareToPlay(double sr, int) override { sampleRate = sr; flushRequested = true; }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto o = l.getMainOutputChannelSet();
        return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
    }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PsyMidi"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- used by the editor (message thread) ----
    std::shared_ptr<const GenPattern> getPattern() const { const juce::SpinLock::ScopedLockType l(lock); return pattern; }
    pm::GenParams currentParams() const;
    void dice();                                  // new random seed (undo-able)
    void undo();  void redo();
    bool canUndo() const { return histPos > 0; }
    bool canRedo() const { return histPos + 1 < (int) hist.size(); }
    int  activeSlot() const { return slot; }
    void selectSlot(int s);                       // A/B: whole settings
    double bpmForFile() const;
    juce::String suggestedFileName() const;
    bool writeMidi(const juce::File& f) const;
    juce::File tempMidiFile() const;
    juce::File persistentMidiFile() const;   // Documents/SHAMAN APE/PsyMidi (falls back to temp)
    juce::File midiFolder() const;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<double> uiPpq { 0.0 };            // position inside the loop, quarter notes
    std::atomic<bool> uiPlaying { false };
    std::atomic<double> hostBpm { 0.0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    void parameterChanged(const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { regenerate(); }
    void regenerate();
    void setSeedParam(int seed);

    mutable juce::SpinLock lock;
    std::shared_ptr<const GenPattern> pattern;
    std::vector<std::shared_ptr<const GenPattern>> graveyard;   // old patterns are freed on the message thread only
    std::shared_ptr<const GenPattern> audioPattern;             // audio thread's private copy
    int audioVersion = -1;
    std::atomic<int> version { 0 };

    std::vector<int> hist; int histPos = 0;
    juce::ValueTree slotState[2]; int slot = 0;

    struct Ev { int sample; bool on; int pitch, vel; };
    std::vector<Ev> evs;
    bool active[128] {};
    bool wasPlaying = false, flushRequested = false;
    double expectedPpq = -1.0, sampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyMidiProcessor)
};
