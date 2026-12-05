#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::StringArray kStyles { "Full-on KBBB", "Full-on Jump", "Prog K_BB", "Prog KB_B", "Offbeat", "Triplet",
                                     "Goa Roll", "Goa Octave", "Goa Sync", "Goa Melodic", "Goa Squelch" };
    const juce::StringArray kKeys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray kScales { "Minor", "Phrygian", "Harmonic Minor", "Dorian" };

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    juce::AudioParameterFloatAttributes pct()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("%");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout PsyRollProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto id = [] (const char* s) { return ParameterID { s, 1 }; };

    // Pattern (defaults = Goa Roll, the "A" sound)
    p.push_back (std::make_unique<AudioParameterChoice> (id ("style"), "Style", kStyles, 6));
    p.push_back (std::make_unique<AudioParameterBool> (id ("autosound"), "Auto Sound per Style", true));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("variation"), "Variation", NormalisableRange<float> (0.f, 100.f), 50.f, pct()));
    p.push_back (std::make_unique<AudioParameterInt> (id ("seed"), "Pattern Seed", 1, 99, 3));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("firstvel"), "First Note Level", NormalisableRange<float> (30.f, 100.f), 80.f, pct()));
    p.push_back (std::make_unique<AudioParameterChoice> (id ("playmode"), "Play Mode", StringArray { "Hold MIDI note", "Always (transport)" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (id ("key"), "Key (Always mode)", kKeys, 4));
    p.push_back (std::make_unique<AudioParameterChoice> (id ("scale"), "Scale", kScales, 0));
    p.push_back (std::make_unique<AudioParameterInt> (id ("octave"), "Octave", -2, 2, 0));

    // Sound
    p.push_back (std::make_unique<AudioParameterChoice> (id ("wave"), "Wave", StringArray { "Saw", "Square" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("sub"), "Sub (sine -1 oct)", NormalisableRange<float> (0.f, 100.f), 25.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("cutoff"), "Cutoff", skewed (30.f, 4000.f, 200.f), 100.f, AudioParameterFloatAttributes().withLabel ("Hz")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("reso"), "Resonance", NormalisableRange<float> (0.f, 100.f), 5.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("envamt"), "Filter Env Amount", NormalisableRange<float> (0.f, 8.f), 3.8f, AudioParameterFloatAttributes().withLabel ("oct")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("fdecay"), "Filter Decay", skewed (5.f, 1000.f, 80.f), 110.f, AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("attack"), "Attack", skewed (0.1f, 30.f, 3.f), 4.f, AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("adecay"), "Amp Decay", skewed (20.f, 2000.f, 400.f), 900.f, AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("length"), "Note Length", NormalisableRange<float> (10.f, 200.f), 160.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("release"), "Release", skewed (1.f, 300.f, 30.f), 60.f, AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("accent"), "Accent", NormalisableRange<float> (0.f, 100.f), 60.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("glide"), "Glide", skewed (0.f, 200.f, 40.f), 35.f, AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("drive"), "Drive", NormalisableRange<float> (0.f, 100.f), 12.f, pct()));
    p.push_back (std::make_unique<AudioParameterBool> (id ("retrig"), "Phase Retrigger", true));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("keytrack"), "Key Track", NormalisableRange<float> (0.f, 100.f), 50.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("analog"), "Analog", NormalisableRange<float> (0.f, 100.f), 30.f, pct()));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("gain"), "Output", NormalisableRange<float> (-24.f, 6.f), -6.f, AudioParameterFloatAttributes().withLabel ("dB")));

    return { p.begin(), p.end() };
}

PsyRollProcessor::PsyRollProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PsyRollState", createLayout())
{
    pStyle     = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("style"));
    pPlayMode  = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("playmode"));
    pKey       = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("key"));
    pScale     = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("scale"));
    pWave      = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("wave"));
    pOctave    = dynamic_cast<juce::AudioParameterInt*>    (apvts.getParameter ("octave"));
    pSeed      = dynamic_cast<juce::AudioParameterInt*>    (apvts.getParameter ("seed"));
    pRetrig    = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("retrig"));
    pAutoSound = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter ("autosound"));
    pVariation = apvts.getRawParameterValue ("variation");
    pFirstVel  = apvts.getRawParameterValue ("firstvel");
    pSub       = apvts.getRawParameterValue ("sub");
    pCutoff    = apvts.getRawParameterValue ("cutoff");
    pReso      = apvts.getRawParameterValue ("reso");
    pEnvAmt    = apvts.getRawParameterValue ("envamt");
    pFDecay    = apvts.getRawParameterValue ("fdecay");
    pAttack    = apvts.getRawParameterValue ("attack");
    pADecay    = apvts.getRawParameterValue ("adecay");
    pLength    = apvts.getRawParameterValue ("length");
    pRelease   = apvts.getRawParameterValue ("release");
    pAccent    = apvts.getRawParameterValue ("accent");
    pGlide     = apvts.getRawParameterValue ("glide");
    pDrive     = apvts.getRawParameterValue ("drive");
    pGain      = apvts.getRawParameterValue ("gain");
    pKeyTrack  = apvts.getRawParameterValue ("keytrack");
    pAnalog    = apvts.getRawParameterValue ("analog");

    lastStyle = pStyle->getIndex();
    apvts.addParameterListener ("style", this);
    heldNotes.reserve (128);
}

PsyRollProcessor::~PsyRollProcessor()
{
    apvts.removeParameterListener ("style", this);
    cancelPendingUpdate();
}

bool PsyRollProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PsyRollProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    freePpq = 0.0;
}

// When the style changes (and Auto Sound is on), load that style's starting sound.
// Runs on the message thread; parameter listeners can be called from the audio thread.
void PsyRollProcessor::parameterChanged (const juce::String&, float) { triggerAsyncUpdate(); }

void PsyRollProcessor::handleAsyncUpdate()
{
    const int s = pStyle->getIndex();
    if (s == lastStyle.load()) return;
    lastStyle = s;
    if (pAutoSound->get()) applyStylePreset (s);
}

void PsyRollProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        param->endChangeGesture();
    }
}

void PsyRollProcessor::applySynth (const psyroll::SynthParams& p)
{
    setParam ("wave", (float) p.wave);
    setParam ("sub", p.subLevel * 100.f);
    setParam ("cutoff", p.cutoffHz);
    setParam ("reso", p.resonance * 100.f);
    setParam ("envamt", p.envOctaves);
    setParam ("fdecay", p.filterDecayMs);
    setParam ("attack", p.attackMs);
    setParam ("adecay", p.ampDecayMs);
    setParam ("length", p.length * 100.f);
    setParam ("release", p.releaseMs);
    setParam ("accent", p.accent * 100.f);
    setParam ("glide", p.glideMs);
    setParam ("drive", p.drive * 100.f);
    setParam ("retrig", p.retrigger ? 1.f : 0.f);
    setParam ("keytrack", p.keyTrack * 100.f);
    setParam ("analog", p.analog * 100.f);
}

void PsyRollProcessor::applyStylePreset (int styleIndex)
{
    applySynth (psyroll::presetFor ((psyroll::Style) styleIndex));
}

// ---------------------------------------------------------------- presets
juce::File PsyRollProcessor::getPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("SHAMAN APE").getChildFile ("PsyRoll").getChildFile ("Presets");
}

juce::StringArray PsyRollProcessor::getFactoryPresetNames() const
{
    juce::StringArray names;
    for (const auto& p : psyroll::factoryPresets()) names.add (p.name);
    return names;
}

juce::StringArray PsyRollProcessor::getUserPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : getPresetFolder().findChildFiles (juce::File::findFiles, false, "*.psyroll"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::String PsyRollProcessor::getCurrentPresetName() const
{
    return apvts.state.getProperty ("presetName", "Goa Roll A").toString();
}

void PsyRollProcessor::loadFactoryPreset (int index)
{
    const auto& bank = psyroll::factoryPresets();
    if (index < 0 || index >= (int) bank.size()) return;
    const auto& p = bank[(size_t) index];

    lastStyle = (int) p.style;   // set first: the style change must not trigger Auto Sound
    setParam ("style", (float) (int) p.style);
    setParam ("variation", p.variation * 100.f);
    setParam ("seed", (float) p.seed);
    setParam ("firstvel", p.firstNoteVel * 100.f);
    setParam ("scale", (float) (int) p.scale);
    applySynth (p.synth);
    apvts.state.setProperty ("presetName", juce::String (p.name), nullptr);
}

bool PsyRollProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto folder = getPresetFolder();
    if (! folder.createDirectory()) return false;

    auto state = apvts.copyState();
    state.setProperty ("presetName", name, nullptr);
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + ".psyroll"))) return false;
    apvts.state.setProperty ("presetName", name, nullptr);
    return true;
}

bool PsyRollProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::parseXML (getPresetFolder().getChildFile (name + ".psyroll"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType().toString())) return false;

    // find the style first, so loading it does not trigger Auto Sound
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        if (e->getStringAttribute ("id") == "style")
            lastStyle = (int) e->getDoubleAttribute ("value");

    // A preset is a sound + pattern. Keep how you play it (mode, key, octave, auto sound) as it is.
    const juce::StringArray keep { "playmode", "key", "octave", "autosound" };
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        if (! keep.contains (e->getStringAttribute ("id")))
            setParam (e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));

    apvts.state.setProperty ("presetName", name, nullptr);
    return true;
}

bool PsyRollProcessor::deleteUserPreset (const juce::String& name)
{
    return getPresetFolder().getChildFile (name + ".psyroll").deleteFile();
}

void PsyRollProcessor::updateEngine()
{
    auto& pp = engine.pattern;
    pp.style = (psyroll::Style) pStyle->getIndex();
    pp.variation = pVariation->load() / 100.f;
    pp.firstNoteVel = pFirstVel->load() / 100.f;
    pp.seed = (uint32_t) pSeed->get();

    auto& s = engine.synth;
    s.wave = pWave->getIndex();
    s.subLevel = pSub->load() / 100.f;
    s.cutoffHz = pCutoff->load();
    s.resonance = pReso->load() / 100.f;
    s.envOctaves = pEnvAmt->load();
    s.filterDecayMs = pFDecay->load();
    s.attackMs = pAttack->load();
    s.ampDecayMs = pADecay->load();
    s.length = pLength->load() / 100.f;
    s.releaseMs = pRelease->load();
    s.accent = pAccent->load() / 100.f;
    s.glideMs = pGlide->load();
    s.drive = pDrive->load() / 100.f;
    s.gainDb = pGain->load();
    s.retrigger = pRetrig->get();
    s.keyTrack = pKeyTrack->load() / 100.f;
    s.analog = pAnalog->load() / 100.f;

    engine.scale = (psyroll::ScaleType) pScale->getIndex();
    engine.octaveShift = pOctave->get();
}

void PsyRollProcessor::renderSegment (float* out, int start, int end, bool hostPlaying, double hostPpq, double bpm)
{
    const int len = end - start;
    if (len <= 0) return;

    const bool always = pPlayMode->getIndex() == 1;
    const bool held = ! heldNotes.empty();

    if (always) engine.rootMidi = 24 + pKey->getIndex();   // C1..B1 (32.7 - 61.7 Hz)
    else if (held) engine.rootMidi = heldNotes.back();

    const double ppqPerSample = bpm / (60.0 * sr);
    bool running;
    double ppq;
    if (hostPlaying)
    {
        running = always || held;
        ppq = hostPpq + start * ppqPerSample;
    }
    else
    {
        // Transport stopped: holding a key still plays, on an internal clock at the host tempo.
        running = held;
        ppq = freePpq;
        freePpq += len * ppqPerSample;
    }
    engine.render (out + start, len, ppq, bpm, running);
}

void PsyRollProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    updateEngine();

    bool hostPlaying = false;
    double ppq = 0.0, bpm = 140.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }

    const int n = buffer.getNumSamples();
    float* out = buffer.getWritePointer (0);
    int cursor = 0;

    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, n, meta.samplePosition);
        renderSegment (out, cursor, t, hostPlaying, ppq, bpm);
        cursor = t;

        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            if (heldNotes.empty() && ! hostPlaying) { freePpq = 0.0; engine.resetTransport(); }
            if (heldNotes.size() < 128) heldNotes.push_back (m.getNoteNumber());
        }
        else if (m.isNoteOff())
        {
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            heldNotes.clear();
            engine.release();
        }
    }
    renderSegment (out, cursor, n, hostPlaying, ppq, bpm);

    for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, n);   // mono bass: identical L/R, so the sub is always mono
}

void PsyRollProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PsyRollProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            lastStyle = pStyle->getIndex();   // don't overwrite the saved sound with a style preset
            cancelPendingUpdate();
        }
}

juce::AudioProcessorEditor* PsyRollProcessor::createEditor() { return new PsyRollEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyRollProcessor(); }
