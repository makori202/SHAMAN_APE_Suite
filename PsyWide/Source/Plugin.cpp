#include <array>
#include "SaEditor.h"
#include "WideCore.h"

namespace {
std::vector<pt::Def> makeDefs() {
    return {
        pt::fl("xLow", "Low Split", 40.0f, 400.0f, 150.0f, pt::Hz, 120.0f),
        pt::fl("xHigh", "High Split", 1000.0f, 12000.0f, 4500.0f, pt::Hz, 4000.0f),
        pt::fl("wLow", "Low Width", 0.0f, 2.0f, 0.0f, pt::Pct),
        pt::fl("wMid", "Mid Width", 0.0f, 2.0f, 1.0f, pt::Pct),
        pt::fl("wHigh", "High Width", 0.0f, 2.0f, 1.2f, pt::Pct),
        pt::fl("stereoize", "Stereoize", 0.0f, 1.0f, 0.0f, pt::Pct),
        pt::fl("balance", "Balance", -1.0f, 1.0f, 0.0f, pt::Pct),
        pt::fl("midGain", "Mid Gain", -12.0f, 12.0f, 0.0f, pt::Db),
        pt::fl("sideGain", "Side Gain", -12.0f, 12.0f, 0.0f, pt::Db),
        pt::fl("mix", "Mix", 0.0f, 1.0f, 1.0f, pt::Pct),
        pt::fl("out", "Output", -12.0f, 12.0f, 0.0f, pt::Db),
    };
}
std::vector<pt::Preset> makePresets() {
    return {
        { "Init", {} },
        { "Psy Master - Sub Safe", { { "xLow", 130 }, { "wLow", 0.0f }, { "wMid", 1.0f }, { "wHigh", 1.15f } } },
        { "Wide Leads", { { "xLow", 180 }, { "wLow", 0.0f }, { "wMid", 1.35f }, { "wHigh", 1.6f } } },
        { "Mono Lead to Wide", { { "xLow", 160 }, { "wLow", 0.0f }, { "wMid", 1.0f }, { "wHigh", 1.3f }, { "stereoize", 0.45f } } },
        { "Huge Pads / Atmos", { { "xLow", 200 }, { "wLow", 0.3f }, { "wMid", 1.6f }, { "wHigh", 1.9f } } },
        { "Tight Club (narrow mids)", { { "xLow", 150 }, { "wLow", 0.0f }, { "wMid", 0.8f }, { "wHigh", 1.0f } } },
        { "Dark Forest Narrow", { { "xLow", 140 }, { "wLow", 0.0f }, { "wMid", 0.7f }, { "wHigh", 0.9f } } },
        { "Space Highs Only", { { "xLow", 250 }, { "xHigh", 3000 }, { "wLow", 0.0f }, { "wMid", 1.0f }, { "wHigh", 2.0f } } },
        { "Mono Check (everything mono)", { { "wLow", 0.0f }, { "wMid", 0.0f }, { "wHigh", 0.0f } } },
        { "Focus Center (more mid)", { { "wMid", 0.9f }, { "wHigh", 1.0f }, { "midGain", 1.5f }, { "sideGain", -1.5f } } },
        { "Mono Bass Bus", { { "xLow", 200 }, { "xHigh", 2500 }, { "wLow", 0.0f }, { "wMid", 0.0f }, { "wHigh", 0.5f } } },
        { "Wide FX Return", { { "xLow", 220 }, { "wLow", 0.2f }, { "wMid", 1.5f }, { "wHigh", 2.0f }, { "stereoize", 0.35f } } },
        { "Subtle Master Widen", { { "xLow", 120 }, { "wLow", 0.0f }, { "wMid", 1.1f }, { "wHigh", 1.25f } } },
    };
}
}

class PsyWideProcessor : public SaProcessor {
public:
    PsyWideProcessor() : SaProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true),
                                     { "PsyWide" }, makeDefs(), makePresets()) {}
    void prepareToPlay(double sr, int) override { im.prepare(sr); }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals nd;
        const int n = b.getNumSamples();
        if (b.getNumChannels() < 2 || n == 0) return;
        sa::scrub(b.getWritePointer(0), n); sa::scrub(b.getWritePointer(1), n);
        wide::Params p;
        p.xoverLow = get("xLow"); p.xoverHigh = std::max(get("xHigh"), p.xoverLow * 2.0f);
        p.widthLow = get("wLow"); p.widthMid = get("wMid"); p.widthHigh = get("wHigh");
        p.stereoize = get("stereoize"); p.balance = get("balance"); p.midGainDb = get("midGain"); p.sideGainDb = get("sideGain"); p.mix = get("mix"); p.outDb = get("out");
        float* L = b.getWritePointer(0); float* R = b.getWritePointer(1);
        im.process(L, R, n, p);
        corr.store(0.85f * corr.load() + 0.15f * im.takeCorrelation());
        int h = head.load();
        for (int i = 0; i < n; i += 16) { ring[(size_t) h] = L[i]; ring[(size_t) (h + 1)] = R[i]; h = (h + 2) % kRing; }
        head.store(h);
    }
    juce::AudioProcessorEditor* createEditor() override;
    static constexpr int kRing = 1024;
    std::array<std::atomic<float>, kRing> ring {};
    std::atomic<int> head { 0 };
    std::atomic<float> corr { 1.0f };
private:
    wide::Imager im;
};

//==============================================================================
class WideView : public juce::Component, private juce::Timer {
public:
    explicit WideView(PsyWideProcessor& p) : proc(p), meter("Correlation", [&p] { return p.corr.load(); }, -1.0f, 1.0f, true) {
        addAndMakeVisible(meter); startTimerHz(30);
    }
    void resized() override { meter.setBounds(getWidth() / 2 + 10, 40, getWidth() / 2 - 30, 24); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(ui::abyss()); g.fillRoundedRectangle(r, 10.0f);
        g.setColour(ui::line()); g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.0f);
        auto sq = juce::Rectangle<float>(r.getHeight() - 20.0f, r.getHeight() - 20.0f).withCentre({ r.getWidth() * 0.25f, r.getCentreY() });
        g.setColour(ui::panel()); g.fillRoundedRectangle(sq, 8.0f);
        const auto c = sq.getCentre(); const float rad = sq.getWidth() * 0.46f;
        g.setColour(ui::line()); g.drawLine(c.x - rad, c.y, c.x + rad, c.y); g.drawLine(c.x, c.y - rad, c.x, c.y + rad);
        g.drawLine(c.x - rad, c.y + rad, c.x + rad, c.y - rad, 1.0f); g.drawLine(c.x - rad, c.y - rad, c.x + rad, c.y + rad, 1.0f);
        g.setColour(ui::textDim()); g.setFont(10.5f);
        g.drawText("MONO", (int) c.x - 20, (int) sq.getY() + 2, 40, 12, juce::Justification::centred);
        g.drawText("L", (int) sq.getX() + 4, (int) sq.getY() + 2, 14, 12, juce::Justification::left);
        g.drawText("R", (int) sq.getRight() - 18, (int) sq.getY() + 2, 14, 12, juce::Justification::right);
        const int hd = proc.head.load();
        for (int k = 0; k < PsyWideProcessor::kRing / 2; ++k) {
            const int idx = (hd + 2 * k) % PsyWideProcessor::kRing;
            const float l = proc.ring[(size_t) idx].load(), rr = proc.ring[(size_t) (idx + 1)].load();
            const float x = c.x + (l - rr) * 0.7071f * rad * 1.6f, y = c.y - (l + rr) * 0.7071f * rad * 1.6f;
            g.setColour(ui::gold().withAlpha(0.15f + 0.6f * (float) k / (PsyWideProcessor::kRing / 2)));
            g.fillRect(juce::jlimit(sq.getX(), sq.getRight() - 2.0f, x), juce::jlimit(sq.getY(), sq.getBottom() - 2.0f, y), 2.0f, 2.0f);
        }
        g.setColour(ui::gold()); g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText("STEREO SCOPE", (int) (r.getWidth() * 0.5f) + 10, 12, 200, 16, juce::Justification::left);
        g.setColour(ui::lavender()); g.setFont(12.5f);
        g.drawFittedText("Straight up = mono (safe for club systems). Wide spread = stereo. The correlation bar should stay on the right (+) side for the low end. "
                         "If it goes far left (-), your track loses power in mono: lower the widths or raise Low Split.",
                         juce::Rectangle<int>((int) (r.getWidth() * 0.5f) + 10, 80, (int) (r.getWidth() * 0.5f) - 30, 100), juce::Justification::topLeft, 6);
    }
private:
    void timerCallback() override { repaint(); }
    PsyWideProcessor& proc; ui::MeterBar meter;
};

juce::AudioProcessorEditor* PsyWideProcessor::createEditor() {
    EditorSpec s;
    s.product = "PsyWide"; s.version = "v1.0.0"; s.width = 1100; s.rowHeight = 150; s.viewHeight = 200;
    s.defaultHint = "PsyWide widens your highs and keeps the low end mono. Put it on the master or a group. Check the scope and the correlation bar.";
    s.makeView = [](SaProcessor& pr, std::function<void(const juce::String&)>) -> juce::Component* { return new WideView(static_cast<PsyWideProcessor&>(pr)); };
    s.panels = {
        { "1  SPLIT", "where the 3 bands are cut", 0, {
            { "xLow", "Low Split", "LOW SPLIT: everything below is the LOW band (kick and bass). 120-150 Hz is a good start for psytrance." },
            { "xHigh", "High Split", "HIGH SPLIT: everything above is the HIGH band (hats, air). Between the two splits is the MID band." } } },
        { "2  WIDTH", "0% = mono, 100% = as is, 200% = double", 0, {
            { "wLow", "Low Width", "LOW WIDTH: keep this at 0% so kick and bass stay mono. Clubs and festival PA need a mono low end." },
            { "wMid", "Mid Width", "MID WIDTH: leads, vocals, synths. 100-140% widens without losing the center." },
            { "wHigh", "High Width", "HIGH WIDTH: hats, noise, air. Up to 200% for a big, open top." } } },
        { "3  TRIM", "mid / side balance", 0, {
            { "stereoize", "Stereoize", "STEREOIZE: makes a mono sound (mono lead or pad) wide by adding a short delayed copy to the sides. Bass is not touched and it folds to mono with no phase loss. 20-50% is plenty." },
            { "balance", "Balance", "BALANCE: shifts the whole picture left or right. 0% = centered." },
            { "midGain", "Mid Gain", "MID GAIN: level of the center (what is the same in left and right)." },
            { "sideGain", "Side Gain", "SIDE GAIN: level of the sides. Adds or removes width without changing the center." } } },
        { "4  OUTPUT", "blend and level", 0, {
            { "mix", "Mix", "MIX: blend with the untouched sound." },
            { "out", "Output", "OUTPUT: final level." } } },
    };
    return new SaEditor(*this, std::move(s));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyWideProcessor(); }
