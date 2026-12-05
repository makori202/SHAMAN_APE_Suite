#include "SaEditor.h"
#include "ClipCore.h"

namespace {
std::vector<pt::Def> makeDefs() {
    return {
        pt::fl("drive", "Drive", 0.0f, 24.0f, 6.0f, pt::Db),
        pt::fl("ceiling", "Ceiling", -12.0f, 0.0f, -0.3f, pt::Db),
        pt::ch("shape", "Shape", { "Hard", "Soft", "Smooth" }, 1),
        pt::fl("knee", "Softness", 0.0f, 1.0f, 0.5f, pt::Pct),
        pt::ch("lowProt", "Low Protect", { "Off", "60 Hz", "100 Hz", "150 Hz", "250 Hz" }, 2),
        pt::ch("os", "Oversampling", { "Off", "2x", "4x" }, 2),
        pt::fl("mix", "Mix", 0.0f, 1.0f, 1.0f, pt::Pct),
        pt::fl("out", "Output", -12.0f, 6.0f, 0.0f, pt::Db),
    };
}
std::vector<pt::Preset> makePresets() {
    return {
        { "Init", {} },
        { "Gentle Glue (1-2 dB)", { { "drive", 2.0f }, { "shape", 2 }, { "knee", 0.8f }, { "ceiling", -0.5f } } },
        { "Club Master (4 dB)", {{ "lowProt", 2 },  { "drive", 4.0f }, { "shape", 1 }, { "knee", 0.5f }, { "ceiling", -0.3f } } },
        { "Psy Loud (7 dB)", {{ "lowProt", 2 },  { "drive", 7.0f }, { "shape", 1 }, { "knee", 0.35f }, { "ceiling", -0.2f } } },
        { "Hard Edge (kicks)", { { "drive", 6.0f }, { "shape", 0 }, { "ceiling", -0.5f } } },
        { "Smooth Warm", { { "drive", 5.0f }, { "shape", 2 }, { "ceiling", -0.5f } } },
        { "Bass Bus Safety", { { "drive", 3.0f }, { "shape", 1 }, { "knee", 0.6f }, { "ceiling", -3.0f } } },
        { "Parallel Crunch (50%)", { { "drive", 12.0f }, { "shape", 0 }, { "mix", 0.5f }, { "ceiling", -3.0f } } },
        { "Kick Peak Shave", { { "drive", 3.0f }, { "shape", 0 }, { "ceiling", -1.0f }, { "lowProt", 0 } } },
        { "Drum Bus Glue", { { "drive", 5.0f }, { "shape", 1 }, { "knee", 0.7f }, { "ceiling", -1.0f }, { "lowProt", 0 } } },
        { "Streaming Safe Master (-1 dB)", { { "lowProt", 2 }, { "drive", 3.0f }, { "shape", 2 }, { "knee", 0.6f }, { "ceiling", -1.0f } } },
        { "Lead Edge", { { "lowProt", 3 }, { "drive", 9.0f }, { "shape", 1 }, { "knee", 0.3f }, { "ceiling", -2.0f } } },
    };
}
constexpr int kMaxLatency = 24;
}

class PsyClipProcessor : public SaProcessor {
public:
    PsyClipProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                     { "PsyClip" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override {
        clipper.prepare(sr); for (auto& d : extra) { d.init(64); d.clear(); }
        setLatencySamples(kMaxLatency);                                   // always report the 4x latency; shorter modes are padded to match
    }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        clip::Params p;
        p.driveDb = get("drive"); p.ceilingDb = get("ceiling"); p.shape = geti("shape"); p.knee = get("knee");
        const int osI = geti("os"); p.oversample = osI == 2 ? 4 : (osI == 1 ? 2 : 1);
        { static const float hz[5] = { 0.0f, 60.0f, 100.0f, 150.0f, 250.0f }; p.lowProtectHz = hz[juce::jlimit(0, 4, geti("lowProt"))]; }
        p.mix = get("mix"); p.outDb = get("out");
        float* ch[2] = { b.getWritePointer(0), b.getWritePointer(1) };
        clipper.process(ch[0], ch[1], n, p);
        const int pad = kMaxLatency - clip::Clipper::latencySamples(p.oversample);
        if (pad > 0) for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { extra[c].push(ch[c][i]); ch[c][i] = extra[c].tap((float) pad); }
        else for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) extra[c].push(ch[c][i]);
        reduction.store(0.8f * reduction.load() + 0.2f * clipper.lastReductionDb);
    }
    juce::AudioProcessorEditor* createEditor() override;
    std::atomic<float> reduction { 0.0f };
private:
    clip::Clipper clipper; sa::DelayLine extra[2];
};

//==============================================================================
class ClipView : public juce::Component, private juce::Timer {
public:
    explicit ClipView(PsyClipProcessor& p) : proc(p), meter("Clipping", [&p] { return p.reduction.load(); }, 0.0f, 18.0f, false, " dB") { addAndMakeVisible(meter); startTimerHz(20); }
    void resized() override { meter.setBounds(getWidth() / 2 + 10, 40, getWidth() / 2 - 30, 24); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        auto sq = juce::Rectangle<float>(r.getHeight() - 20.0f, r.getHeight() - 20.0f).withCentre({ r.getWidth() * 0.25f, r.getCentreY() });
        g.setColour(ui::panel()); g.fillRoundedRectangle(sq, 8.0f);
        g.setColour(ui::line()); g.drawVerticalLine((int) sq.getCentreX(), sq.getY(), sq.getBottom()); g.drawHorizontalLine((int) sq.getCentreY(), sq.getX(), sq.getRight());
        const float drive = juce::Decibels::decibelsToGain(proc.get("drive")), ceil = juce::Decibels::decibelsToGain(proc.get("ceiling"));
        const int shape = proc.geti("shape"); const float knee = proc.get("knee");
        juce::Path p; const float range = 2.0f;                                   // input -range..+range (digital full scale = 1)
        for (int i = 0; i <= 200; ++i) {
            const float xin = -range + 2.0f * range * (float) i / 200.0f;
            const float y = clip::curve(xin * drive / ceil, shape, knee) * ceil;
            const float px = sq.getX() + sq.getWidth() * (xin + range) / (2.0f * range), py = sq.getCentreY() - y * sq.getHeight() / (2.0f * range);
            if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
        }
        g.setColour(ui::textDim()); g.drawRect(sq.getX() + sq.getWidth() * 0.25f, sq.getY() + sq.getHeight() * 0.25f, sq.getWidth() * 0.5f, sq.getHeight() * 0.5f, 1.0f);
        g.setColour(ui::gold()); g.strokePath(p, juce::PathStrokeType(2.5f));
        g.setColour(ui::textDim()); g.setFont(10.5f); g.drawText("input", (int) sq.getRight() - 50, (int) sq.getCentreY() + 2, 46, 12, juce::Justification::right);
        g.drawText("output", (int) sq.getCentreX() + 4, (int) sq.getY() + 2, 50, 12, juce::Justification::left);
        g.setColour(ui::gold()); g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText("CLIP CURVE", (int) (r.getWidth() * 0.5f) + 10, 12, 200, 16, juce::Justification::left);
        g.setColour(ui::lavender()); g.setFont(12.5f);
        g.drawFittedText("The gold line shows what comes out for every level that goes in. The small box is digital full scale. Nothing ever passes the Ceiling. "
                         "Put PsyClip last on the master, before your final dither or limiter. If the clipping meter shows more than 6 dB all the time, lower Drive.",
                         juce::Rectangle<int>((int) (r.getWidth() * 0.5f) + 10, 80, (int) (r.getWidth() * 0.5f) - 30, 110), juce::Justification::topLeft, 7);
    }
private:
    void timerCallback() override { repaint(); }
    PsyClipProcessor& proc; ui::MeterBar meter;
};

juce::AudioProcessorEditor* PsyClipProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyClip"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 200;
    s.defaultHint = "PsyClip catches peaks by clipping them cleanly (with oversampling) so your master gets louder without a harsh limiter.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new ClipView(static_cast<PsyClipProcessor&>(pr)); };
    s.panels = {
        { "1  CLIP", "how hard and how round", 0, {
            { "drive", "Drive", "DRIVE: pushes the signal into the clipper. 3-6 dB is a normal master. Watch the clipping meter." },
            { "shape", "Shape", "SHAPE: Hard = loudest and edgy. Soft = round and loud. Smooth = warmest and gentlest." },
            { "knee", "Softness", "SOFTNESS: for Soft shape. Higher = the rounding starts earlier (more warmth, less transparent)." },
            { "ceiling", "Ceiling", "CEILING: the maximum level. No sample can pass it. -0.3 dB is safe for most streaming and club files." } } },
        { "2  QUALITY", "cleaner lows and highs", 0, {
            { "lowProt", "Low Protect", "LOW PROTECT: keeps the clipping distortion out of the bass. Kick and sub stay clean and punchy, only the mids and highs get the loudness. 100 Hz is a good start for psytrance." },
            { "os", "Oversampling", "OVERSAMPLING: clips at a higher sample rate so harsh digital aliasing is reduced. 4x is cleanest (adds 24 samples delay, reported to Ableton)." } } },
        { "3  OUTPUT", "blend and level", 0, {
            { "mix", "Mix", "MIX: parallel clipping. 50% keeps the punch of the original with the loudness of the clipped signal." },
            { "out", "Output", "OUTPUT: final level, after the ceiling." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyClipProcessor(); }
