#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using APVTS = juce::AudioProcessorValueTreeState;
using FA = juce::AudioParameterFloatAttributes;

//==============================================================================
// Text helpers
static juce::String fmtDb(float v, int)   { return juce::String(v, 1) + " dB"; }
static juce::String fmtMs(float v, int)   { return juce::String(v, v < 10.0f ? 2 : 1) + " ms"; }
static juce::String fmtPct(float v, int)  { return juce::String((int) std::round(v)) + " %"; }
static juce::String fmtDeg(float v, int)  { return juce::String((int) std::round(v)) + " deg"; }
static juce::String fmt2(float v, int)    { return juce::String(v, 2); }
static juce::String fmtHz(float v, int)   { return v < 1000.0f ? juce::String((int) std::round(v)) + " Hz"
                                                               : juce::String(v / 1000.0f, 2) + " kHz"; }
static juce::String fmtMono(float v, int) { return v <= 20.5f ? juce::String("Off") : fmtHz(v, 0); }

APVTS::ParameterLayout PsyLockProcessor::createLayout() {
    APVTS::ParameterLayout layout;

    auto addF = [&](const char* id, const char* name, float lo, float hi, float def, float interval,
                    float centre, std::function<juce::String(float, int)> fmt) {
        juce::NormalisableRange<float> r(lo, hi, interval);
        if (centre > 0.0f) r.setSkewForCentre(centre);
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, r, def, FA().withStringFromValueFunction(std::move(fmt))));
    };
    auto addC = [&](const char* id, const char* name, juce::StringArray items, int def) {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { id, 1 }, name, items, def));
    };
    auto addB = [&](const char* id, const char* name, bool def) {
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { id, 1 }, name, def));
    };

    // Trigger
    addC("mode", "Trigger Mode", { "Auto", "Sidechain", "BPM Grid" }, 0);
    addF("thresh", "Threshold", -60.0f, 0.0f, -24.0f, 0.1f, 0.0f, fmtDb);
    addF("scFilter", "SC Filter", 40.0f, 800.0f, 220.0f, 1.0f, 200.0f, fmtHz);
    addC("gridDiv", "Grid", { "1/2", "1/4", "1/8", "1/16" }, 1);
    addF("gridOffset", "Grid Offset", -20.0f, 20.0f, 0.0f, 0.05f, 0.0f, fmtMs);
    // Duck
    addF("subDepth", "Sub Depth", 0.0f, 100.0f, 92.0f, 0.1f, 0.0f, fmtPct);
    addF("topDepth", "Top Depth", 0.0f, 100.0f, 40.0f, 0.1f, 0.0f, fmtPct);
    addF("attack", "Attack", 0.05f, 20.0f, 0.5f, 0.01f, 1.0f, fmtMs);
    addF("hold", "Hold", 0.0f, 250.0f, 30.0f, 0.1f, 40.0f, fmtMs);
    addF("release", "Release", 10.0f, 600.0f, 110.0f, 0.1f, 120.0f, fmtMs);
    addF("shape", "Shape", 0.3f, 3.0f, 1.5f, 0.01f, 1.0f, fmt2);
    addF("lookahead", "Lookahead", 0.0f, 2.0f, 1.0f, 0.01f, 0.0f, fmtMs);
    // Bass
    addF("xover", "Crossover", 60.0f, 400.0f, 140.0f, 1.0f, 150.0f, fmtHz);
    addF("monoBelow", "Mono Below", 20.0f, 300.0f, 120.0f, 1.0f, 100.0f, fmtMono);
    addF("trim", "Bass Trim", -12.0f, 12.0f, 0.0f, 0.1f, 0.0f, fmtDb);
    // Align
    addB("polarity", "Polarity", false);
    addF("phase", "Phase", 0.0f, 180.0f, 0.0f, 1.0f, 0.0f, fmtDeg);
    addF("phaseHz", "Phase @", 30.0f, 120.0f, 55.0f, 0.5f, 0.0f, fmtHz);
    addF("subDelay", "Sub Delay", 0.0f, 6.0f, 0.0f, 0.01f, 0.0f, fmtMs);
    // Output
    addF("mix", "Mix", 0.0f, 100.0f, 100.0f, 0.1f, 0.0f, fmtPct);
    addF("out", "Output", -24.0f, 6.0f, 0.0f, 0.1f, 0.0f, fmtDb);
    addB("listen", "Listen SC", false);
    addB("bypass", "A/B  (A = original)", false);
    return layout;
}

//==============================================================================
PsyLockProcessor::PsyLockProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PsyLockState", createLayout())
{
    auto raw = [this](const char* id) { return apvts.getRawParameterValue(id); };
    pMode = raw("mode"); pThresh = raw("thresh"); pScFilter = raw("scFilter"); pGridDiv = raw("gridDiv");
    pGridOffset = raw("gridOffset"); pSubDepth = raw("subDepth"); pTopDepth = raw("topDepth");
    pAttack = raw("attack"); pHold = raw("hold"); pRelease = raw("release"); pShape = raw("shape");
    pLook = raw("lookahead"); pXover = raw("xover"); pMono = raw("monoBelow"); pPolarity = raw("polarity");
    pPhase = raw("phase"); pPhaseHz = raw("phaseHz"); pSubDelay = raw("subDelay"); pTrim = raw("trim");
    pMix = raw("mix"); pOut = raw("out"); pListen = raw("listen"); pBypass = raw("bypass");
    bypassParam = dynamic_cast<juce::AudioParameterBool*>(apvts.getParameter("bypass"));
}

PsyLockProcessor::~PsyLockProcessor() {
    alive->store(false);
    if (alignThread) alignThread->stopThread(5000);
}

bool PsyLockProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.inputBuses[1];
        if (!sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void PsyLockProcessor::prepareToPlay(double sampleRate, int) {
    lastSampleRate = sampleRate;
    engine.prepare(sampleRate);
    setLatencySamples(engine.latencySamples());
}

psy::Params PsyLockProcessor::readParams() const {
    static const float divs[4] = { 0.5f, 1.0f, 2.0f, 4.0f };
    psy::Params p;
    p.mode = (int) pMode->load();
    p.threshDb = pThresh->load();
    p.scFilterHz = pScFilter->load();
    p.gridDivPerBeat = divs[psy::clampi((int) pGridDiv->load(), 0, 3)];
    p.gridOffsetMs = pGridOffset->load();
    p.subDepth = pSubDepth->load() * 0.01f;
    p.topDepth = pTopDepth->load() * 0.01f;
    p.attackMs = pAttack->load();
    p.holdMs = pHold->load();
    p.releaseMs = pRelease->load();
    p.shape = pShape->load();
    p.lookaheadMs = pLook->load();
    p.xoverHz = pXover->load();
    p.monoBelowHz = pMono->load();
    p.polarity = pPolarity->load() > 0.5f;
    p.phaseDeg = pPhase->load();
    p.phaseHz = pPhaseHz->load();
    p.subDelayMs = pSubDelay->load();
    p.trimDb = pTrim->load();
    p.mix = pMix->load() * 0.01f;
    p.outDb = pOut->load();
    p.listen = pListen->load() > 0.5f;
    p.bypass = pBypass->load() > 0.5f;
    return p;
}

void PsyLockProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    auto mainBus = getBusBuffer(buffer, true, 0);
    const int n = mainBus.getNumSamples();
    if (n == 0 || mainBus.getNumChannels() < 2) return;
    float* L = mainBus.getWritePointer(0);
    float* R = mainBus.getWritePointer(1);

    const float* scL = nullptr;
    const float* scR = nullptr;
    if (auto* sb = getBus(true, 1); sb != nullptr && sb->isEnabled()) {
        auto sc = getBusBuffer(buffer, true, 1);
        if (sc.getNumChannels() > 0) {
            scL = sc.getReadPointer(0);
            scR = sc.getNumChannels() > 1 ? sc.getReadPointer(1) : scL;
        }
    }

    psy::Transport tr;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto ppq = pos->getPpqPosition()) {
                tr.valid = true;
                tr.ppq = *ppq;
                tr.playing = pos->getIsPlaying();
                if (auto bpm = pos->getBpm()) tr.bpm = *bpm;
            }
        }
    }

    auto scrub = [n](float* x) { if (x != nullptr) for (int i = 0; i < n; ++i) if (!(std::fabs(x[i]) < 1.0e6f)) x[i] = 0.0f; };   // NaN / Inf guard
    scrub(L); scrub(R);
    engine.process(L, R, scL, scR, n, readParams(), tr);
}

//==============================================================================
// Factory presets: every preset starts from defaults, then applies these overrides.
namespace {
struct Preset { const char* name; std::vector<std::pair<const char*, float>> v; };

const std::vector<Preset>& presets() {
    static const std::vector<Preset> list = {
        { "Init", {} },
        // ---- Full-On / Hi-Tech ----
        { "Full-On 145", { { "subDepth", 95 }, { "topDepth", 40 }, { "attack", 0.4f }, { "hold", 35 },
                           { "release", 95 }, { "shape", 1.6f }, { "xover", 140 } } },
        { "Full-On Rolling 16th", { { "subDepth", 100 }, { "topDepth", 35 }, { "attack", 0.3f }, { "hold", 22 },
                                    { "release", 78 }, { "shape", 1.8f }, { "xover", 135 }, { "monoBelow", 110 } } },
        { "Hi-Tech Punch", { { "subDepth", 100 }, { "topDepth", 70 }, { "attack", 0.2f }, { "hold", 20 },
                             { "release", 60 }, { "shape", 2.0f }, { "xover", 160 }, { "thresh", -20 } } },
        { "Hi-Tech Hard Kick Priority", { { "subDepth", 100 }, { "topDepth", 85 }, { "attack", 0.15f }, { "hold", 28 },
                                          { "release", 70 }, { "shape", 2.2f }, { "xover", 170 } } },
        // ---- Goa / Dark ----
        { "Goa Rolling Classic", { { "subDepth", 90 }, { "topDepth", 30 }, { "attack", 0.8f }, { "hold", 28 },
                                   { "release", 105 }, { "shape", 1.3f }, { "xover", 130 }, { "monoBelow", 100 } } },
        { "Goa Deep Long Tail", { { "subDepth", 85 }, { "topDepth", 25 }, { "attack", 1.2f }, { "hold", 30 },
                                  { "release", 170 }, { "shape", 1.1f }, { "xover", 120 }, { "monoBelow", 90 } } },
        { "Dark Forest 148", { { "subDepth", 100 }, { "topDepth", 55 }, { "attack", 0.6f }, { "hold", 40 },
                               { "release", 85 }, { "shape", 1.3f }, { "xover", 120 }, { "monoBelow", 100 } } },
        { "Dark Forest Tight Sub", { { "subDepth", 100 }, { "topDepth", 10 }, { "attack", 0.5f }, { "hold", 32 },
                                     { "release", 70 }, { "shape", 1.5f }, { "xover", 100 }, { "monoBelow", 130 } } },
        // ---- Progressive / smoother ----
        { "Progressive Smooth", { { "subDepth", 80 }, { "topDepth", 25 }, { "attack", 1.5f }, { "hold", 25 },
                                  { "release", 180 }, { "shape", 1.2f }, { "xover", 130 } } },
        { "Progressive Pump", { { "subDepth", 90 }, { "topDepth", 45 }, { "attack", 1.0f }, { "hold", 20 },
                                { "release", 220 }, { "shape", 1.0f }, { "xover", 140 } } },
        // ---- BPM grid (no sidechain needed) ----
        { "Grid Lock 1/4", { { "mode", 2 }, { "gridDiv", 1 }, { "subDepth", 95 }, { "topDepth", 45 },
                             { "hold", 30 }, { "release", 100 }, { "shape", 1.5f } } },
        { "Grid Rolling 1/16", { { "mode", 2 }, { "gridDiv", 3 }, { "subDepth", 60 }, { "topDepth", 20 },
                                 { "hold", 8 }, { "release", 45 }, { "shape", 1.4f } } },
        { "Grid Offbeat 1/8", { { "mode", 2 }, { "gridDiv", 2 }, { "subDepth", 85 }, { "topDepth", 35 },
                                { "hold", 15 }, { "release", 80 }, { "shape", 1.5f } } },
        // ---- Utility ----
        { "Phase Only (no ducking)", { { "subDepth", 0 }, { "topDepth", 0 }, { "monoBelow", 120 } } },
        { "Club Safe Mono Sub", { { "subDepth", 90 }, { "topDepth", 40 }, { "monoBelow", 180 }, { "xover", 150 } } },
    };
    return list;
}
} // namespace

int PsyLockProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String PsyLockProcessor::getProgramName(int index) {
    if (index < 0 || index >= getNumPrograms()) return {};
    return presets()[(size_t) index].name;
}

void PsyLockProcessor::setCurrentProgram(int index) {
    if (index < 0 || index >= getNumPrograms()) return;
    if (index == currentPreset || juce::Time::getMillisecondCounter() - lastStateLoad < 4000u) return;   // the host re-sending the program must not reset the knobs
    applyProgram(index);
}
void PsyLockProcessor::applyProgram(int index) {
    if (index < 0 || index >= getNumPrograms()) return;
    currentPreset = index;
    for (auto* p : getParameters()) {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (r->paramID == "bypass") continue;
            r->setValueNotifyingHost(r->getDefaultValue());
        }
    }
    for (auto& kv : presets()[(size_t) index].v) {
        if (auto* r = apvts.getParameter(kv.first))
            r->setValueNotifyingHost(r->convertTo0to1(kv.second));
    }
}

//==============================================================================
namespace {
class AlignThread : public juce::Thread {
public:
    AlignThread(PsyLockProcessor& o, std::shared_ptr<std::atomic<bool>> a, bool fullSetup, int la, double sr,
                double f0, bool inv, double ph, double dl)
        : juce::Thread("PsyLock Auto"), owner(o), alive(std::move(a)), full(fullSetup), laSamp(la),
          sampleRate(sr), phaseHz(f0), curInv(inv), curPhase(ph), curDelay(dl) {}

    void run() override {
        std::vector<float> k, b, g;
        owner.engine.snapshotCapture(k, b, g);
        psy::SetupResult su;
        double f0 = phaseHz;
        if (full) {
            su = psy::autoSetup(k, b, sampleRate);
            if (su.status == psy::SetupStatus::Ok) f0 = su.phaseHz;
        }
        psy::AlignResult res;
        if (!full || su.status == psy::SetupStatus::Ok)
            res = psy::alignAnalyze(k, b, g, laSamp, sampleRate, f0, curInv, curPhase, curDelay);
        if (threadShouldExit()) return;
        auto aliveCopy = alive;
        auto* o = &owner;
        const bool fl = full;
        juce::MessageManager::callAsync([aliveCopy, o, res, su, fl]() {
            if (aliveCopy->load()) o->applyJob(fl, su, res);
        });
    }

private:
    PsyLockProcessor& owner;
    std::shared_ptr<std::atomic<bool>> alive;
    bool full;
    int laSamp; double sampleRate, phaseHz; bool curInv; double curPhase, curDelay;
};
} // namespace

void PsyLockProcessor::startAutoAlign() {
    if (aligning.exchange(true)) return;
    alignStatus = "Analysing the last few seconds...";
    if (alignThread) alignThread->stopThread(2000);
    alignThread.reset(new AlignThread(*this, alive, false, engine.lookaheadSamples(pLook->load()), lastSampleRate,
                                      pPhaseHz->load(), pPolarity->load() > 0.5f, pPhase->load(),
                                      pSubDelay->load()));
    alignThread->startThread();
}

void PsyLockProcessor::startAutoSetup() {
    if (aligning.exchange(true)) return;
    alignStatus = "Listening to kick + bass...";
    if (alignThread) alignThread->stopThread(2000);
    alignThread.reset(new AlignThread(*this, alive, true, engine.lookaheadSamples(pLook->load()), lastSampleRate,
                                      pPhaseHz->load(), pPolarity->load() > 0.5f, pPhase->load(),
                                      pSubDelay->load()));
    alignThread->startThread();
}

void PsyLockProcessor::applyJob(bool full, const psy::SetupResult& s, const psy::AlignResult& r) {
    if (!full) { applyAlignResult(r); return; }
    using SS = psy::SetupStatus;
    if (s.status == SS::NoKick) {
        alignStatus = "AUTO SETUP: I can't hear a kick. Route the kick track into this plugin's sidechain "
                      "(Sidechain dropdown in Ableton), press play for 4+ seconds, then try again.";
        aligning.store(false); return;
    }
    if (s.status == SS::NoBass) {
        alignStatus = "AUTO SETUP: I hear the kick but no bass. Play the bass together with the kick for a few seconds, then try again.";
        aligning.store(false); return;
    }
    auto setP = [this](const char* id, float plain) {
        if (auto* p = apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(plain));
            p->endChangeGesture();
        }
    };
    setP("mode", 0.0f);                       // Auto: sidechain when present, else BPM grid
    setP("thresh", s.threshDb); setP("hold", s.holdMs); setP("release", s.releaseMs);
    setP("attack", s.attackMs); setP("subDepth", s.subDepth); setP("topDepth", s.topDepth);
    setP("phaseHz", s.phaseHz);
    juce::String msg = "AUTO SETUP done: kick ~" + juce::String(s.bpm, 0) + " BPM, kick fundamental ~"
                     + juce::String((int) std::round(s.phaseHz)) + " Hz. Threshold " + juce::String(s.threshDb, 0)
                     + " dB, release " + juce::String((int) std::round(s.releaseMs)) + " ms. ";
    if (r.status == psy::AlignStatus::Ok && r.sumGainDb != 0.0) {
        setP("polarity", r.invert ? 1.0f : 0.0f); setP("phase", r.phaseDeg); setP("subDelay", r.delayMs);
        msg += "Phase aligned: " + juce::String(r.sumGainDb, 1) + " dB more sub where kick and bass overlap.";
    } else if (r.status == psy::AlignStatus::NoOverlap) {
        msg += "Kick and bass don't overlap yet with the new ducking, so phase was left alone. Play a few more seconds and press AUTO ALIGN.";
    } else {
        msg += "Phase already good.";
    }
    alignStatus = msg;
    aligning.store(false);
}

void PsyLockProcessor::applyAlignResult(const psy::AlignResult& r) {
    using S = psy::AlignStatus;
    if (r.status == S::NoSignal) {
        alignStatus = "Not enough signal. Route the kick into this plugin's sidechain and play kick + bass together for a few seconds.";
    } else if (r.status == S::NoOverlap) {
        alignStatus = "Kick and bass never sound together (ducking is too deep/short), so phase doesn't matter yet. Lower Sub Depth or lengthen Release a little, play, and try again.";
    } else {
        auto setP = [this](const char* id, float plain) {
            if (auto* p = apvts.getParameter(id)) {
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->convertTo0to1(plain));
                p->endChangeGesture();
            }
        };
        const bool changed = r.sumGainDb != 0.0;
        if (changed) {
            setP("polarity", r.invert ? 1.0f : 0.0f);
            setP("phase", r.phaseDeg);
            setP("subDelay", r.delayMs);
            alignStatus = juce::String("ALIGNED  ") + (r.invert ? "Polarity INV | " : "")
                        + "Phase " + juce::String((int) r.phaseDeg) + " deg | Delay "
                        + juce::String(r.delayMs, 2) + " ms  =>  " + juce::String(r.sumGainDb, 1)
                        + " dB more sub energy where kick and bass overlap";
        } else {
            alignStatus = "Already aligned. Nothing to improve.";
        }
    }
    aligning.store(false);
}

//==============================================================================
void PsyLockProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentPreset, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml) copyXmlToBinary(*xml, destData);
}

void PsyLockProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    lastStateLoad = juce::Time::getMillisecondCounter();
    if (xml && xml->hasTagName(apvts.state.getType())) {
        auto st = juce::ValueTree::fromXml(*xml);
        if (st.hasProperty("program")) { currentPreset = juce::jlimit(0, getNumPrograms() - 1, (int) st.getProperty("program")); st.removeProperty("program", nullptr); }
        apvts.replaceState(st);
    }
}

juce::AudioProcessorEditor* PsyLockProcessor::createEditor() { return new PsyLockEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyLockProcessor(); }
