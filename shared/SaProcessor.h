// SHAMAN APE shared plug-in plumbing: table driven parameters, factory presets, A/B slots, state, host info.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace pt {

enum Kind { Float, Choice, Bool, Int };
enum Unit { None, Pct, Db, Hz, Ms, Deg, Ratio, Semis };

struct Def {
    const char* id; std::string name; Kind kind;
    float lo = 0.0f, hi = 1.0f, def = 0.0f;
    Unit unit = None; float skewMid = 0.0f;       // skewMid: value shown at the middle of the knob (0 = linear)
    std::vector<std::string> choices;
};
inline Def fl(const char* id, std::string name, float lo, float hi, float def, Unit u = None, float skewMid = 0.0f) { return { id, name, Float, lo, hi, def, u, skewMid, {} }; }
inline Def it(const char* id, const char* name, int lo, int hi, int def) { return { id, name, Int, (float) lo, (float) hi, (float) def, None, 0.0f, {} }; }
inline Def bo(const char* id, const char* name, bool def) { return { id, name, Bool, 0.0f, 1.0f, def ? 1.0f : 0.0f, None, 0.0f, {} }; }
inline Def ch(const char* id, const char* name, std::vector<std::string> c, int def = 0) { return { id, name, Choice, 0.0f, (float) c.size() - 1.0f, (float) def, None, 0.0f, std::move(c) }; }

inline juce::String fmt(Unit u, float v) {
    switch (u) {
        case Pct:   return juce::String((int) std::lround(v * 100.0f)) + " %";
        case Db:    return juce::String(v, 1) + " dB";
        case Hz:    return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " kHz" : juce::String((int) std::lround(v)) + " Hz";
        case Ms:    return juce::String(v, v < 10.0f ? 2 : 1) + " ms";
        case Deg:   return juce::String((int) std::lround(v)) + " deg";
        case Ratio: return juce::String(v, 2) + " x";
        case Semis: return juce::String(v, 1) + " st";
        default:    return juce::String(v, 2);
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout(const std::vector<Def>& defs) {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& d : defs) {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind) {
            case Float: {
                juce::NormalisableRange<float> r(d.lo, d.hi);
                if (d.skewMid > d.lo && d.skewMid < d.hi) r.setSkewForCentre(d.skewMid);
                const Unit u = d.unit;
                auto at = juce::AudioParameterFloatAttributes()
                              .withStringFromValueFunction([u](float v, int) { return fmt(u, v); })
                              .withValueFromStringFunction([u](const juce::String& s) {
                                  float v = s.getFloatValue();
                                  if (u == Pct) v *= 0.01f;
                                  if (u == Hz && s.containsIgnoreCase("k")) v *= 1000.0f;
                                  return v; });
                l.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def, at));
                break; }
            case Choice: {
                juce::StringArray sa; for (auto& c : d.choices) sa.add(c);
                l.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, sa, (int) d.def));
                break; }
            case Bool: l.add(std::make_unique<juce::AudioParameterBool>(pid, d.name, d.def > 0.5f)); break;
            case Int:  l.add(std::make_unique<juce::AudioParameterInt>(pid, d.name, (int) d.lo, (int) d.hi, (int) d.def)); break;
        }
    }
    return l;
}

struct Preset { const char* name; std::vector<std::pair<const char*, float>> v; };

} // namespace pt

//==============================================================================
class SaProcessor : public juce::AudioProcessor {
public:
    struct Info { const char* name; bool midiIn = false; bool midiOut = false; };

    SaProcessor(const BusesProperties& buses, Info i, std::vector<pt::Def> d, std::vector<pt::Preset> p)
        : AudioProcessor(buses), info(i), defs(std::move(d)), presets(std::move(p)),
          apvts(*this, nullptr, "STATE", pt::makeLayout(defs)) {
        if (presets.empty() || std::strcmp(presets[0].name, "Init") != 0) presets.insert(presets.begin(), pt::Preset { "Init", {} });
        for (auto& x : defs) raw.push_back(apvts.getRawParameterValue(x.id));
    }

    // parameters
    float get(const char* id) const {
        for (size_t i = 0; i < defs.size(); ++i) if (std::strcmp(defs[i].id, id) == 0) return raw[i]->load();
        jassertfalse; return 0.0f;
    }
    int geti(const char* id) const { return (int) std::lround(get(id)); }
    void setParam(const char* id, float value) {
        if (auto* p = apvts.getParameter(id)) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(value)); p->endChangeGesture(); }
    }

    // presets (shown in the editor's preset box)
    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName(int i) override { return i >= 0 && i < (int) presets.size() ? presets[(size_t) i].name : ""; }
    void changeProgramName(int, const juce::String&) override {}
    // The HOST may call setCurrentProgram() right after it restored a project (or again with the number it already has).
    // Applying a preset resets every knob, so such calls are ignored; only the preset box in the editor (applyProgram) really applies one.
    bool hostProgramCallIgnored(int i) const { return i == program || juce::Time::getMillisecondCounter() - lastStateLoad < 4000u; }
    void setCurrentProgram(int i) override { if (i < 0 || i >= (int) presets.size() || hostProgramCallIgnored(i)) return; applyProgram(i); }
    void applyProgram(int i) {
        if (i < 0 || i >= (int) presets.size()) return;
        program = i;
        for (auto& d : defs) if (auto* p = apvts.getParameter(d.id)) p->setValueNotifyingHost(p->convertTo0to1(d.def));
        for (auto& kv : presets[(size_t) i].v) if (auto* p = apvts.getParameter(kv.first)) p->setValueNotifyingHost(p->convertTo0to1(kv.second));
    }

    // A / B: two complete settings
    int activeSlot() const { return slot; }
    void selectSlot(int s) {
        if (s == slot) return;
        slotState[slot] = apvts.copyState();
        if (slotState[s].isValid()) apvts.replaceState(slotState[s]);
        slot = s;
    }

    // state
    void getStateInformation(juce::MemoryBlock& dest) override {
        auto st = apvts.copyState();
        st.setProperty("activeSlot", slot, nullptr);
        st.setProperty("program", program, nullptr);
        if (slotState[1 - slot].isValid()) st.setProperty("otherSlot", slotState[1 - slot].toXmlString(), nullptr);
        if (auto xml = st.createXml()) copyXmlToBinary(*xml, dest);
    }
    void setStateInformation(const void* data, int size) override {
        lastStateLoad = juce::Time::getMillisecondCounter();
        if (auto xml = getXmlFromBinary(data, size)) {
            auto st = juce::ValueTree::fromXml(*xml);
            if (!st.isValid()) return;
            slot = (int) st.getProperty("activeSlot", 0) == 1 ? 1 : 0;
            program = juce::jlimit(0, (int) presets.size() - 1, (int) st.getProperty("program", 0));
            const auto other = st.getProperty("otherSlot", "").toString();
            if (other.isNotEmpty()) { auto o = juce::ValueTree::fromXml(other); if (o.isValid()) slotState[1 - slot] = o; }
            st.removeProperty("otherSlot", nullptr); st.removeProperty("activeSlot", nullptr); st.removeProperty("program", nullptr);
            apvts.replaceState(st);
        }
    }

    // plug-in description
    const juce::String getName() const override { return info.name; }
    bool acceptsMidi() const override { return info.midiIn; }
    bool producesMidi() const override { return info.midiOut; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return true; }
    void releaseResources() override {}

    // host transport
    struct Host { bool valid = false, playing = false; double ppq = 0.0, bpm = 120.0; };
    Host readHost() {
        Host h;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) h.bpm = *b;
            if (auto q = pos->getPpqPosition()) { h.valid = true; h.ppq = *q; }
            h.playing = pos->getIsPlaying();
        }
        if (h.bpm < 20.0 || h.bpm > 400.0) h.bpm = 120.0;
        return h;
    }

    const std::vector<pt::Def>& paramDefs() const { return defs; }
    juce::AudioProcessorValueTreeState& state() { return apvts; }

protected:
    Info info;
    std::vector<pt::Def> defs;
    std::vector<pt::Preset> presets;
public:
    juce::AudioProcessorValueTreeState apvts;
protected:
    std::vector<std::atomic<float>*> raw;
    int program = 0, slot = 0;
    juce::uint32 lastStateLoad = 0;
    juce::ValueTree slotState[2];
};
