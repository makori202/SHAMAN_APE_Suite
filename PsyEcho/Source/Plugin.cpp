#include "SaEditor.h"
#include "EchoCore.h"

namespace {
std::vector<pt::Def> makeDefs() {
    return {
        pt::ch("time", "Time", { "1/16", "1/8T", "1/8", "3/16 (dotted 1/8)", "1/4T", "1/4", "3/8 (dotted 1/4)", "1/2" }, 3),
        pt::fl("fb", "Feedback", 0.0f, 0.95f, 0.45f, pt::Pct),
        pt::bo("ping", "Ping-Pong", true),
        pt::fl("lowCut", "Low Cut", 20.0f, 1000.0f, 250.0f, pt::Hz, 200.0f),
        pt::fl("highCut", "High Cut", 1000.0f, 20000.0f, 6000.0f, pt::Hz, 5000.0f),
        pt::fl("duck", "Duck", 0.0f, 1.0f, 0.6f, pt::Pct),
        pt::fl("release", "Duck Release", 50.0f, 1000.0f, 250.0f, pt::Ms, 250.0f),
        pt::fl("wobble", "Wobble", 0.0f, 1.0f, 0.0f, pt::Pct),
        pt::fl("mix", "Mix", 0.0f, 1.0f, 0.35f, pt::Pct),
        pt::fl("out", "Output", -12.0f, 6.0f, 0.0f, pt::Db),
    };
}
std::vector<pt::Preset> makePresets() {
    return {
        { "Init", {} },
        { "Psy Lead 3/16 (ducked)", { { "time", 3 }, { "fb", 0.45f }, { "duck", 0.7f }, { "lowCut", 300.0f }, { "highCut", 6000.0f }, { "mix", 0.35f } } },
        { "Acid Bounce 1/8", { { "time", 2 }, { "fb", 0.35f }, { "duck", 0.5f }, { "lowCut", 400.0f }, { "highCut", 4500.0f }, { "mix", 0.3f } } },
        { "Goa Arp Triplet", { { "time", 1 }, { "fb", 0.5f }, { "duck", 0.4f }, { "lowCut", 350.0f }, { "highCut", 7000.0f }, { "mix", 0.3f } } },
        { "Dub Throw 1/4 (long tail)", { { "time", 5 }, { "fb", 0.72f }, { "duck", 0.2f }, { "lowCut", 500.0f }, { "highCut", 3000.0f }, { "wobble", 0.3f }, { "mix", 0.4f } } },
        { "Vocal Sample Space", { { "time", 6 }, { "fb", 0.4f }, { "duck", 0.9f }, { "release", 400.0f }, { "lowCut", 250.0f }, { "highCut", 5000.0f }, { "mix", 0.35f } } },
        { "Tape Wobble 3/8", { { "time", 6 }, { "fb", 0.55f }, { "duck", 0.5f }, { "lowCut", 300.0f }, { "highCut", 3500.0f }, { "wobble", 0.7f }, { "mix", 0.35f } } },
        { "Tight Slap 1/16", { { "time", 0 }, { "fb", 0.15f }, { "duck", 0.0f }, { "ping", 0.0f }, { "lowCut", 200.0f }, { "highCut", 9000.0f }, { "mix", 0.25f } } },
        { "Return Track (100% wet)", { { "time", 3 }, { "fb", 0.45f }, { "duck", 0.0f }, { "lowCut", 300.0f }, { "highCut", 6000.0f }, { "mix", 1.0f } } },
    };
}
}

class PsyEchoProcessor : public SaProcessor {
public:
    PsyEchoProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                     { "PsyEcho" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override { engine.prepare(sr); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    double getTailLengthSeconds() const override { return 10.0; }      // let Ableton play the echoes out after the clip ends
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        echo::Params p;
        p.time = geti("time"); p.feedback = get("fb"); p.pingPong = get("ping") > 0.5f;
        p.lowCutHz = get("lowCut"); p.highCutHz = get("highCut");
        p.duck = get("duck"); p.duckReleaseMs = get("release"); p.wobble = get("wobble");
        p.mix = get("mix"); p.outDb = get("out");
        const auto h = readHost();
        bpm.store((float) h.bpm);
        engine.process(b.getWritePointer(0), b.getWritePointer(1), n, p, h.bpm);
        duckDb.store(0.7f * duckDb.load() + 0.3f * engine.lastDuckDb);
    }
    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<float> duckDb { 0.0f }, bpm { 140.0f };
private:
    echo::Echo engine;
};

//==============================================================================
// Shows one bar: the gold dry hit, then the repeats (lavender = left, violet = right), shrinking by Feedback.
class EchoView : public juce::Component, private juce::Timer {
public:
    explicit EchoView(PsyEchoProcessor& p) : proc(p), meter("Ducking", [&p] { return p.duckDb.load(); }, 0.0f, 30.0f, false, " dB") { addAndMakeVisible(meter); startTimerHz(20); }
    void resized() override { meter.setBounds(getWidth() * 2 / 3 + 10, 40, getWidth() / 3 - 30, 24); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        auto lane = juce::Rectangle<float>(20.0f, 30.0f, r.getWidth() * 2.0f / 3.0f - 40.0f, r.getHeight() - 60.0f);
        g.setColour(ui::panel()); g.fillRoundedRectangle(lane, 8.0f);
        const float beats = 4.0f;                                           // one bar of 4/4
        for (int s = 0; s <= 16; ++s) {                                     // 16th grid, beats brighter
            const float x = lane.getX() + lane.getWidth() * (float) s / 16.0f;
            g.setColour(s % 4 == 0 ? ui::line().brighter(0.3f) : ui::line()); g.drawVerticalLine((int) x, lane.getY() + 4, lane.getBottom() - 4);
        }
        const float step = echo::beatsFor(proc.geti("time")), fb = proc.get("fb");
        const bool ping = proc.get("ping") > 0.5f;
        const float base = lane.getBottom() - 6.0f, full = lane.getHeight() - 16.0f;
        auto bar = [&](float beat, float level, juce::Colour c) {
            const float x = lane.getX() + lane.getWidth() * beat / beats, h = full * level;
            g.setColour(c); g.fillRoundedRectangle(x - 4.0f, base - h, 8.0f, h, 3.0f);
        };
        bar(0.0f, 1.0f, ui::gold());
        float lvl = 1.0f;
        for (int k = 1; k * step < beats && k < 64; ++k) {
            lvl = (k == 1 ? 0.85f : lvl * fb);
            if (lvl < 0.02f) break;
            bar(k * step, lvl, (!ping || k % 2 == 1) ? ui::lavender() : ui::violetBright());
        }
        g.setColour(ui::textDim()); g.setFont(10.5f);
        g.drawText("1 bar  -  gold = your sound, lavender = left echo, violet = right echo", lane.toNearestInt().translated(0, (int) lane.getHeight() + 2).withHeight(14), juce::Justification::left);
        auto txt = juce::Rectangle<int>((int) (r.getWidth() * 2 / 3) + 10, 80, (int) (r.getWidth() / 3) - 30, 120);
        g.setColour(ui::gold()); g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText("ECHO MAP   " + juce::String(proc.bpm.load(), 1) + " BPM", (int) (r.getWidth() * 2 / 3) + 10, 12, 260, 16, juce::Justification::left);
        g.setColour(ui::lavender()); g.setFont(12.5f);
        g.drawFittedText("The meter shows how much the echoes are pushed down while your sound plays. "
                         "When the lead stops, the echoes come back up and fill the gap.", txt, juce::Justification::topLeft, 6);
    }
private:
    void timerCallback() override { repaint(); }
    PsyEchoProcessor& proc; ui::MeterBar meter;
};

juce::AudioProcessorEditor* PsyEchoProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyEcho"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 200;
    s.defaultHint = "PsyEcho is a tempo-synced ping-pong delay that steps back while your lead plays and comes forward in the gaps. Try the preset Psy Lead 3/16.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new EchoView(static_cast<PsyEchoProcessor&>(pr)); };
    s.panels = {
        { "1  ECHO", "rhythm and length", 0, {
            { "time", "Time", "TIME: the note value of the echo, locked to Ableton's tempo. 3/16 (dotted 1/8) is the classic psy lead delay: the repeats land between the 16ths you play." },
            { "fb", "Feedback", "FEEDBACK: how many repeats. 30-50 % = a few clear echoes. Above 70 % = long dub tails." },
            { "ping", "Ping-Pong", "PING-PONG: echoes jump left, right, left. Off = each side echoes on its own (keeps the original stereo image)." },
            { "wobble", "Wobble", "WOBBLE: slow tape-like drift of the echo time. A little (10-30 %) makes the echoes feel alive and psychedelic." } } },
        { "2  TONE", "cleaner repeats", 0, {
            { "lowCut", "Low Cut", "LOW CUT: removes bass from every repeat, so the echoes never fight your kick and bass. 250-400 Hz is a good start." },
            { "highCut", "High Cut", "HIGH CUT: darkens every repeat. Lower = the echoes sit further back behind the lead." } } },
        { "3  DUCK", "echoes hide while you play", 0, {
            { "duck", "Duck", "DUCK: pushes the echoes down while your sound plays (up to 30 dB) so the lead stays clear. 0 = normal delay." },
            { "release", "Duck Release", "DUCK RELEASE: how fast the echoes come back after your sound stops. 150-300 ms feels natural." } } },
        { "4  OUTPUT", "blend and level", 0, {
            { "mix", "Mix", "MIX: 50 % = full original + full echoes. Below 50 % turns the echoes down, above 50 % turns the original down. 100 % = echoes only (for a Return track)." },
            { "out", "Output", "OUTPUT: final level." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyEchoProcessor(); }
