// PsyLock UI kit - native JUCE components (no WebView, works on Windows + macOS)
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Brand.h"
#include "BassSynth.h"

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
class BassScope : public juce::Component {
public:
    explicit BassScope(pb::BassEngine& e) : engine(e) {}
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel()); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line()); g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);

        const auto& wmImg = emblemImage();
        if (wmImg.isValid()) {
            g.setOpacity(0.10f);
            const float side = juce::jmin(r.getWidth(), r.getHeight()) * 0.9f;
            g.drawImageWithin(wmImg, (int) (r.getCentreX() - side * 0.5f), (int) (r.getCentreY() - side * 0.5f), (int) side, (int) side, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
        constexpr int N = pb::BassEngine::kScopeN;
        float out[N], gain[N], trig[N];
        const int head = engine.scopeHead.load(std::memory_order_acquire);
        for (int i = 0; i < N; ++i) {
            const size_t idx = (size_t) ((head + i) % N);
            out[i] = engine.scopeOut[idx].load(std::memory_order_relaxed);
            gain[i] = engine.scopeGain[idx].load(std::memory_order_relaxed);
            trig[i] = engine.scopeTrig[idx].load(std::memory_order_relaxed);
        }
        auto area = r.reduced(12.0f, 26.0f);
        g.setColour(line().withAlpha(0.7f));
        for (int q = 1; q < 4; ++q) g.drawHorizontalLine((int) (area.getY() + area.getHeight() * (float) q / 4.0f), area.getX(), area.getRight());

        g.setColour(violetBright().withAlpha(0.8f));
        for (int i = 0; i < N; ++i) if (trig[i] > 0.5f) {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
            g.drawLine(x, area.getY(), x, area.getBottom(), 1.5f);
        }
        juce::Path p; p.startNewSubPath(area.getX(), area.getBottom());
        for (int i = 0; i < N; ++i) {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
            p.lineTo(x, area.getBottom() - juce::jlimit(0.0f, 1.0f, out[i]) * area.getHeight());
        }
        p.lineTo(area.getRight(), area.getBottom()); p.closeSubPath();
        g.setColour(gold().withAlpha(0.30f)); g.fillPath(p);
        g.setColour(gold()); g.strokePath(p, juce::PathStrokeType(1.3f));

        juce::Path gl;
        for (int i = 0; i < N; ++i) {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
            const float y = area.getBottom() - juce::jlimit(0.0f, 1.0f, gain[i]) * area.getHeight();
            if (i == 0) gl.startNewSubPath(x, y); else gl.lineTo(x, y);
        }
        g.setColour(goldLight()); g.strokePath(gl, juce::PathStrokeType(2.0f));

        g.setFont(11.5f);
        float lx = r.getX() + 14.0f;
        auto legend = [&](const juce::String& t, juce::Colour c) {
            g.setColour(c); g.fillEllipse(lx, r.getY() + 10.0f, 8.0f, 8.0f);
            g.setColour(textDim()); g.drawText(t, (int) lx + 12, (int) r.getY() + 7, 90, 14, juce::Justification::left);
            lx += 104.0f;
        };
        legend("KICK", violetBright()); legend("BASS OUT", gold()); legend("SUB GAIN", goldLight());
    }
private:
    pb::BassEngine& engine;
};

class BassMeter : public juce::Component {
public:
    void setValues(float subDb, float midDb) {
        dispSub = subDb < dispSub ? subDb : juce::jmin(0.0f, dispSub + 1.2f);
        dispMid = midDb < dispMid ? midDb : juce::jmin(0.0f, dispMid + 1.2f);
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel()); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line()); g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        g.setColour(gold()); g.setFont(g.getCurrentFont().withHeight(11.5f).boldened());
        g.drawText("KICK DUCKING", 12, 6, getWidth() - 24, 14, juce::Justification::left);
        auto inner = r.reduced(14.0f, 26.0f);
        auto colSub = inner.removeFromLeft(inner.getWidth() * 0.5f).reduced(10.0f, 0.0f);
        auto colMid = inner.reduced(10.0f, 0.0f);
        auto bar = [&](juce::Rectangle<float> a, float db, const juce::String& name) {
            auto labelArea = a.removeFromBottom(16.0f);
            g.setColour(bg()); g.fillRoundedRectangle(a, 4.0f);
            const float amt = juce::jlimit(0.0f, 1.0f, -db / 30.0f);
            g.setColour(amt > 0.01f ? goldLight() : textDim().withAlpha(0.3f));
            g.fillRoundedRectangle(a.withTrimmedTop(a.getHeight() * (1.0f - amt)), 4.0f);
            g.setColour(textDim()); g.setFont(11.5f);
            g.drawText(name + " " + juce::String(db, 1), labelArea.toNearestInt(), juce::Justification::centred);
        };
        bar(colSub, dispSub, "SUB"); bar(colMid, dispMid, "MID");
    }
private:
    float dispSub = 0.0f, dispMid = 0.0f;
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

} // namespace ui
