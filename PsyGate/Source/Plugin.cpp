#include <random>
#include "SaEditor.h"
#include "GateCore.h"

namespace {
const char* kStep[16] = { "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "s12", "s13", "s14", "s15", "s16" };
const double kRate[6] = { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };   // steps per quarter note

std::vector<pt::Def> makeDefs() {
    std::vector<pt::Def> d;
    for (int i = 0; i < 16; ++i) d.push_back(pt::fl(kStep[i], "Step " + std::to_string(i + 1), 0.0f, 1.0f, 1.0f, pt::Pct));
    d.push_back(pt::ch("rate", "Rate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3));
    d.push_back(pt::it("len", "Length", 1, 16, 16));
    d.push_back(pt::it("offset", "Offset", 0, 15, 0));
    d.push_back(pt::fl("swing", "Swing", 0.0f, 1.0f, 0.0f, pt::Pct));
    d.push_back(pt::fl("attack", "Attack", 0.0f, 50.0f, 2.0f, pt::Ms, 6.0f));
    d.push_back(pt::fl("release", "Release", 0.0f, 500.0f, 25.0f, pt::Ms, 60.0f));
    d.push_back(pt::fl("gateLen", "Gate Length", 0.1f, 1.0f, 1.0f, pt::Pct));
    d.push_back(pt::fl("shape", "Step Shape", -1.0f, 1.0f, 0.0f, pt::Pct));
    d.push_back(pt::fl("depth", "Depth", 0.0f, 1.0f, 1.0f, pt::Pct));
    d.push_back(pt::fl("mix", "Mix", 0.0f, 1.0f, 1.0f, pt::Pct));
    d.push_back(pt::fl("out", "Output", -12.0f, 12.0f, 0.0f, pt::Db));
    return d;
}

static std::vector<std::pair<const char*, float>> pat(const char* s, int rate, float att, float rel, float gl, float depth = 1.0f, float swing = 0.0f) {
    float l[16]; gate::fromString(s, l);
    std::vector<std::pair<const char*, float>> v;
    for (int i = 0; i < 16; ++i) v.push_back({ kStep[i], l[i] });
    v.push_back({ "rate", (float) rate }); v.push_back({ "attack", att }); v.push_back({ "release", rel });
    v.push_back({ "gateLen", gl }); v.push_back({ "depth", depth }); v.push_back({ "swing", swing });
    return v;
}

std::vector<pt::Preset> makePresets() {
    return {
        { "Init", {} },
        { "Classic Trance Gate", pat("X.XXX.XXX.XXX.XX", 3, 1.0f, 18.0f, 0.85f) },
        { "Off-Beat Pump (8th)", pat("..X...X...X...X.", 3, 1.5f, 45.0f, 0.9f) },
        { "Rolling 16th Chop", pat("XxXxXxXxXxXxXxXx", 3, 0.5f, 12.0f, 0.55f) },
        { "Goa Stutter", pat("X.xX.xX.X.xX.xXx", 3, 1.0f, 20.0f, 0.8f, 1.0f, 0.15f) },
        { "Hi-Tech Glitch 1/32", pat("XX.xX..xXx.XX.x.", 5, 0.2f, 8.0f, 0.7f) },
        { "Triplet Roll", pat("XxXXxXXxXXxXXxXX", 4, 0.8f, 16.0f, 0.75f) },
        { "Half-Time Chop (8th)", pat("X.XX.X.XX.XX.X.X", 1, 1.5f, 40.0f, 0.8f) },
        { "Fake Sidechain (duck each beat)", pat(".xXX.xXX.xXX.xXX", 3, 3.0f, 60.0f, 1.0f, 0.85f) },
        { "Dark Sparse", pat("X...X..XX...X...", 3, 1.0f, 30.0f, 0.7f) },
        { "Long Gate (quarter)", pat("X.X.X.X.", 2, 2.0f, 80.0f, 0.8f) },
        { "Fast Machine 1/32", pat("XxXxXxXxXxXxXxXx", 5, 0.2f, 6.0f, 0.5f) },
        { "Pluck Gate (decaying steps)", [] { auto v = pat("X.XXX.XXX.XXX.XX", 3, 1.0f, 15.0f, 0.9f); v.push_back({ "shape", -0.8f }); return v; }() },
        { "Swell Gate (reverse steps)", [] { auto v = pat("XxXxXxXxXxXxXxXx", 3, 1.0f, 20.0f, 1.0f); v.push_back({ "shape", 0.8f }); return v; }() },
        { "Soft Tremolo (depth 50%)", pat("XxXxXxXxXxXxXxXx", 3, 3.0f, 30.0f, 1.0f, 0.5f) },
        { "Four-on-Floor Chop", pat("X...X...X...X...", 3, 0.8f, 30.0f, 0.5f) },
        { "Psy Gallop (3-3-3-3)", pat("X.xX.xX.xX.xX.xX", 3, 0.6f, 16.0f, 0.65f) },
        { "Acid Bounce (swing)", pat("XxX.xXx.XxX.xXx.", 3, 0.3f, 14.0f, 0.6f, 0.9f, 0.2f) },
        { "Tension Build (more hits)", pat("x.x.x.x.XxXxXXXX", 3, 0.5f, 14.0f, 0.7f) },
        { "Pad Pulse (1/8 slow)", pat("X.X.X.X.X.X.X.X.", 1, 8.0f, 120.0f, 0.9f, 0.8f) },
        { "Soft Pulse Texture (60%)", pat("XXXXXXXXXXXXXXXX", 3, 2.0f, 20.0f, 0.5f, 0.6f) },
    };
}
}

class PsyGateProcessor : public SaProcessor {
public:
    PsyGateProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                     { "PsyGate" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override { gate.prepare(sr); freePpq = 0.0; prevOg = -1.0f; }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        gate::Params p;
        for (int i = 0; i < 16; ++i) p.lvl[i] = get(kStep[i]);
        p.len = geti("len"); p.stepsPerBeat = kRate[juce::jlimit(0, 5, geti("rate"))];
        p.attackMs = get("attack"); p.releaseMs = get("release"); p.depth = get("depth"); p.gateLen = get("gateLen");
        p.shape = get("shape"); p.swing = get("swing"); p.offset = geti("offset"); p.mix = get("mix");
        const auto h = readHost();
        double ppq;
        if (h.valid && h.playing) { ppq = h.ppq; freePpq = h.ppq; }
        else { ppq = freePpq; }                                   // host stopped: keep gating at the host tempo so you can hear it
        gate.process(b.getWritePointer(0), b.getWritePointer(1), n, p, ppq, h.bpm);
        freePpq = ppq + (double) n / (getSampleRate() * 60.0 / h.bpm);
        const float og = juce::Decibels::decibelsToGain(get("out"));
        if (prevOg < 0.0f) prevOg = og;
        if (og != 1.0f || prevOg != 1.0f) b.applyGainRamp(0, n, prevOg, og);
        prevOg = og;
        uiStep.store(gate.currentStep());
    }
    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<int> uiStep { 0 };
private:
    gate::Gate gate; double freePpq = 0.0; float prevOg = -1.0f;
};

//==============================================================================
class StepView : public juce::Component, private juce::Timer {
public:
    explicit StepView(PsyGateProcessor& p) : proc(p) {
        for (int i = 0; i < 16; ++i) {
            auto* prm = proc.apvts.getParameter(kStep[i]);
            att[(size_t) i] = std::make_unique<juce::ParameterAttachment>(*prm, [this, i](float v) { level[(size_t) i] = v; repaint(); });
            att[(size_t) i]->sendInitialUpdate();
        }
        startTimerHz(30);
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        const int len = proc.geti("len");
        const float w = (r.getWidth() - 24.0f) / 16.0f, top = 26.0f, bot = r.getBottom() - 26.0f;
        g.setColour(ui::textDim()); g.setFont(11.5f);
        g.drawText("PATTERN  -  drag the bars (top = full, bottom = closed).  Double-click = on / off.", 14, 6, getWidth() - 28, 16, juce::Justification::left);
        for (int i = 0; i < 16; ++i) {
            auto col = juce::Rectangle<float>(12.0f + w * (float) i + 3.0f, top, w - 6.0f, bot - top);
            const bool used = i < len, cur = used && i == step;
            g.setColour(used ? ui::panelHi() : ui::panel().withAlpha(0.6f)); g.fillRoundedRectangle(col, 6.0f);
            const float h = (col.getHeight()) * level[(size_t) i];
            auto bar = juce::Rectangle<float>(col.getX(), col.getBottom() - h, col.getWidth(), h);
            if (h > 1.0f) {
                if (used) g.setGradientFill(ui::goldGradient(bar)); else g.setColour(ui::textDim().withAlpha(0.4f));
                g.fillRoundedRectangle(bar, 6.0f);
            }
            if (cur) { g.setColour(ui::violetBright()); g.drawRoundedRectangle(col.expanded(1.0f), 6.0f, 2.0f); }
            g.setColour((i % 4 == 0) ? ui::lavender() : ui::textDim()); g.setFont(10.5f);
            g.drawText(juce::String(i + 1), (int) col.getX(), (int) bot + 4, (int) col.getWidth(), 14, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { setFromMouse(e, true); }
    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e, false); }
    void mouseUp(const juce::MouseEvent&) override { if (dragging >= 0) att[(size_t) dragging]->endGesture(); dragging = -1; }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const int i = indexAt(e.x); if (i < 0) return;
        att[(size_t) i]->setValueAsCompleteGesture(level[(size_t) i] > 0.5f ? 0.0f : 1.0f);
    }
private:
    int indexAt(int x) const { const float w = (getWidth() - 24.0f) / 16.0f; const int i = (int) std::floor((x - 12.0f) / w); return (i >= 0 && i < 16) ? i : -1; }
    void setFromMouse(const juce::MouseEvent& e, bool down) {
        const int i = indexAt(e.x); if (i < 0) return;
        const float top = 26.0f, bot = (float) getHeight() - 26.0f;
        float v = juce::jlimit(0.0f, 1.0f, (bot - (float) e.y) / (bot - top));
        if (v < 0.06f) v = 0.0f; else if (v > 0.94f) v = 1.0f;
        if (dragging != i) { if (dragging >= 0) att[(size_t) dragging]->endGesture(); att[(size_t) i]->beginGesture(); dragging = i; }
        (void) down; att[(size_t) i]->setValueAsPartOfGesture(v);
    }
    void timerCallback() override { const int s = proc.uiStep.load(); if (s != step) { step = s; repaint(); } }
    PsyGateProcessor& proc;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 16> att;
    std::array<float, 16> level {};
    int step = 0, dragging = -1;
};

class PsyGateEditor : public SaEditor {
public:
    PsyGateEditor(PsyGateProcessor& p, EditorSpec s) : SaEditor(p, std::move(s)), proc(p) {
        rnd.setButtonText("RANDOM"); shl.setButtonText("<"); shr.setButtonText(">");
        rnd.onClick = [this] { randomise(); };
        shl.onClick = [this] { rotate(-1); }; shr.onClick = [this] { rotate(1); };
        addHeaderItem(shr, 36, "ROTATE >: move the whole pattern one step to the right. Great for finding the groove against your kick.");
        addHeaderItem(shl, 36, "ROTATE <: move the whole pattern one step to the left.");
        addHeaderItem(rnd, 92, "RANDOM: a new pattern with trance-friendly odds (more hits on the beat). Press until you like it, then fine tune the bars.");
    }
private:
    void randomise() {
        std::random_device rd; std::mt19937 g(rd()); std::uniform_real_distribution<float> u(0.0f, 1.0f);
        bool any = false;
        for (int i = 0; i < 16; ++i) {
            const float odds = (i % 4 == 0) ? 0.9f : ((i % 2 == 0) ? 0.7f : 0.5f);
            float v = u(g) < odds ? (u(g) < 0.75f ? 1.0f : 0.7f) : 0.0f;
            if (v > 0.0f) any = true;
            proc.setParam(kStep[i], v);
        }
        if (!any) proc.setParam(kStep[0], 1.0f);
    }
    void rotate(int dir) {
        float v[16]; for (int i = 0; i < 16; ++i) v[i] = proc.get(kStep[i]);
        for (int i = 0; i < 16; ++i) proc.setParam(kStep[(i + dir + 16) % 16], v[i]);
    }
    PsyGateProcessor& proc;
    juce::TextButton rnd, shl, shr;
};

juce::AudioProcessorEditor* PsyGateProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyGate"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 230;
    s.defaultHint = "PsyGate chops your sound in time with the song. Draw a pattern, press play. It follows Ableton's tempo and position.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new StepView(static_cast<PsyGateProcessor&>(pr)); };
    s.panels = {
        { "1  RATE", "how fast and how long", 0, {
            { "rate", "Rate", "RATE: how long one step is. 1/16 is the normal trance gate. 1/32 is fast and glitchy, triplets (T) roll." },
            { "len", "Length", "LENGTH: how many steps the pattern uses before it repeats (1-16). 12 or 14 makes odd, hypnotic loops." },
            { "offset", "Offset", "OFFSET: slides the pattern in time without redrawing it." },
            { "swing", "Swing", "SWING: delays every 2nd step. Small values feel rolling and human." } } },
        { "2  SHAPE", "how each step opens and closes", 0, {
            { "attack", "Attack", "ATTACK: how fast a step opens. 0-2 ms = hard clicks, 5-15 ms = soft." },
            { "release", "Release", "RELEASE: how fast a step closes. Short = tight, long = pumping." },
            { "gateLen", "Gate Length", "GATE LENGTH: how much of each step stays open. 50% = staccato chops." },
            { "depth", "Depth", "DEPTH: 100% = closed steps are silent. Lower = the sound only ducks." } } },
        { "3  OUTPUT", "blend and level", 0, {
            { "mix", "Mix", "MIX: wet / dry. Below 100% keeps some of the untouched sound." },
            { "out", "Output", "OUTPUT: final level." } } },
    };
    return new PsyGateEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyGateProcessor(); }
