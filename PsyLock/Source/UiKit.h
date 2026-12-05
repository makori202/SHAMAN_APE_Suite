// PsyLock UI kit - native JUCE components (no WebView, works on Windows + macOS)
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Brand.h"
#include "Dsp.h"

namespace ui {

//==============================================================================
class PsyLook : public juce::LookAndFeel_V4 {
public:
    PsyLook() {
        setColour(juce::Slider::textBoxTextColourId, textHi());
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, textDim());
        setColour(juce::ComboBox::backgroundColourId, panelHi());
        setColour(juce::ComboBox::textColourId, textHi());
        setColour(juce::ComboBox::outlineColourId, line());
        setColour(juce::ComboBox::arrowColourId, gold());
        setColour(juce::PopupMenu::backgroundColourId, panel());
        setColour(juce::PopupMenu::textColourId, textHi());
        setColour(juce::PopupMenu::highlightedBackgroundColourId, violet().withAlpha(0.55f));
        setColour(juce::TextButton::buttonColourId, panelHi());
        setColour(juce::TextButton::textColourOffId, textHi());
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float startA, float endA,
                          juce::Slider& s) override {
        auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.0f);
        const float radius = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = startA + pos * (endA - startA);
        const float lw = juce::jmax(2.5f, radius * 0.10f);
        const float arcR = radius - lw * 0.5f;

        juce::Path track;
        track.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, startA, endA, true);
        g.setColour(line());
        g.strokePath(track, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, startA, angle, true);
        if (s.isEnabled()) {
            g.setColour(gold());
        } else g.setColour(textDim());
        g.strokePath(val, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = radius * 0.66f;
        g.setColour(bg().brighter(0.05f));
        g.fillEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour(line().brighter(0.15f));
        g.drawEllipse(c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
        juce::Path p;
        p.addRoundedRectangle(-1.0f, -kr + 3.0f, 2.0f, kr * 0.55f, 1.0f);
        p.applyTransform(juce::AffineTransform::rotation(angle).translated(c.x, c.y));
        g.setColour(textHi());
        g.fillPath(p);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool) override {
        auto r = b.getLocalBounds().toFloat().reduced(2.0f);
        const bool on = b.getToggleState();
        g.setColour(on ? violet().withAlpha(0.30f) : panel());
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(on ? violetBright() : (hl ? violetBright().withAlpha(0.7f) : line()));
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
        g.setColour(on ? gold() : (hl ? textHi() : lavender()));
        g.setFont(juce::Font(12.5f, on ? juce::Font::bold : juce::Font::plain));
        g.drawText(b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down) override {
        auto r = b.getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(down ? goldDeep() : (hl ? goldLight() : gold()));
        g.fillRoundedRectangle(r, 5.0f);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override {
        g.setColour(bg());
        g.setFont(g.getCurrentFont().withHeight(14.0f).boldened());
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};

//==============================================================================
class KnobCell : public juce::Component {
public:
    KnobCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                   juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
        slider.setMouseDragSensitivity(180);
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(label.getFont().withHeight(12.0f));
        addAndMakeVisible(slider);
        addAndMakeVisible(label);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, slider);
    }
    void resized() override {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(16));
        slider.setBounds(r);
    }
private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

class ComboCell : public juce::Component {
public:
    ComboCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id)))
            combo.addItemList(cp->choices, 1);
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(label.getFont().withHeight(12.0f));
        addAndMakeVisible(combo);
        addAndMakeVisible(label);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(s, id, combo);
    }
    void resized() override {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(16));
        combo.setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth() - 6, 110), 28));
    }
private:
    juce::ComboBox combo;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attach;
};

class ToggleCell : public juce::Component {
public:
    ToggleCell(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text) {
        button.setButtonText(text);
        addAndMakeVisible(button);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(s, id, button);
    }
    void resized() override {
        button.setBounds(getLocalBounds().withSizeKeepingCentre(juce::jmin(getWidth() - 6, 96), 30));
    }
    juce::ToggleButton& get() { return button; }
private:
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
};

//==============================================================================
class Panel : public juce::Component {
public:
    explicit Panel(const juce::String& t, const juce::String& subtitle = {}) : title(t), sub(subtitle) {}
    void addCell(juce::Component& c, float weight = 1.0f) {
        addAndMakeVisible(c);
        cells.push_back(&c);
        weights.push_back(weight);
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel().withAlpha(0.92f));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        g.setColour(gold());
        g.fillRect(juce::Rectangle<float>(12.0f, 8.0f, 2.0f, 11.0f));
        g.setColour(lavender());
        juce::Font tf(juce::FontOptions(11.5f, juce::Font::bold));
        tf = tf.withExtraKerningFactor(0.12f);
        g.setFont(tf);
        const auto tt = title.toUpperCase();
        g.drawText(tt, 22, 6, getWidth() - 34, 14, juce::Justification::left);
        if (sub.isNotEmpty()) {
            juce::GlyphArrangement ga; ga.addLineOfText(tf, tt, 0.0f, 0.0f);
            const int tw = (int) ga.getBoundingBox(0, -1, true).getWidth() + 38;
            g.setColour(textDim());
            g.setFont(juce::FontOptions(11.0f));
            g.drawText(sub, tw, 6, getWidth() - tw - 10, 14, juce::Justification::left);
        }
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 6);
        r.removeFromTop(18);
        float total = 0.0f;
        for (auto w : weights) total += w;
        int x = r.getX();
        for (size_t i = 0; i < cells.size(); ++i) {
            const int cw = (i + 1 == cells.size()) ? r.getRight() - x
                                                   : (int) std::round(r.getWidth() * weights[i] / total);
            cells[i]->setBounds(x, r.getY(), cw, r.getHeight());
            x += cw;
        }
    }
private:
    juce::String title, sub;
    std::vector<juce::Component*> cells;
    std::vector<float> weights;
};

//==============================================================================
class AlignCell : public juce::Component {
public:
    explicit AlignCell(std::function<void()> onClick, const juce::String& title = "AUTO ALIGN") {
        button.setButtonText(title);
        button.onClick = std::move(onClick);
        status.setJustificationType(juce::Justification::topLeft);
        status.setFont(status.getFont().withHeight(11.5f));
        status.setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(button);
        addAndMakeVisible(status);
    }
    void setStatus(const juce::String& s, bool busy) {
        if (status.getText() != s) status.setText(s, juce::dontSendNotification);
        button.setEnabled(!busy);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(4, 0);
        button.setBounds(r.removeFromTop(32));
        r.removeFromTop(4);
        status.setBounds(r);
    }
private:
    juce::TextButton button;
    juce::Label status;
};

//==============================================================================
class ScopeView : public juce::Component {
public:
    explicit ScopeView(psy::Engine& e) : engine(e) {}

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

        const auto& wmImg = emblemImage();
        if (wmImg.isValid()) {
            g.setOpacity(0.10f);
            const float side = juce::jmin(r.getWidth(), r.getHeight()) * 0.9f;
            g.drawImageWithin(wmImg, (int) (r.getCentreX() - side * 0.5f), (int) (r.getCentreY() - side * 0.5f), (int) side, (int) side, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
        constexpr int N = psy::Engine::kScopeN;
        float kick[N], dry[N], out[N], gain[N];
        const int head = engine.scopeHead.load(std::memory_order_acquire);
        for (int i = 0; i < N; ++i) {
            const size_t idx = (size_t) ((head + i) % N);
            kick[i] = engine.scopeKick[idx].load(std::memory_order_relaxed);
            dry[i]  = engine.scopeDry[idx].load(std::memory_order_relaxed);
            out[i]  = engine.scopeOut[idx].load(std::memory_order_relaxed);
            gain[i] = engine.scopeGain[idx].load(std::memory_order_relaxed);
        }

        auto area = r.reduced(12.0f, 26.0f);
        g.setColour(line().withAlpha(0.7f));
        for (int q = 1; q < 4; ++q) {
            const float y = area.getY() + area.getHeight() * (float) q / 4.0f;
            g.drawHorizontalLine((int) y, area.getX(), area.getRight());
        }

        auto plot = [&](const float* v, juce::Colour c, bool fill, bool sqrtScale) {
            juce::Path p;
            p.startNewSubPath(area.getX(), area.getBottom());
            for (int i = 0; i < N; ++i) {
                const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
                float val = juce::jlimit(0.0f, 1.0f, v[i]);
                if (sqrtScale) val = std::sqrt(val);
                p.lineTo(x, area.getBottom() - val * area.getHeight());
            }
            p.lineTo(area.getRight(), area.getBottom());
            p.closeSubPath();
            if (fill) { g.setColour(c.withAlpha(0.30f)); g.fillPath(p); }
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(1.3f));
        };
        plot(kick, violetBright(), true, true);
        plot(dry, lavender().withAlpha(0.55f), false, true);
        plot(out, gold(), true, true);

        juce::Path gl;
        for (int i = 0; i < N; ++i) {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
            const float y = area.getBottom() - juce::jlimit(0.0f, 1.0f, gain[i]) * area.getHeight();
            if (i == 0) gl.startNewSubPath(x, y); else gl.lineTo(x, y);
        }
        g.setColour(goldLight());
        g.strokePath(gl, juce::PathStrokeType(2.0f));

        g.setFont(11.5f);
        float lx = r.getX() + 14.0f;
        auto legend = [&](const juce::String& t, juce::Colour c) {
            g.setColour(c);
            g.fillEllipse(lx, r.getY() + 10.0f, 8.0f, 8.0f);
            const int tw = 80;
            g.setColour(textDim());
            g.drawText(t, (int) lx + 12, (int) r.getY() + 7, tw, 14, juce::Justification::left);
            lx += 12.0f + (float) tw;
        };
        legend("KICK (SC)", violetBright());
        legend("BASS IN", lavender());
        legend("BASS OUT", gold());
        legend("SUB GAIN", goldLight());
    }
private:
    psy::Engine& engine;
};

//==============================================================================
class MeterPanel : public juce::Component {
public:
    void setValues(float subDb, float topDb, float corr, bool corrValid) {
        // fast attack, smooth fall
        dispSub = subDb < dispSub ? subDb : juce::jmin(0.0f, dispSub + 1.2f);
        dispTop = topDb < dispTop ? topDb : juce::jmin(0.0f, dispTop + 1.2f);
        c = corr; cv = corrValid;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel());
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

        g.setColour(gold());
        g.setFont(g.getCurrentFont().withHeight(11.5f).boldened());
        g.drawText("GAIN REDUCTION", 12, 6, getWidth() - 24, 14, juce::Justification::left);

        auto inner = r.reduced(14.0f, 26.0f);
        auto corrArea = inner.removeFromBottom(46.0f);
        inner.removeFromBottom(8.0f);
        auto colSub = inner.removeFromLeft(inner.getWidth() * 0.5f).reduced(10.0f, 0.0f);
        auto colTop = inner.reduced(10.0f, 0.0f);

        auto bar = [&](juce::Rectangle<float> a, float db, const juce::String& name) {
            auto labelArea = a.removeFromBottom(16.0f);
            g.setColour(bg());
            g.fillRoundedRectangle(a, 4.0f);
            const float amt = juce::jlimit(0.0f, 1.0f, -db / 30.0f);
            auto fill = a.withTrimmedTop(a.getHeight() * (1.0f - amt));
            g.setColour(amt > 0.01f ? goldLight() : textDim().withAlpha(0.3f));
            g.fillRoundedRectangle(fill, 4.0f);
            g.setColour(textDim());
            g.setFont(11.5f);
            g.drawText(name + " " + juce::String(db, 1), labelArea.toNearestInt(), juce::Justification::centred);
        };
        bar(colSub, dispSub, "SUB");
        bar(colTop, dispTop, "TOP");

        // phase correlation (kick vs bass sub)
        g.setColour(textDim());
        g.setFont(11.5f);
        g.drawText("KICK / BASS SUB PHASE", corrArea.removeFromTop(14.0f).toNearestInt(), juce::Justification::centredLeft);
        auto cb = corrArea.reduced(0.0f, 4.0f);
        g.setColour(bg());
        g.fillRoundedRectangle(cb, 4.0f);
        const float mid = cb.getCentreX();
        const float v = juce::jlimit(-1.0f, 1.0f, c);
        const float half = cb.getWidth() * 0.5f;
        auto col = !cv ? textDim().withAlpha(0.35f) : (v >= 0.0f ? gold() : violetBright());
        g.setColour(col);
        if (v >= 0.0f) g.fillRect(mid, cb.getY() + 2.0f, half * v, cb.getHeight() - 4.0f);
        else           g.fillRect(mid + half * v, cb.getY() + 2.0f, -half * v, cb.getHeight() - 4.0f);
        g.setColour(textHi());
        g.fillRect(mid - 0.5f, cb.getY(), 1.0f, cb.getHeight());
    }
private:
    float dispSub = 0.0f, dispTop = 0.0f, c = 0.0f;
    bool cv = false;
};

//==============================================================================
// Bottom help bar: shows what the hovered control does (plain words), else the last status.
class HelpBar : public juce::Component {
public:
    void setText(const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(abyss());
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(line());
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);
        g.setColour(gold());
        drawDiamond(g, { 16.0f, r.getCentreY() }, 4.0f);
        g.setColour(lavender());
        g.setFont(juce::FontOptions(12.5f));
        g.drawFittedText(text, getLocalBounds().withTrimmedLeft(30).withTrimmedRight(10).reduced(0, 2),
                         juce::Justification::centredLeft, 2, 1.0f);
    }
private:
    juce::String text;
};

//==============================================================================
// Big A / B switch: A = original (plugin bypassed, latency-matched, no dropout), B = plugin on.
class ABSwitch : public juce::Component {
public:
    // aWhenOn: true when parameter value 1 means "A" (e.g. a Bypass parameter); false when 1 means "B" (e.g. an On parameter)
    ABSwitch(juce::AudioProcessorValueTreeState& s, const juce::String& paramId, bool aWhenOn,
             const juce::String& smallA = "ORIGINAL", const juce::String& smallB = "PLUGIN ON")
        : invert(aWhenOn), textA(smallA), textB(smallB) {
        if (auto* p = s.getParameter(paramId)) {
            att = std::make_unique<juce::ParameterAttachment>(*p, [this](float v) { isA = invert ? (v > 0.5f) : (v < 0.5f); repaint(); });
            att->sendInitialUpdate();
        }
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(abyss());
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line());
        g.drawRoundedRectangle(r, 6.0f, 1.0f);
        auto half = [&](juce::Rectangle<float> a, const juce::String& big, const juce::String& small, bool on) {
            a = a.reduced(3.0f);
            if (on) g.setGradientFill(goldGradient(a)); else g.setColour(panelHi().withAlpha(0.0f));
            g.fillRoundedRectangle(a, 5.0f);
            g.setColour(on ? bg() : textDim());
            g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
            g.drawText(big, a.withTrimmedBottom(a.getHeight() * 0.42f).toNearestInt(), juce::Justification::centred);
            g.setFont(juce::FontOptions(10.5f));
            g.drawText(small, a.withTrimmedTop(a.getHeight() * 0.55f).toNearestInt(), juce::Justification::centred);
        };
        half(r.removeFromLeft(r.getWidth() * 0.5f), "A", textA, isA);
        half(r, "B", textB, !isA);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (!att) return;
        const bool wantA = e.x < getWidth() / 2;
        att->setValueAsCompleteGesture((wantA == invert) ? 1.0f : 0.0f);
    }
    void mouseEnter(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
private:
    bool invert = true, isA = false;
    juce::String textA, textB;
    std::unique_ptr<juce::ParameterAttachment> att;
};

//==============================================================================
// LOOK: zoomed waveform of kick + bass sub around the latest kick. The bass is drawn WITH the
// current polarity / phase / delay, so you can nudge and watch the peaks line up.
class LookView : public juce::Component {
public:
    LookView(psy::Engine& e, juce::AudioProcessorValueTreeState& s) : engine(e), apvts(s) {
        freeze.setButtonText("FREEZE");
        freeze.setClickingTogglesState(true);
        freeze.onClick = [this] { freeze.setButtonText(freeze.getToggleState() ? "FROZEN" : "FREEZE"); lastSnap = 0; };
        addAndMakeVisible(freeze);

        zoom.addItem("20 ms", 1); zoom.addItem("40 ms", 2); zoom.addItem("80 ms", 3); zoom.addItem("160 ms", 4);
        zoom.setSelectedId(2, juce::dontSendNotification);
        zoom.onChange = [this] {
            static const double z[4] = { 20.0, 40.0, 80.0, 160.0 };
            windowMs = z[juce::jlimit(0, 3, zoom.getSelectedId() - 1)];
            findOnset(); dirty = true;
        };
        addAndMakeVisible(zoom);

        auto mk = [this](juce::TextButton& b, const juce::String& t, std::function<void()> f) {
            b.setButtonText(t); b.onClick = std::move(f); addAndMakeVisible(b);
        };
        mk(dlyMinus, "-", [this] { nudge("subDelay", -0.05f); });
        mk(dlyPlus,  "+", [this] { nudge("subDelay", +0.05f); });
        mk(phMinus,  "-", [this] { nudge("phase", -5.0f); });
        mk(phPlus,   "+", [this] { nudge("phase", +5.0f); });
        flip.setButtonText("FLIP POLARITY");
        flip.onClick = [this] {
            if (auto* p = apvts.getParameter("polarity")) {
                p->beginChangeGesture(); p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
            }
        };
        addAndMakeVisible(flip);
    }

    // called from the editor timer (message thread)
    void tick() {
        const auto now = juce::Time::getMillisecondCounter();
        if (!freeze.getToggleState() && now - lastSnap > 500) {
            engine.snapshotCapture(k, b, g);
            lastSnap = now; haveCapture = true;
            findOnset(); dirty = true;
            peakK = 0.f; peakB = 0.f;
            for (auto x : k) peakK = std::max(peakK, std::fabs(x));
            for (auto x : b) peakB = std::max(peakB, std::fabs(x));
            if (onset < 0) repaint();
        }
        if (!haveCapture) return;
        auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
        const float key = v("polarity") * 1000.0f + v("phase") * 3.0f + v("phaseHz") * 0.01f + v("subDelay") * 7.0f
                        + v("lookahead") * 0.37f;
        if (dirty || key != lastKey) {
            lastKey = key; dirty = false;
            const int la = engine.lookaheadSamples(v("lookahead"));
            data = psy::lookRender(k, b, g, onset, la, engine.sampleRate, windowMs, v("polarity") > 0.5f,
                                   v("phase"), v("phaseHz"), v("subDelay"));
            repaint();
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(10, 6);
        auto strip = r.removeFromBottom(28);
        freeze.setBounds(strip.removeFromLeft(78));
        strip.removeFromLeft(6);
        zoom.setBounds(strip.removeFromLeft(78));
        strip.removeFromLeft(14);
        delayLabel = strip.removeFromLeft(80);
        dlyMinus.setBounds(strip.removeFromLeft(30)); strip.removeFromLeft(3);
        dlyPlus.setBounds(strip.removeFromLeft(30));
        strip.removeFromLeft(14);
        phaseLabel = strip.removeFromLeft(78);
        phMinus.setBounds(strip.removeFromLeft(30)); strip.removeFromLeft(3);
        phPlus.setBounds(strip.removeFromLeft(30));
        strip.removeFromLeft(14);
        flip.setBounds(strip.removeFromLeft(juce::jmin(strip.getWidth(), 130)));
    }

    void paint(juce::Graphics& g2) override {
        auto r = getLocalBounds().toFloat();
        g2.setColour(panel());
        g2.fillRoundedRectangle(r, 6.0f);
        g2.setColour(line());
        g2.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        g2.setColour(textDim());
        g2.setFont(juce::FontOptions(11.5f));
        g2.drawText("DELAY", delayLabel, juce::Justification::centredRight);
        g2.drawText("PHASE", phaseLabel, juce::Justification::centredRight);

        auto area = r.reduced(12.0f, 26.0f);
        area.removeFromBottom(32.0f);
        g2.setColour(gold());
        g2.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g2.drawText("LOOK", 14, 6, 100, 14, juce::Justification::left);

        if (!data.valid) {
            g2.setColour(lavender());
            g2.setFont(juce::FontOptions(13.0f));
            g2.drawFittedText(emptyReason(), area.toNearestInt(), juce::Justification::centred, 4);
            return;
        }
        const int n = data.n;
        float peak = 1e-6f;
        for (int i = 0; i < n; ++i)
            peak = std::max({ peak, std::fabs(data.kick[(size_t) i]), std::fabs(data.set[(size_t) i]),
                              std::fabs(data.sum[(size_t) i]), std::fabs(data.orig[(size_t) i]) });
        const float cy = area.getCentreY(), sy = area.getHeight() * 0.46f / peak;

        // time grid
        const double step = windowMs <= 20.0 ? 2.5 : (windowMs <= 40.0 ? 5.0 : (windowMs <= 80.0 ? 10.0 : 20.0));
        g2.setFont(juce::FontOptions(10.5f));
        for (double ms = std::ceil(-4.0 / step) * step; ms < windowMs - 4.0; ms += step) {
            const float x = area.getX() + area.getWidth() * (float) ((ms + 4.0) / windowMs);
            g2.setColour(ms == 0.0 ? violetBright().withAlpha(0.7f) : line().withAlpha(0.7f));
            g2.drawVerticalLine((int) x, area.getY(), area.getBottom());
            g2.setColour(textDim());
            g2.drawText(juce::String(ms, step < 5.0 ? 1 : 0) + " ms", (int) x + 2, (int) area.getBottom() - 14, 56, 12, juce::Justification::left);
        }
        g2.setColour(line());
        g2.drawHorizontalLine((int) cy, area.getX(), area.getRight());

        auto trace = [&](const std::vector<float>& v, juce::Colour c, float th, bool fill) {
            juce::Path p;
            for (int i = 0; i < n; ++i) {
                const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
                const float y = cy - v[(size_t) i] * sy;
                if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
            }
            if (fill) {
                juce::Path f(p); f.lineTo(area.getRight(), cy); f.lineTo(area.getX(), cy); f.closeSubPath();
                g2.setColour(c.withAlpha(0.12f)); g2.fillPath(f);
            }
            g2.setColour(c); g2.strokePath(p, juce::PathStrokeType(th));
        };
        trace(data.orig, lavender().withAlpha(0.40f), 1.0f, false);
        trace(data.sum, textHi(), 2.2f, true);
        trace(data.kick, violetBright(), 1.8f, false);
        trace(data.set, gold(), 2.0f, false);

        // legend + readout
        float lx = area.getX() + 4.0f;
        auto leg = [&](const juce::String& t, juce::Colour c, int w) {
            g2.setColour(c); g2.fillEllipse(lx, r.getY() + 9.0f + 0.0f, 8.0f, 8.0f);
            g2.setColour(textDim()); g2.setFont(juce::FontOptions(11.0f));
            g2.drawText(t, (int) lx + 12, (int) r.getY() + 6, w, 14, juce::Justification::left);
            lx += 14.0f + (float) w;
        };
        lx = r.getRight() - 480.0f;
        leg("KICK", violetBright(), 40); leg("BASS (your settings)", gold(), 120);
        leg("BASS original", lavender().withAlpha(0.6f), 90); leg("SUM", textHi(), 36);

        const bool better = data.sumGainDb > 0.05;
        g2.setColour(better ? gold() : (data.sumGainDb < -0.05 ? violetBright() : textDim()));
        g2.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g2.drawText("SUM vs. no phase fix: " + juce::String(data.sumGainDb, 1) + " dB   |   kick/bass match "
                    + juce::String((int) std::round(data.coherence * 100.0)) + " %",
                    juce::Rectangle<int>((int) area.getX() + 6, (int) area.getY() - 4, 460, 16), juce::Justification::left);
    }

private:
    void findOnset() { onset = haveCapture ? psy::lookFindOnset(k, b, engine.sampleRate, windowMs) : -1; }

    void nudge(const char* id, float delta) {
        if (auto* p = apvts.getParameter(id)) {
            const float cur = p->convertFrom0to1(p->getValue());
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(cur + delta));
            p->endChangeGesture();
        }
    }

    psy::Engine& engine;
    juce::AudioProcessorValueTreeState& apvts;
    juce::TextButton freeze, dlyMinus, dlyPlus, phMinus, phPlus, flip;
    juce::ComboBox zoom;
    juce::Rectangle<int> delayLabel, phaseLabel;
    std::vector<float> k, b, g;
    psy::LookData data;
    double windowMs = 40.0;
    int onset = -1;
    bool haveCapture = false, dirty = true;
    float peakK = 0.f, peakB = 0.f;
    juce::String emptyReason() const {
        if (!haveCapture || peakK < 0.003f)
            return "NO KICK reaches the sidechain.\nPress Play, and check Sidechain > Audio From (the kick track) and Mode = Sidechain.";
        if (peakB < 0.002f)
            return "I hear the kick, but NO BASS in this track.\nPlay the bass together with the kick.";
        return "Kick and bass found, but no clean kick with bass right after it.\nPlay a few kicks with the bass playing on them (not between kicks).";
    }
    float lastKey = -1.0f;
    juce::uint32 lastSnap = 0;
};

} // namespace ui
