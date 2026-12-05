#include <limits>
#include "SaEditor.h"
#include "RampCore.h"

namespace {
const double kPhrase[5] = { 4, 8, 16, 32, 64 };
const double kRise[6] = { 1, 2, 4, 8, 16, 32 };
const double kBeats[9] = { 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64 };   // 1/16 ... 16 bars

std::vector<pt::Def> makeDefs() {
    std::vector<pt::Def> d;
    d.push_back(pt::ch("mode", "Mode", { "Rise (once per phrase)", "LFO (loops)" }, 0));
    d.push_back(pt::ch("type", "Filter", { "Low-pass", "High-pass", "Band-pass" }, 1));
    d.push_back(pt::fl("res", "Resonance", 0.0f, 1.0f, 0.2f, pt::Pct));
    d.push_back(pt::fl("resRise", "Res Rise", 0.0f, 1.0f, 0.0f, pt::Pct));
    d.push_back(pt::fl("drive", "Drive", 0.0f, 1.0f, 0.0f, pt::Pct));
    d.push_back(pt::ch("phrase", "Phrase (bars)", { "4", "8", "16", "32", "64" }, 1));
    d.push_back(pt::ch("rise", "Ramp (bars)", { "1", "2", "4", "8", "16", "32" }, 3));
    d.push_back(pt::it("phOff", "Phrase Offset", 0, 63, 0));
    d.push_back(pt::fl("start", "Start", 20.0f, 20000.0f, 20.0f, pt::Hz, 800.0f));
    d.push_back(pt::fl("end", "End", 20.0f, 20000.0f, 2000.0f, pt::Hz, 800.0f));
    d.push_back(pt::fl("curve", "Curve", -1.0f, 1.0f, 0.3f, pt::Pct));
    d.push_back(pt::bo("hold", "Hold Start", false));
    d.push_back(pt::ch("rate", "Rate", { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 4));
    d.push_back(pt::ch("shape", "Shape", { "Sine", "Triangle", "Saw Down", "Saw Up", "Square", "16 Random Steps" }, 0));
    d.push_back(pt::fl("center", "Center", 60.0f, 16000.0f, 1200.0f, pt::Hz, 1200.0f));
    d.push_back(pt::fl("octaves", "Depth (oct)", 0.0f, 4.0f, 2.0f, pt::None));
    d.push_back(pt::fl("stereo", "Stereo Phase", 0.0f, 1.0f, 0.0f, pt::Pct));
    d.push_back(pt::fl("glide", "Glide", 0.0f, 500.0f, 0.0f, pt::Ms, 60.0f));
    d.push_back(pt::it("seed", "Pattern Seed", 1, 64, 1));
    d.push_back(pt::fl("mix", "Mix", 0.0f, 1.0f, 1.0f, pt::Pct));
    d.push_back(pt::fl("out", "Output", -12.0f, 12.0f, 0.0f, pt::Db));
    return d;
}

std::vector<pt::Preset> makePresets() {
    return {
        { "Init", {} },
        { "Bass HP Rise (8 bars)", { { "mode", 0 }, { "type", 1 }, { "phrase", 2 }, { "rise", 3 }, { "start", 20 }, { "end", 700 }, { "curve", 0.4f }, { "res", 0.15f } } },
        { "Kick HP Rise (4 bars)", { { "mode", 0 }, { "type", 1 }, { "phrase", 1 }, { "rise", 2 }, { "start", 20 }, { "end", 400 }, { "curve", 0.3f }, { "res", 0.1f } } },
        { "Build-Up HP (16 bars, big)", { { "mode", 0 }, { "type", 1 }, { "phrase", 3 }, { "rise", 4 }, { "start", 30 }, { "end", 3500 }, { "curve", 0.5f }, { "res", 0.3f }, { "resRise", 0.35f } } },
        { "Pad Opens (LP, 16 bars)", { { "mode", 0 }, { "type", 0 }, { "phrase", 3 }, { "rise", 4 }, { "start", 250 }, { "end", 16000 }, { "curve", 0.2f }, { "hold", 1 }, { "res", 0.2f } } },
        { "Lead Sweep In (LP, 8 bars)", { { "mode", 0 }, { "type", 0 }, { "phrase", 2 }, { "rise", 3 }, { "start", 400 }, { "end", 14000 }, { "curve", 0.0f }, { "hold", 1 }, { "res", 0.35f } } },
        { "Closing Before Drop (BP, 4 bars)", { { "mode", 0 }, { "type", 2 }, { "phrase", 1 }, { "rise", 2 }, { "start", 300 }, { "end", 5000 }, { "curve", 0.4f }, { "res", 0.55f } } },
        { "Acid Wobble (LP, 1/8)", { { "mode", 1 }, { "type", 0 }, { "rate", 1 }, { "shape", 1 }, { "center", 900 }, { "octaves", 1.6f }, { "res", 0.65f }, { "drive", 0.35f } } },
        { "Acid 16 Random (LP)", { { "mode", 1 }, { "type", 0 }, { "rate", 4 }, { "shape", 5 }, { "center", 700 }, { "octaves", 1.8f }, { "res", 0.7f }, { "drive", 0.45f }, { "glide", 25 } } },
        { "Acid Saw Squelch (1/4)", { { "mode", 1 }, { "type", 0 }, { "rate", 2 }, { "shape", 2 }, { "center", 600 }, { "octaves", 2.2f }, { "res", 0.75f }, { "drive", 0.5f } } },
        { "Pad Drift (slow, wide)", { { "mode", 1 }, { "type", 0 }, { "rate", 7 }, { "shape", 0 }, { "center", 2200 }, { "octaves", 1.0f }, { "res", 0.15f }, { "stereo", 0.6f } } },
        { "Pad Breathing (2 bars)", { { "mode", 1 }, { "type", 0 }, { "rate", 5 }, { "shape", 1 }, { "center", 1800 }, { "octaves", 0.8f }, { "res", 0.2f }, { "stereo", 0.35f } } },
        { "Rolling Bass Filter (1/16 saw)", { { "mode", 1 }, { "type", 0 }, { "rate", 0 }, { "shape", 2 }, { "center", 350 }, { "octaves", 1.0f }, { "res", 0.35f }, { "mix", 0.85f } } },
        { "Kick+Bass HP Rise (2 bars, fast)", { { "mode", 0 }, { "type", 1 }, { "phrase", 0 }, { "rise", 1 }, { "start", 20 }, { "end", 500 }, { "curve", 0.5f }, { "res", 0.12f } } },
        { "Drop Reverse: Open LP (16 bars)", { { "mode", 0 }, { "type", 0 }, { "phrase", 3 }, { "rise", 4 }, { "start", 200 }, { "end", 12000 }, { "curve", 0.35f }, { "hold", 1 }, { "res", 0.2f } } },
        { "Last Bar Squeeze (BP, 1 bar)", { { "mode", 0 }, { "type", 2 }, { "phrase", 0 }, { "rise", 0 }, { "start", 300 }, { "end", 3500 }, { "curve", 0.2f }, { "res", 0.35f } } },
        { "Acid 1/16 Zip (saw down)", { { "mode", 1 }, { "type", 0 }, { "rate", 0 }, { "shape", 2 }, { "center", 700 }, { "octaves", 2.2f }, { "res", 0.6f }, { "drive", 0.25f } } },
        { "Slow Sweep Pad (4 bars)", { { "mode", 1 }, { "type", 0 }, { "rate", 6 }, { "shape", 1 }, { "center", 1400 }, { "octaves", 2.5f }, { "res", 0.25f }, { "stereo", 0.4f } } },
        { "Filter Pump (1/4 saw up)", { { "mode", 1 }, { "type", 0 }, { "rate", 2 }, { "shape", 3 }, { "center", 500 }, { "octaves", 2.0f }, { "res", 0.35f } } },
    };
}
}

class PsyRampProcessor : public SaProcessor {
public:
    PsyRampProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                     { "PsyRamp" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override { filt.prepare(sr); freePpq = 0.0; }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    ramp::Params buildParams() {
        ramp::Params p;
        auto* s = this;
        p.mode = s->geti("mode"); p.type = s->geti("type");
        p.phraseBars = kPhrase[juce::jlimit(0, 4, s->geti("phrase"))]; p.riseBars = kRise[juce::jlimit(0, 5, s->geti("rise"))];
        p.offsetBars = s->geti("phOff"); p.startHz = s->get("start"); p.endHz = s->get("end"); p.curve = s->get("curve");
        p.hold = s->get("hold") > 0.5f; p.resRise = s->get("resRise");
        p.beatsPerCycle = kBeats[juce::jlimit(0, 8, s->geti("rate"))]; p.shape = s->geti("shape");
        p.centerHz = s->get("center"); p.octaves = s->get("octaves"); p.stereo = s->get("stereo"); p.glideMs = s->get("glide"); p.seed = s->geti("seed");
        p.res = s->get("res"); p.drive = s->get("drive"); p.mix = s->get("mix");
        return p;
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        const auto p = buildParams();
        const auto h = readHost();
        double ppq;
        if (h.valid && h.playing) { ppq = h.ppq; freePpq = h.ppq; }
        else { ppq = freePpq; }                                   // host stopped: keep moving at the host tempo so you can hear it
        filt.process(b.getWritePointer(0), b.getWritePointer(1), n, p, ppq, h.bpm);
        freePpq = ppq + (double) n / (getSampleRate() * 60.0 / h.bpm);
        const float og = juce::Decibels::decibelsToGain(get("out"));
        if (og != 1.0f) b.applyGain(og);
        uiPos.store((float) filt.currentPos()); uiFreq.store(filt.currentFreq());
    }
    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<float> uiPos { 0.0f }, uiFreq { 1000.0f };
private:
    ramp::Filter filt; double freePpq = 0.0;
};

//==============================================================================
class RampView : public juce::Component, private juce::Timer {
public:
    explicit RampView(PsyRampProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        const auto p = proc.buildParams();
        auto plot = r.reduced(16.0f, 28.0f); plot.removeFromBottom(4.0f);
        auto yOf = [&](float hz) { return plot.getBottom() - plot.getHeight() * std::log(hz / 20.0f) / std::log(1000.0f); };
        // frequency grid
        g.setFont(10.5f);
        for (float hz : { 50.0f, 100.0f, 500.0f, 1000.0f, 5000.0f, 10000.0f }) {
            g.setColour(ui::line().withAlpha(0.7f)); g.drawHorizontalLine((int) yOf(hz), plot.getX(), plot.getRight());
            g.setColour(ui::textDim()); g.drawText(hz >= 1000.0f ? juce::String((int) (hz / 1000.0f)) + "k" : juce::String((int) hz), (int) r.getX() + 2, (int) yOf(hz) - 7, 30, 14, juce::Justification::left);
        }
        juce::Path path, pathR;
        const int N = 240;
        if (p.mode == ramp::Rise) {
            const double ph = p.phraseBars, rb = std::min(p.riseBars, ph), rs = ph - rb;
            auto win = juce::Rectangle<float>(plot.getX() + plot.getWidth() * (float) (rs / ph), plot.getY(), plot.getWidth() * (float) (rb / ph), plot.getHeight());
            g.setColour(ui::violet().withAlpha(0.14f)); g.fillRect(win);
            for (int b = 0; b <= (int) ph; ++b) {
                const float x = plot.getX() + plot.getWidth() * (float) b / (float) ph;
                g.setColour(ui::line().withAlpha(b % 4 == 0 ? 0.9f : 0.4f)); g.drawVerticalLine((int) x, plot.getY(), plot.getBottom());
            }
            for (int i = 0; i <= N; ++i) {
                const double t = ph * i / N; const float x = plot.getX() + plot.getWidth() * (float) i / N;
                float y;
                if (t >= rs) y = yOf(ramp::rampFreq((float) ((t - rs) / rb), p)); else if (p.hold) y = yOf(std::max(20.0f, p.startHz)); else y = std::numeric_limits<float>::quiet_NaN();
                if (std::isnan(y)) continue;
                if (path.isEmpty()) path.startNewSubPath(x, y); else path.lineTo(x, y);
            }
            g.setColour(ui::textDim()); g.setFont(11.5f);
            g.drawText("RISE  -  the filter sweeps in the last " + juce::String((int) rb) + " bar(s) of every " + juce::String((int) ph) + " bars, then snaps back (bars shown below)", 14, 6, getWidth() - 28, 16, juce::Justification::left);
            g.setColour(ui::textDim()); g.setFont(10.0f);
            for (int b = 0; b < (int) ph; b += (ph > 16 ? 8 : 4)) g.drawText(juce::String(b + 1), (int) (plot.getX() + plot.getWidth() * (float) b / (float) ph) + 2, (int) plot.getBottom() - 1, 24, 14, juce::Justification::left);
        } else {
            for (int i = 0; i <= N; ++i) {
                const double cyc = (double) i / N; const float x = plot.getX() + plot.getWidth() * (float) i / N;
                const float yl = yOf(ramp::lfoFreq(ramp::lfoValue(cyc, p.shape, p.seed), p));
                const float yr = yOf(ramp::lfoFreq(ramp::lfoValue(cyc + 0.5 * p.stereo, p.shape, p.seed), p));
                if (i == 0) { path.startNewSubPath(x, yl); pathR.startNewSubPath(x, yr); } else { path.lineTo(x, yl); pathR.lineTo(x, yr); }
            }
            g.setColour(ui::textDim()); g.setFont(11.5f);
            g.drawText("LFO  -  one cycle shown, it repeats forever and stays locked to the song position", 14, 6, getWidth() - 28, 16, juce::Justification::left);
            if (p.stereo > 0.01f) { g.setColour(ui::violetBright().withAlpha(0.8f)); g.strokePath(pathR, juce::PathStrokeType(1.6f)); }
        }
        g.setColour(ui::gold()); g.strokePath(path, juce::PathStrokeType(2.4f));
        const float x = plot.getX() + plot.getWidth() * pos;
        g.setColour(ui::lavender().withAlpha(0.85f)); g.drawVerticalLine((int) x, plot.getY(), plot.getBottom());
        const float fy = yOf(juce::jlimit(20.0f, 20000.0f, freq));
        g.setColour(ui::goldLight()); g.fillEllipse(x - 4.0f, fy - 4.0f, 8.0f, 8.0f);
    }
private:
    void timerCallback() override { pos = proc.uiPos.load(); freq = proc.uiFreq.load(); repaint(); }
    PsyRampProcessor& proc; float pos = 0.0f, freq = 1000.0f;
};

juce::AudioProcessorEditor* PsyRampProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyRamp"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 140; s.viewHeight = 200;
    s.defaultHint = "PsyRamp moves a filter in time with the song, so you do not have to draw automation. RISE = a sweep before a new part. LFO = acid and pad movement.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new RampView(static_cast<PsyRampProcessor&>(pr)); };
    s.panels = {
        { "1  MODE & FILTER", "what moves, and the filter", 0, {
            { "mode", "Mode", "MODE: Rise = one sweep at the end of every phrase (build-ups). LFO = a loop that never stops (acid, pads).", 1.6f },
            { "type", "Filter", "FILTER: High-pass for bass/kick/build-ups (thins the sound as it rises). Low-pass for pads/leads/acid (opens the sound).", 1.4f },
            { "res", "Resonance", "RESONANCE: the whistle at the cutoff. 0-30% = clean, 60%+ = acid squeal. It is limited, it will not blow up." },
            { "resRise", "Res Rise", "RES RISE (Rise mode): adds resonance toward the end of the sweep for a classic build-up scream." },
            { "drive", "Drive", "DRIVE: soft saturation before the filter. 30-50% gives acid its bite." } } },
        { "2  OUTPUT", "blend and level", 0, {
            { "mix", "Mix", "MIX: wet / dry. 100% = fully filtered." },
            { "out", "Output", "OUTPUT: final level." } } },
        { "3  RISE", "Rise mode: when and how the sweep happens", 1, {
            { "phrase", "Phrase (bars)", "PHRASE: the section length in bars. Most trance parts are 8, 16 or 32 bars. The sweep restarts every phrase.", 1.2f },
            { "rise", "Ramp (bars)", "RAMP: how many bars at the END of the phrase the sweep lasts. 8 = long build, 2 = short fill.", 1.2f },
            { "phOff", "Phrase Offset", "PHRASE OFFSET: if your part starts on bar 5 and not bar 1, set 4 so the sweep ends exactly where the part ends." },
            { "start", "Start", "START: cutoff at the beginning of the ramp." },
            { "end", "End", "END: cutoff at the end of the ramp, right before the drop. HP: 500-3000 Hz. LP: 12-20 kHz." },
            { "curve", "Curve", "CURVE: above 0 = slow start and fast finish (more tension). Below 0 = fast start." },
            { "hold", "Hold Start", "HOLD START: on = the filter waits at START until the ramp begins (pad stays muffled, then opens). Off = no filtering until the ramp.", 0.9f } } },
        { "4  LFO", "LFO mode: acid and pad movement", 2, {
            { "rate", "Rate", "RATE: one full cycle. 1/8 and 1/4 = acid wobble, 2-8 bars = slow pad movement.", 1.1f },
            { "shape", "Shape", "SHAPE: Sine/Triangle = smooth. Saw = squelchy sweeps. 16 Random Steps = classic acid pattern (the Seed picks the pattern).", 1.5f },
            { "center", "Center", "CENTER: the middle cutoff the LFO moves around." },
            { "octaves", "Depth (oct)", "DEPTH: how far the cutoff moves, in octaves (each octave doubles the frequency)." },
            { "stereo", "Stereo Phase", "STEREO PHASE: left and right move at different times, so a pad swirls across the stereo field." },
            { "glide", "Glide", "GLIDE: slides between random steps (acid slide feel). 0 = hard steps." },
            { "seed", "Pattern Seed", "PATTERN SEED: pick a different random acid pattern. Same number = same pattern, always." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyRampProcessor(); }
