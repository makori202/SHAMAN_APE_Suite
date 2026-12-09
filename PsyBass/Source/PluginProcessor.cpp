#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using APVTS = juce::AudioProcessorValueTreeState;
using FA = juce::AudioParameterFloatAttributes;

static juce::String noteName(int n) {
    static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    n = juce::jlimit(0, 127, n);
    return juce::String(nm[n % 12]) + juce::String(n / 12 - 2);     // Ableton naming: C3 = MIDI 60
}

static std::function<juce::String(float, int)> formatterFor(pb::Fmt f) {
    using F = pb::Fmt;
    switch (f) {
        case F::Db:   return [](float v, int) { return juce::String(v, 1) + " dB"; };
        case F::Ms:   return [](float v, int) { return juce::String(v, v < 10.0f ? 2 : 1) + " ms"; };
        case F::Pct:  return [](float v, int) { return juce::String((int) std::round(v)) + " %"; };
        case F::Deg:  return [](float v, int) { return juce::String((int) std::round(v)) + " deg"; };
        case F::Ct:   return [](float v, int) { return juce::String(v, 1) + " ct"; };
        case F::Num2: return [](float v, int) { return juce::String(v, 2); };
        case F::Hz:   return [](float v, int) { return v < 1000.0f ? juce::String((int) std::round(v)) + " Hz" : juce::String(v / 1000.0f, 2) + " kHz"; };
        case F::Int:  return [](float v, int) { return juce::String((int) std::round(v)); };
        case F::Note: return [](float v, int) { return noteName((int) std::round(v)); };
        default:      return [](float v, int) { return juce::String(v, 2); };
    }
}

APVTS::ParameterLayout PsyBassProcessor::createLayout() {
    APVTS::ParameterLayout layout;
    for (const auto& d : pb::paramDefs()) {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind) {
            case pb::Kind::Float: {
                juce::NormalisableRange<float> r(d.lo, d.hi, d.interval);
                if (d.centre > 0.0f) r.setSkewForCentre(d.centre);
                layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                           FA().withStringFromValueFunction(formatterFor(d.fmt))));
                break;
            }
            case pb::Kind::Choice: {
                juce::StringArray items; items.addTokens(d.choices, "|", "");
                layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, items, (int) d.def));
                break;
            }
            case pb::Kind::Bool:
                layout.add(std::make_unique<juce::AudioParameterBool>(pid, d.name, d.def > 0.5f));
                break;
        }
    }
    return layout;
}

PsyBassProcessor::PsyBassProcessor()
    : AudioProcessor(BusesProperties()
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "PsyBassState", createLayout())
{
    applyProgram(1);   // start on a real sound ("Full-On Rolling Saw") instead of the bare Init patch
}

bool PsyBassProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (!layouts.inputBuses.isEmpty()) {
        const auto sc = layouts.inputBuses[0];
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

void PsyBassProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate);
    roller.reset();
    const size_t sz = (size_t) juce::jmax(samplesPerBlock, 4096);
    for (auto& s : scratch) s.assign(sz, 0.0f);
}

void PsyBassProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;

    // 1) copy the sidechain input BEFORE touching the output: JUCE maps input and output buses onto the same channels
    const float* scL = nullptr;
    const float* scR = nullptr;
    const int maxChunk = (int) scratch[0].size();
    bool haveSc = false;
    if (auto* sb = getBus(true, 0); sb != nullptr && sb->isEnabled()) {
        auto sc = getBusBuffer(buffer, true, 0);
        const int nc = sc.getNumChannels();
        if (nc > 0 && n <= maxChunk) {
            std::copy(sc.getReadPointer(0), sc.getReadPointer(0) + n, scratch[0].begin());
            const float* r = sc.getReadPointer(nc > 1 ? 1 : 0);
            std::copy(r, r + n, scratch[1].begin());
            haveSc = true;
        }
    }
    if (haveSc) { scL = scratch[0].data(); scR = scratch[1].data(); }

    // 2) output
    auto out = getBusBuffer(buffer, false, 0);
    out.clear();
    if (out.getNumChannels() < 1) return;
    float* L = out.getWritePointer(0);
    float* R = out.getNumChannels() > 1 ? out.getWritePointer(1) : L;

    // 3) transport
    pb::Transport tr;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto ppq = pos->getPpqPosition()) {
                tr.valid = true; tr.ppq = *ppq; tr.playing = pos->getIsPlaying();
                if (auto bpm = pos->getBpm()) { tr.bpm = *bpm; lastBpm.store(*bpm); }
            }
        }
    }
    lastPlaying.store(tr.valid && tr.playing);

    const pb::Getter get = [this](const char* id) { return val(id); };
    const auto p = pb::toParams(get);
    const auto rc = pb::toRoller(get);
    const int kickNote = (int) std::lround(val("kickNote"));
    const bool midiKick = p.duckMode == 4;
    const bool rolling = rc.pattern > 0;
    const double sr = engine.sampleRate;
    const double beatsPerSample = (juce::jlimit(20.0, 400.0, tr.bpm) / 60.0) / sr;

    if (rolling != wasRolling) { roller.reset(); engine.allNotesOff(); wasRolling = rolling; }

    // 4) render in segments between MIDI events (sample accurate notes, kick triggers and roller steps)
    int pos = 0;
    auto renderTo = [&](int end) {
        while (pos < end) {
            const int len = juce::jmin(end - pos, maxChunk);
            pb::Transport t = tr;
            t.ppq = tr.ppq + (double) pos * beatsPerSample;
            engine.process(L + pos, R + pos, scL ? scL + pos : nullptr, scR ? scR + pos : nullptr, len, p, t);
            pos += len;
        }
    };
    auto rollSegment = [&](int a, int b) {
        if (a >= b) return;
        rollEv.clear();
        roller.render(tr.ppq + (double) a * beatsPerSample - (double) rc.offsetMs * 0.001 * tr.bpm / 60.0, tr.bpm, sr, b - a, rc, tr.valid && tr.playing, rollEv);
        for (const auto& e : rollEv) {
            renderTo(a + e.sample);
            if (e.on) engine.noteOn(e.note, e.vel, p); else engine.noteOff(e.note, p);
        }
        renderTo(b);
    };
    auto handle = [&](const juce::MidiMessage& msg) {
        if (msg.isNoteOnOrOff()) {
            const int nn = msg.getNoteNumber();
            if (midiKick && nn == kickNote) { if (msg.isNoteOn()) engine.kickTrigger(); return; }
            if (rolling) { if (msg.isNoteOn()) roller.noteOn(nn); else roller.noteOff(nn); return; }
            if (msg.isNoteOn()) engine.noteOn(nn, msg.getFloatVelocity(), p); else engine.noteOff(nn, p);
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            engine.allNotesOff(); roller.reset();
        }
    };

    {   // test note from the HOLD TO PLAY button
        const int a = auditionReq.exchange(-1);
        if (a == 1) midi.addEvent(juce::MidiMessage::noteOn(1, 41, (juce::uint8) 105), 0);
        else if (a == 0) midi.addEvent(juce::MidiMessage::noteOff(1, 41), 0);
    }
    auto it = midi.begin();
    int seg = 0;
    for (;;) {
        const int next = (it == midi.end()) ? n : juce::jlimit(seg, n, (*it).samplePosition);
        if (rolling) rollSegment(seg, next); else renderTo(next);
        seg = next;
        if (it == midi.end()) break;
        while (it != midi.end() && (*it).samplePosition <= next) { handle((*it).getMessage()); ++it; }
    }
}

//==============================================================================
void PsyBassProcessor::autoTiming() {
    const double bpm = lastBpm.load();
    if (bpm < 40.0 || bpm > 300.0) {
        status = "AUTO TIMING needs the tempo from your DAW. Press play once, then try again.";
        return;
    }
    auto setP = [this](const char* id, float plain) {
        if (auto* q = apvts.getParameter(id)) {
            q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(plain)); q->endChangeGesture();
        }
    };
    const double period = 60000.0 / bpm;
    const float hold = 25.0f;
    const float rel = (float) juce::jlimit(40.0, 260.0, 0.24 * period - hold);
    setP("hold", hold); setP("duckRelease", rel); setP("duckAttack", 0.5f); setP("shape", 1.5f);
    setP("gridDiv", 1.0f);
    status = "AUTO TIMING: " + juce::String(bpm, 0) + " BPM -> hold " + juce::String((int) hold)
           + " ms, release " + juce::String((int) std::round(rel)) + " ms, grid 1/4. Tweak by ear.";
}

//==============================================================================
int PsyBassProcessor::getNumPrograms() { return (int) pb::presets().size(); }
const juce::String PsyBassProcessor::getProgramName(int index) {
    if (index < 0 || index >= getNumPrograms()) return {};
    return pb::presets()[(size_t) index].name;
}
void PsyBassProcessor::setCurrentProgram(int index) {
    if (index < 0 || index >= getNumPrograms()) return;
    if (index == currentPreset || juce::Time::getMillisecondCounter() - lastStateLoad < 4000u) return;   // the host re-sending the program must not reset the knobs
    applyProgram(index);
}
void PsyBassProcessor::applyProgram(int index) {
    if (index < 0 || index >= getNumPrograms()) return;
    currentPreset = index;
    for (auto* q : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q))
            r->setValueNotifyingHost(r->getDefaultValue());
    for (auto& kv : pb::presets()[(size_t) index].v)
        if (auto* r = apvts.getParameter(kv.first)) r->setValueNotifyingHost(r->convertTo0to1(kv.second));
}

void PsyBassProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentPreset, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml) copyXmlToBinary(*xml, destData);
}
void PsyBassProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    lastStateLoad = juce::Time::getMillisecondCounter();
    if (xml && xml->hasTagName(apvts.state.getType())) {
        auto st = juce::ValueTree::fromXml(*xml);
        if (st.hasProperty("program")) { currentPreset = juce::jlimit(0, getNumPrograms() - 1, (int) st.getProperty("program")); st.removeProperty("program", nullptr); }
        apvts.replaceState(st);
    }
}

juce::AudioProcessorEditor* PsyBassProcessor::createEditor() { return new PsyBassEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyBassProcessor(); }
