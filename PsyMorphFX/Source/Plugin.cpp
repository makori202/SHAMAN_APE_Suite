#include <deque>
#include "SaEditor.h"
#include "MorphCore.h"

namespace {
const double kBars[6] = { 8, 4, 2, 1, 0.5, 0.25 };

std::vector<std::string> flavorNames() { std::vector<std::string> n; for (auto& f : morph::flavors()) n.push_back(f.name); return n; }

std::vector<pt::Def> makeDefs() {
    return {
        pt::fl("x", "X", 0.0f, 1.0f, 0.0f, pt::Pct),
        pt::fl("y", "Y", 0.0f, 1.0f, 0.0f, pt::Pct),
        pt::ch("cBL", "Bottom-left", flavorNames(), 0),
        pt::ch("cBR", "Bottom-right", flavorNames(), 1),
        pt::ch("cTL", "Top-left", flavorNames(), 2),
        pt::ch("cTR", "Top-right", flavorNames(), 3),
        pt::ch("motion", "Auto Motion", { "Off", "Circle", "Figure 8", "Wander", "Left-Right", "Up-Down", "Diagonal" }, 0),
        pt::ch("rate", "Motion Speed", { "8 bars", "4 bars", "2 bars", "1 bar", "1/2 bar", "1/4 bar" }, 2),
        pt::fl("depth", "Motion Depth", 0.0f, 1.0f, 0.5f, pt::Pct),
        pt::fl("glide", "Glide", 1.0f, 500.0f, 90.0f, pt::Ms, 60.0f),
        pt::ch("delay", "Delay Time", { "1/4", "1/8", "1/8 dotted", "1/16", "1/4 dotted", "1/2" }, 1),
        pt::fl("intensity", "Intensity", 0.0f, 1.0f, 0.7f, pt::Pct),
        pt::ch("bassSafe", "Bass Safe", { "Off", "60 Hz", "100 Hz", "150 Hz", "250 Hz" }, 2),
        pt::fl("mix", "Mix", 0.0f, 1.0f, 0.7f, pt::Pct),
        pt::fl("out", "Output", -12.0f, 6.0f, 0.0f, pt::Db),
    };
}
int idx(const char* name) { int i = 0; for (auto& f : morph::flavors()) { if (std::string(f.name) == name) return i; ++i; } return 0; }
std::vector<pt::Preset> makePresets() {
    using P = std::vector<std::pair<const char*, float>>;
    auto corners = [](const char* a, const char* b, const char* c, const char* d) { return P { { "cBL", (float) idx(a) }, { "cBR", (float) idx(b) }, { "cTL", (float) idx(c) }, { "cTR", (float) idx(d) } }; };
    auto with = [](P base, P extra) { base.insert(base.end(), extra.begin(), extra.end()); return base; };
    return {
        { "Init", {} },
        { "Goa Space Journey", corners("Clean", "Cosmic Echo", "Deep Space", "Frozen Verb") },
        { "Acid Live Jam", corners("Clean", "Acid Sweep", "Radio Zap", "Bit Storm") },
        { "Dub Trip", corners("Clean", "Dub Muffle", "Cosmic Echo", "Phase Tunnel") },
        { "Riser Filter Pad", corners("Clean", "Sweep Up", "Deep Space", "Frozen Verb") },
        { "Glitch Machine", corners("Clean", "Bit Storm", "Radio Zap", "Ring Madness") },
        { "Psychedelic Auto Circle", with(corners("Clean", "Phase Tunnel", "Ring Madness", "Frozen Verb"), { { "x", 0.5f }, { "y", 0.5f }, { "motion", 1 }, { "rate", 2 }, { "depth", 0.8f } }) },
        { "Slow Wander (hands free)", with(corners("Cosmic Echo", "Phase Tunnel", "Deep Space", "Dub Muffle"), { { "x", 0.5f }, { "y", 0.5f }, { "motion", 3 }, { "rate", 0 }, { "depth", 0.9f } }) },
        { "Filter Sweep Up-Down", with(corners("Clean", "Clean", "Sweep Up", "Sweep Up"), { { "x", 0.5f }, { "y", 0.5f }, { "motion", 5 }, { "rate", 1 }, { "depth", 1.0f } }) },
        { "Radio Phone Break", corners("Clean", "Telephone", "Radio Zap", "Bit Storm") },
        { "Build-Up Sweep (hands free)", with(corners("Clean", "Sweep Up", "Radio Zap", "Bit Storm"), { { "x", 0.5f }, { "y", 0.2f }, { "motion", 4 }, { "rate", 0 }, { "depth", 1.0f } }) },
        { "Dark Dub Wander", with(corners("Dub Muffle", "Deep Space", "Cosmic Echo", "Frozen Verb"), { { "x", 0.5f }, { "y", 0.5f }, { "motion", 3 }, { "rate", 1 }, { "depth", 0.8f } }) },
        { "Acid Dub Chase (figure 8)", with(corners("Acid Sweep", "Dub Muffle", "Phase Tunnel", "Cosmic Echo"), { { "x", 0.5f }, { "y", 0.5f }, { "motion", 2 }, { "rate", 2 }, { "depth", 0.7f } }) },
    };
}
}

class PsyMorphProcessor : public SaProcessor {
public:
    PsyMorphProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                      { "PsyMorphFX" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override { engine.prepare(sr); freePpq = 0.0; lastBassHz = -1.0f; for (auto& s : split) s.reset(); dryCopy[0].reserve(8192); dryCopy[1].reserve(8192); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        const auto h = readHost();
        double ppq;
        if (h.valid && h.playing) { ppq = h.ppq; freePpq = h.ppq; } else ppq = freePpq;
        freePpq = ppq + (double) n / (getSampleRate() * 60.0 / h.bpm);
        const double bars = kBars[juce::jlimit(0, 5, geti("rate"))];
        const float phase = (float) std::fmod(ppq / (bars * 4.0), 1.0);
        float x = get("x"), y = get("y");
        morph::motion(geti("motion"), phase, get("depth"), x, y, x, y);
        shownX.store(x); shownY.store(y);
        const auto& F = morph::flavors();
        auto V = [&](const char* id) -> const morph::Vec& { return F[(size_t) juce::jlimit(0, (int) F.size() - 1, geti(id))].v; };
        morph::Params p;
        p.v = morph::blend(V("cBL"), V("cBR"), V("cTL"), V("cTR"), x, y);
        p.intensity = get("intensity");
        { const auto& cl = morph::flavors()[0].v; for (size_t i = 0; i < p.v.size(); ++i) p.v[i] = cl[i] + (p.v[i] - cl[i]) * p.intensity; }
        p.bpm = h.bpm; p.delayDiv = geti("delay"); p.mix = get("mix"); p.outDb = get("out"); p.glideMs = get("glide");
        const int bs = juce::jlimit(0, 4, geti("bassSafe"));
        float* wl = b.getWritePointer(0); float* wr = b.getWritePointer(1);
        if (bs > 0) {                                                       // keep the low end untouched: low part of the DRY signal + high part of the effect
            static const float hz[5] = { 0.0f, 60.0f, 100.0f, 150.0f, 250.0f };
            if (hz[bs] != lastBassHz) { for (auto& s : split) s.set(getSampleRate(), hz[bs]); lastBassHz = hz[bs]; }
            dryCopy[0].assign(wl, wl + n); dryCopy[1].assign(wr, wr + n);
            engine.process(wl, wr, n, p);
            const float og = juce::Decibels::decibelsToGain(p.outDb);
            for (int i = 0; i < n; ++i) {
                float lo, hi, a, bb;
                split[0].split(dryCopy[0][(size_t) i], lo, a); split[2].split(wl[i], a, hi); wl[i] = lo * og + hi;
                split[1].split(dryCopy[1][(size_t) i], lo, a); split[3].split(wr[i], a, bb); wr[i] = lo * og + bb;
            }
        } else engine.process(wl, wr, n, p);
    }
    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<float> shownX { 0.0f }, shownY { 0.0f };
private:
    morph::Engine engine; double freePpq = 0.0; sa::LR4 split[4]; float lastBassHz = -1.0f; std::vector<float> dryCopy[2];
};

//==============================================================================
class PadView : public juce::Component, private juce::Timer {
public:
    explicit PadView(PsyMorphProcessor& p) : proc(p) {
        ax = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("x"), [this](float v) { px = v; });
        ay = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("y"), [this](float v) { py = v; });
        ax->sendInitialUpdate(); ay->sendInitialUpdate();
        startTimerHz(30);
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        auto pad = padRect();
        // four corner glows
        const juce::Colour cols[4] = { ui::violet(), ui::gold(), ui::violetBright(), ui::goldLight() };
        const juce::Point<float> pts[4] = { { pad.getX(), pad.getBottom() }, { pad.getRight(), pad.getBottom() }, { pad.getX(), pad.getY() }, { pad.getRight(), pad.getY() } };
        g.saveState(); g.reduceClipRegion(pad.toNearestInt());
        g.setColour(ui::panel()); g.fillRect(pad);
        for (int i = 0; i < 4; ++i) { g.setGradientFill(juce::ColourGradient(cols[i].withAlpha(0.42f), pts[i].x, pts[i].y, juce::Colours::transparentBlack, pts[i].x + (i % 2 ? -1 : 1) * pad.getWidth() * 0.75f, pts[i].y + (i < 2 ? -1 : 1) * pad.getHeight() * 0.75f, true)); g.fillRect(pad); }
        g.setColour(ui::line().withAlpha(0.7f));
        for (int i = 1; i < 4; ++i) { g.drawVerticalLine((int) (pad.getX() + pad.getWidth() * (float) i / 4.0f), pad.getY(), pad.getBottom()); g.drawHorizontalLine((int) (pad.getY() + pad.getHeight() * (float) i / 4.0f), pad.getX(), pad.getRight()); }
        g.restoreState();
        g.setColour(ui::line()); g.drawRoundedRectangle(pad.reduced(0.5f), 8.0f, 1.5f);
        // corner names
        const auto& F = morph::flavors();
        const char* ids[4] = { "cBL", "cBR", "cTL", "cTR" };
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold)); g.setColour(ui::textHi());
        for (int i = 0; i < 4; ++i) {
            const auto name = juce::String(F[(size_t) juce::jlimit(0, (int) F.size() - 1, proc.geti(ids[i]))].name).toUpperCase();
            const int w = 150, h = 18; const int x = (i % 2 == 0) ? (int) pad.getX() + 10 : (int) pad.getRight() - 10 - w; const int y = (i < 2) ? (int) pad.getBottom() - 10 - h : (int) pad.getY() + 8;
            g.drawText(name, x, y, w, h, i % 2 == 0 ? juce::Justification::left : juce::Justification::right);
        }
        // trail + puck
        for (size_t i = 0; i < trail.size(); ++i) { const auto p = toPad(trail[i].first, trail[i].second); g.setColour(ui::gold().withAlpha(0.05f + 0.25f * (float) i / (float) trail.size())); g.fillEllipse(p.x - 3, p.y - 3, 6, 6); }
        const auto sp = toPad(proc.shownX.load(), proc.shownY.load()), up = toPad(px, py);
        if (proc.geti("motion") != 0) { g.setColour(ui::lavender().withAlpha(0.6f)); g.drawEllipse(up.x - 7, up.y - 7, 14, 14, 1.5f); g.drawLine(up.x, up.y, sp.x, sp.y, 1.0f); }
        g.setColour(ui::gold().withAlpha(0.3f)); g.fillEllipse(sp.x - 20, sp.y - 20, 40, 40);
        g.setGradientFill(ui::goldGradient(juce::Rectangle<float>(sp.x - 11, sp.y - 11, 22, 22))); g.fillEllipse(sp.x - 11, sp.y - 11, 22, 22);
        g.setColour(ui::bg()); g.drawEllipse(sp.x - 11, sp.y - 11, 22, 22, 1.5f);
        // right text
        auto tx = r.reduced(14.0f).withTrimmedLeft(pad.getRight() - r.getX() + 6.0f);
        g.setColour(ui::gold()); g.setFont(juce::FontOptions(11.5f, juce::Font::bold)); g.drawText("MORPH PAD", tx.toNearestInt().removeFromTop(16), juce::Justification::left);
        g.setColour(ui::lavender()); g.setFont(12.5f);
        g.drawFittedText("Drag the gold puck. The sound morphs smoothly between the four corner flavors. In Ableton press Automation Arm (A) and play, then move the puck: "
                         "your movement is recorded as automation of X and Y. Use Auto Motion for hands-free movement (the ring shows where your puck is, the gold puck is where the sound is).",
                         tx.toNearestInt().withTrimmedTop(24).withHeight(150), juce::Justification::topLeft, 9);
        const int bl = proc.geti("cBL");
        (void) bl;
        g.setColour(ui::textDim()); g.setFont(11.5f);
        g.drawFittedText(juce::String("Tip: ") + F[(size_t) juce::jlimit(0, (int) F.size() - 1, nearestCorner())].tip, tx.toNearestInt().withTrimmedTop(190), juce::Justification::topLeft, 4);
    }
    void mouseDown(const juce::MouseEvent& e) override { ax->beginGesture(); ay->beginGesture(); setFromMouse(e); }
    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e); }
    void mouseUp(const juce::MouseEvent&) override { ax->endGesture(); ay->endGesture(); }
    void mouseDoubleClick(const juce::MouseEvent&) override { ax->setValueAsCompleteGesture(0.0f); ay->setValueAsCompleteGesture(0.0f); }
private:
    juce::Rectangle<float> padRect() const { auto r = getLocalBounds().toFloat().reduced(14.0f); return r.removeFromLeft(std::min(r.getWidth() * 0.6f, r.getHeight() * 1.9f)); }
    juce::Point<float> toPad(float x, float y) const { auto p = padRect(); return { p.getX() + p.getWidth() * x, p.getBottom() - p.getHeight() * y }; }
    void setFromMouse(const juce::MouseEvent& e) {
        auto p = padRect();
        ax->setValueAsPartOfGesture(juce::jlimit(0.0f, 1.0f, (e.position.x - p.getX()) / p.getWidth()));
        ay->setValueAsPartOfGesture(juce::jlimit(0.0f, 1.0f, (p.getBottom() - e.position.y) / p.getHeight()));
    }
    int nearestCorner() const {
        const char* ids[4] = { "cBL", "cBR", "cTL", "cTR" };
        const float x = proc.shownX.load(), y = proc.shownY.load();
        const float w[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
        int best = 0; for (int i = 1; i < 4; ++i) if (w[i] > w[best]) best = i;
        return proc.geti(ids[best]);
    }
    void timerCallback() override {
        trail.push_back({ proc.shownX.load(), proc.shownY.load() }); if (trail.size() > 40) trail.pop_front(); repaint();
    }
    PsyMorphProcessor& proc;
    std::unique_ptr<juce::ParameterAttachment> ax, ay;
    float px = 0.0f, py = 0.0f; std::deque<std::pair<float, float>> trail;
};

juce::AudioProcessorEditor* PsyMorphProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyMorphFX"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 320;
    s.defaultHint = "PsyMorphFX: one XY pad that morphs 4 effects at once. Play with it live or record the movement as automation.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new PadView(static_cast<PsyMorphProcessor&>(pr)); };
    s.panels = {
        { "1  CORNERS", "pick the effect in each corner", 0, {
            { "cTL", "Top-left", "TOP-LEFT corner flavor. Each flavor is a full effect setting (filter, drive, crush, ring, phaser, delay, reverb, width)." },
            { "cTR", "Top-right", "TOP-RIGHT corner flavor." },
            { "cBL", "Bottom-left", "BOTTOM-LEFT corner flavor. Keep 'Clean' here so the bottom-left of the pad is your untouched sound." },
            { "cBR", "Bottom-right", "BOTTOM-RIGHT corner flavor." } } },
        { "2  MOTION", "let it move by itself", 0, {
            { "motion", "Auto Motion", "AUTO MOTION: moves the puck around your position in a shape. Circle and Figure 8 are great for slow psychedelic movement." },
            { "rate", "Motion Speed", "MOTION SPEED: how long one full movement takes, in bars of the song (synced to Ableton)." },
            { "depth", "Motion Depth", "MOTION DEPTH: how far the puck travels from your position." } } },
        { "3  SPACE + OUT", "time and level", 0, {
            { "delay", "Delay Time", "DELAY TIME: the echo length, locked to the tempo." },
            { "glide", "Glide", "GLIDE: how smoothly the effects follow the puck. Short = snappy, long = floaty." },
            { "intensity", "Intensity", "INTENSITY: how strongly the corner flavors show. 70% is musical. 100% = full flavor, 0% = everything sounds Clean." },
            { "bassSafe", "Bass Safe", "BASS SAFE: the low end below this frequency stays completely clean (no echo, no reverb, no crush). Kick and bass keep their punch while everything above morphs. 100 Hz is a good start." },
            { "mix", "Mix", "MIX: wet / dry for the whole chain." },
            { "out", "Output", "OUTPUT: final level." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyMorphProcessor(); }
