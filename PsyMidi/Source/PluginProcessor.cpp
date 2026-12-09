#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

namespace {
const char* kIds[] = { "style", "role", "root", "scale", "bars", "grid", "octave", "density", "variation", "swing", "humanize",
                       "length", "accent", "kickHole", "seed", "out",
                       "range", "tension", "jumps", "repeat", "slide", "dynamics", "fxType" };
const int kBars[] = { 1, 2, 4, 8, 16 };
}

juce::AudioProcessorValueTreeState::ParameterLayout PsyMidiProcessor::makeLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [](const char* s) { return ParameterID { s, 1 }; };
    StringArray styles, roles, roots { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, sc;
    for (int i = 0; i < pm::kNumStyles; ++i) styles.add(pm::styleInfo(i).name);
    for (int i = 0; i < pm::kNumRoles; ++i) roles.add(pm::roleName(i));
    for (auto& s : pm::scales()) sc.add(s.name);
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String((int) std::lround(v * 100.0f)) + " %"; });
    l.add(std::make_unique<AudioParameterChoice>(pid("style"), "Style", styles, 0));
    l.add(std::make_unique<AudioParameterChoice>(pid("role"), "Part", roles, 0));
    l.add(std::make_unique<AudioParameterChoice>(pid("root"), "Root", roots, 5));
    l.add(std::make_unique<AudioParameterChoice>(pid("scale"), "Scale", sc, 0));
    l.add(std::make_unique<AudioParameterChoice>(pid("bars"), "Bars", StringArray { "1", "2", "4", "8", "16" }, 1));
    l.add(std::make_unique<AudioParameterChoice>(pid("grid"), "Grid", StringArray { "1/16", "1/16T", "1/8", "1/32" }, 0));
    l.add(std::make_unique<AudioParameterInt>(pid("octave"), "Octave", -2, 2, 0));
    l.add(std::make_unique<AudioParameterFloat>(pid("density"), "Density", NormalisableRange<float>(0.0f, 1.0f), 0.85f, pct));
    l.add(std::make_unique<AudioParameterFloat>(pid("variation"), "Variation", NormalisableRange<float>(0.0f, 1.0f), 0.35f, pct));
    l.add(std::make_unique<AudioParameterFloat>(pid("swing"), "Swing", NormalisableRange<float>(0.0f, 1.0f), 0.0f, pct));
    l.add(std::make_unique<AudioParameterFloat>(pid("humanize"), "Humanize", NormalisableRange<float>(0.0f, 1.0f), 0.25f, pct));
    l.add(std::make_unique<AudioParameterFloat>(pid("length"), "Note Length", NormalisableRange<float>(0.2f, 1.0f), 0.9f, pct));
    l.add(std::make_unique<AudioParameterChoice>(pid("accent"), "Accent", StringArray { "Soft after kick", "Loud after kick", "Flat" }, 0));
    l.add(std::make_unique<AudioParameterBool>(pid("kickHole"), "Kick Hole", true));
    l.add(std::make_unique<AudioParameterInt>(pid("seed"), "Seed", 1, 99999, 1));
    l.add(std::make_unique<AudioParameterBool>(pid("out"), "MIDI Out", true));
    auto pctN = AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String((int) std::lround(v * 100.0f)) + " %"; });
    l.add(std::make_unique<AudioParameterFloat>(pid("range"), "Range", NormalisableRange<float>(0.0f, 1.0f), 0.5f, pctN));
    l.add(std::make_unique<AudioParameterFloat>(pid("tension"), "Tension", NormalisableRange<float>(0.0f, 1.0f), 0.5f, pctN));
    l.add(std::make_unique<AudioParameterFloat>(pid("jumps"), "Octave Jumps", NormalisableRange<float>(0.0f, 1.0f), 0.5f, pctN));
    l.add(std::make_unique<AudioParameterFloat>(pid("repeat"), "Repeat", NormalisableRange<float>(0.0f, 1.0f), 0.5f, pctN));
    l.add(std::make_unique<AudioParameterFloat>(pid("slide"), "Slide", NormalisableRange<float>(0.0f, 1.0f), 0.3f, pctN));
    l.add(std::make_unique<AudioParameterFloat>(pid("dynamics"), "Dynamics", NormalisableRange<float>(0.0f, 1.0f), 0.5f, pctN));
    StringArray fxs; for (int i = 0; i < pm::kNumFxTypes; ++i) fxs.add(pm::fxTypeName(i));
    l.add(std::make_unique<AudioParameterChoice>(pid("fxType"), "FX Type", fxs, 0));
    l.add(std::make_unique<AudioParameterInt>(pid("lockMask"), "Bar Lock", 0, 65535, 0));
    return l;
}

PsyMidiProcessor::PsyMidiProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PsyMidi", makeLayout()) {
    evs.reserve(4096);
    for (auto* id : kIds) apvts.addParameterListener(id, this);
    hist.push_back((int) *apvts.getRawParameterValue("seed"));
    regenerate();
}

PsyMidiProcessor::~PsyMidiProcessor() {
    cancelPendingUpdate();
    for (auto* id : kIds) apvts.removeParameterListener(id, this);
}

pm::GenParams PsyMidiProcessor::currentParams() const {
    auto v = [&](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    pm::GenParams g;
    g.style = (int) v("style"); g.role = (int) v("role"); g.root = (int) v("root"); g.scale = (int) v("scale");
    g.bars = kBars[std::max(0, std::min(4, (int) v("bars")))]; g.grid = (int) v("grid"); g.octave = (int) v("octave");
    g.density = v("density"); g.variation = v("variation"); g.swing = v("swing"); g.humanize = v("humanize"); g.length = v("length");
    g.accent = (int) v("accent"); g.kickHole = v("kickHole") > 0.5f; g.seed = (uint32_t) v("seed");
    g.range = v("range"); g.tension = v("tension"); g.jumps = v("jumps"); g.repeat = v("repeat"); g.slide = v("slide"); g.dynamics = v("dynamics"); g.fxType = (int) v("fxType");
    return g;
}

void PsyMidiProcessor::regenerate() {
    auto gp = currentParams();
    auto gen = std::make_shared<GenPattern>();
    gen->pat = pm::generate(gp); gen->role = gp.role; gen->style = gp.style;
    const int mask = (int) apvts.getRawParameterValue("lockMask")->load();
    {
        const juce::SpinLock::ScopedLockType l(lock);
        // locked bars keep what was playing, as long as it is the same part with the same length
        if (mask != 0 && pattern && pattern->role == gp.role) gen->pat = pm::spliceLocked(gen->pat, pattern->pat, mask);
        graveyard.push_back(pattern);
        pattern = gen;
        if (graveyard.size() > 8) graveyard.erase(graveyard.begin());
    }
    version.fetch_add(1);
}

void PsyMidiProcessor::setSeedParam(int seed) {
    if (auto* p = apvts.getParameter("seed")) p->setValueNotifyingHost(p->convertTo0to1((float) seed));
}

void PsyMidiProcessor::dice() {
    juce::Random r;
    const int s = 1 + r.nextInt(99999);
    hist.resize((size_t) histPos + 1); hist.push_back(s); ++histPos;
    setSeedParam(s);
}
void PsyMidiProcessor::undo() { if (canUndo()) { --histPos; setSeedParam(hist[(size_t) histPos]); } }
void PsyMidiProcessor::redo() { if (canRedo()) { ++histPos; setSeedParam(hist[(size_t) histPos]); } }

void PsyMidiProcessor::selectSlot(int s) {
    if (s == slot) return;
    slotState[slot] = apvts.copyState();
    if (slotState[s].isValid()) apvts.replaceState(slotState[s]);
    slot = s;
    hist.assign(1, (int) *apvts.getRawParameterValue("seed")); histPos = 0;
    regenerate();
}

double PsyMidiProcessor::bpmForFile() const {
    const double h = hostBpm.load();
    return h > 20.0 ? h : (double) pm::styleInfo(currentParams().style).bpmDef;
}

juce::String PsyMidiProcessor::suggestedFileName() const {
    static const char* roots[] = { "C", "Cs", "D", "Ds", "E", "F", "Fs", "G", "Gs", "A", "As", "B" };
    const auto g = currentParams();
    juce::String s = "SHAMAN_APE_" + juce::String(pm::styleInfo(g.style).name).retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ-") + "_"
                   + juce::String(pm::roleName(g.role)).retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ") + "_"
                   + roots[g.root] + juce::String(pm::scales()[(size_t) g.scale].name).retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz")
                   + "_" + juce::String(g.bars) + "bars_" + juce::String((int) std::lround(bpmForFile())) + "bpm_s" + juce::String((int) g.seed);
    return s + ".mid";
}

bool PsyMidiProcessor::writeMidi(const juce::File& f) const {
    auto p = getPattern();
    if (p == nullptr) return false;
    const auto bytes = pm::toMidiFile(p->pat, bpmForFile(), p->role == pm::Drums);
    f.deleteFile();
    juce::FileOutputStream os(f);
    return os.openedOk() && os.write(bytes.data(), bytes.size()) && (os.flush(), true);
}

juce::File PsyMidiProcessor::tempMidiFile() const {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ShamanApe_PsyMidi");
    dir.createDirectory();
    return dir.getChildFile(suggestedFileName());
}

juce::File PsyMidiProcessor::midiFolder() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SHAMAN APE").getChildFile("PsyMidi");
    if (!dir.createDirectory().wasOk() || !dir.hasWriteAccess())
        dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ShamanApe_PsyMidi");
    dir.createDirectory();
    return dir;
}
juce::File PsyMidiProcessor::persistentMidiFile() const { return midiFolder().getChildFile(suggestedFileName()); }

//==============================================================================
void PsyMidiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals nd;
    buffer.clear();
    midi.clear();
    const int n = buffer.getNumSamples();

    {   // pick up a new pattern without ever blocking
        const juce::SpinLock::ScopedTryLockType l(lock);
        if (l.isLocked() && audioVersion != version.load()) { audioPattern = pattern; audioVersion = version.load(); flushRequested = true; }
    }
    const int ch = (audioPattern && audioPattern->role == pm::Drums) ? 10 : 1;
    auto flush = [&](int at) {
        for (int p = 0; p < 128; ++p) if (active[p]) { midi.addEvent(juce::MidiMessage::noteOff(ch, p), at); active[p] = false; }
    };

    bool playing = false; double ppq0 = 0.0, bpm = 120.0;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) {
        playing = pos->getIsPlaying();
        if (auto q = pos->getPpqPosition()) ppq0 = *q; else playing = false;
        if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store(bpm); }
    }
    const bool outOn = apvts.getRawParameterValue("out")->load() > 0.5f;
    uiPlaying.store(playing && outOn);

    if (!playing || !outOn || audioPattern == nullptr || bpm < 20.0) { flush(0); wasPlaying = false; expectedPpq = -1.0; flushRequested = false; return; }

    const double spq = sampleRate * 60.0 / bpm, ppq1 = ppq0 + (double) n / spq;
    if (flushRequested || (wasPlaying && std::abs(ppq0 - expectedPpq) > 0.02)) { flush(0); flushRequested = false; }
    wasPlaying = true; expectedPpq = ppq1;

    const double L = audioPattern->pat.bars * 4.0;
    uiPpq.store(std::fmod(std::max(0.0, ppq0), L));
    evs.clear();
    const long k0 = (long) std::floor(ppq0 / L), k1 = (long) std::floor((ppq1 - 1.0e-9) / L);
    for (long k = k0; k <= k1; ++k) {
        const double base = (double) k * L;
        for (auto& nt : audioPattern->pat.notes) {
            const double on = base + (double) nt.tick / pm::kPPQ, off = on + (double) nt.len / pm::kPPQ;
            if (on >= ppq0 && on < ppq1 && evs.size() < evs.capacity() - 1)
                evs.push_back({ std::min(n - 1, (int) std::floor((on - ppq0) * spq)), true, nt.pitch, nt.vel });
            if (off >= ppq0 && off < ppq1 && evs.size() < evs.capacity() - 1)
                evs.push_back({ std::min(n - 1, (int) std::floor((off - ppq0) * spq)), false, nt.pitch, 0 });
        }
    }
    std::sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.sample != b.sample ? a.sample < b.sample : (!a.on && b.on); });
    for (auto& e : evs) {
        if (e.on) { if (active[e.pitch]) midi.addEvent(juce::MidiMessage::noteOff(ch, e.pitch), e.sample);
                    midi.addEvent(juce::MidiMessage::noteOn(ch, e.pitch, (juce::uint8) e.vel), e.sample); active[e.pitch] = true; }
        else if (active[e.pitch]) { midi.addEvent(juce::MidiMessage::noteOff(ch, e.pitch), e.sample); active[e.pitch] = false; }
    }
}

//==============================================================================
juce::AudioProcessorEditor* PsyMidiProcessor::createEditor() { return new PsyMidiEditor(*this); }

void PsyMidiProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto st = apvts.copyState();
    st.setProperty("activeSlot", slot, nullptr);
    if ((int) *apvts.getRawParameterValue("lockMask") != 0) {   // locked bars cannot be re-generated from the knobs, so the pattern itself is stored
        if (auto pat = getPattern()) st.setProperty("lockedPattern", juce::String(pm::patternToString(pat->pat)), nullptr);
    }
    if (slot == 1 && slotState[0].isValid()) st.setProperty("otherSlot", slotState[0].toXmlString(), nullptr);
    if (slot == 0 && slotState[1].isValid()) st.setProperty("otherSlot", slotState[1].toXmlString(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, dest);
}

void PsyMidiProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) {
        auto st = juce::ValueTree::fromXml(*xml);
        if (!st.isValid()) return;
        slot = (int) st.getProperty("activeSlot", 0) == 1 ? 1 : 0;
        const auto other = st.getProperty("otherSlot", "").toString();
        if (other.isNotEmpty()) { auto o = juce::ValueTree::fromXml(other); if (o.isValid()) slotState[1 - slot] = o; }
        st.removeProperty("otherSlot", nullptr); st.removeProperty("activeSlot", nullptr);
        const auto locked = st.getProperty("lockedPattern", "").toString(); st.removeProperty("lockedPattern", nullptr);
        apvts.replaceState(st);
        hist.assign(1, (int) *apvts.getRawParameterValue("seed")); histPos = 0;
        if (locked.isNotEmpty()) {                       // put the saved pattern in place first, then the lock keeps its bars
            pm::Pattern saved; const auto gp = currentParams();
            if (pm::patternFromString(locked.toStdString(), saved) && saved.bars == gp.bars) {
                auto keep = std::make_shared<GenPattern>(); keep->pat = saved; keep->role = gp.role; keep->style = gp.style;
                const juce::SpinLock::ScopedLockType l(lock); graveyard.push_back(pattern); pattern = keep;
            }
        }
        regenerate();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyMidiProcessor(); }
