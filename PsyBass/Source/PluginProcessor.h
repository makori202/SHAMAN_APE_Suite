#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include "Params.h"

class PsyBassProcessor : public juce::AudioProcessor {
public:
    PsyBassProcessor();
    ~PsyBassProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PsyBass"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override;     // host calls: ignored when they would wipe the restored settings
    void applyProgram(int index);                   // the preset box in the editor
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // AUTO TIMING (message thread): sets Hold / Release / Grid from the host tempo.
    void autoTiming();
    juce::String getStatus() const { return status; }
    // HOLD TO PLAY button: plays a test note (F1) so you can hear the sound without any MIDI
    void audition(bool on) { auditionReq.store(on ? 1 : 0); }
    bool hostPlaying() const { return lastPlaying.load(); }

    juce::AudioProcessorValueTreeState apvts;
    pb::BassEngine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float val(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    std::array<std::vector<float>, 2> scratch;   // sidechain copy (JUCE shares channels between input and output buses)
    pb::Roller roller;
    std::vector<pb::Roller::Ev> rollEv;
    bool wasRolling = false;
    int currentPreset = 0;
    juce::uint32 lastStateLoad = 0;
    std::atomic<double> lastBpm { 0.0 };
    std::atomic<bool> lastPlaying { false };
    std::atomic<int> auditionReq { -1 };
    juce::String status { "Press play in your DAW, then AUTO TIMING sets hold and release from the tempo." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PsyBassProcessor)
};
