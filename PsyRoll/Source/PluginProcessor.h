#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/PsyRollEngine.h"
#include "dsp/PsyRollPresets.h"

class PsyRollProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    PsyRollProcessor();
    ~PsyRollProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PsyRoll"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- Presets (call from the message thread only, e.g. from the editor)
    juce::StringArray getFactoryPresetNames() const;
    juce::StringArray getUserPresetNames() const;
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::String& name);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String getCurrentPresetName() const;
    static juce::File getPresetFolder();

private:
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void applyStylePreset (int styleIndex);
    void applySynth (const psyroll::SynthParams& p);
    void setParam (const juce::String& id, float plainValue);
    void updateEngine();
    void renderSegment (float* out, int start, int end, bool hostPlaying, double hostPpq, double bpm);

    psyroll::Engine engine;
    double sr = 44100.0;

    std::vector<int> heldNotes;
    double freePpq = 0.0;
    std::atomic<int> lastStyle { 0 };

    juce::AudioParameterChoice* pStyle = nullptr;
    juce::AudioParameterChoice* pPlayMode = nullptr;
    juce::AudioParameterChoice* pKey = nullptr;
    juce::AudioParameterChoice* pScale = nullptr;
    juce::AudioParameterChoice* pWave = nullptr;
    juce::AudioParameterInt* pOctave = nullptr;
    juce::AudioParameterInt* pSeed = nullptr;
    juce::AudioParameterBool* pRetrig = nullptr;
    juce::AudioParameterBool* pAutoSound = nullptr;
    std::atomic<float>* pVariation = nullptr;
    std::atomic<float>* pFirstVel = nullptr;
    std::atomic<float>* pSub = nullptr;
    std::atomic<float>* pCutoff = nullptr;
    std::atomic<float>* pReso = nullptr;
    std::atomic<float>* pEnvAmt = nullptr;
    std::atomic<float>* pFDecay = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pADecay = nullptr;
    std::atomic<float>* pLength = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pAccent = nullptr;
    std::atomic<float>* pGlide = nullptr;
    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pGain = nullptr;
    std::atomic<float>* pKeyTrack = nullptr;
    std::atomic<float>* pAnalog = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyRollProcessor)
};
