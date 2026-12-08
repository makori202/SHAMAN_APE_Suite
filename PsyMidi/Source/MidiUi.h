// PsyMidi specific UI parts: chip rows, pattern view, A/B switch, drag-out button
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Brand.h"
#include "PluginProcessor.h"

namespace ui {

// A row of radio "chips" bound to a choice parameter (shows only the choices from..to-1).
class ChipRow : public juce::Component {
public:
    ChipRow(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& t, int fromIdx, int toIdx,
            std::function<juce::String(int)> hintFor, std::function<void(const juce::String&)> onHint)
        : title(t), from(fromIdx), to(toIdx), hintFn(std::move(hintFor)), hintOut(std::move(onHint)) {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) {
            labels = cp->choices;
            if (to <= 0 || to > labels.size()) to = labels.size();
            att = std::make_unique<juce::ParameterAttachment>(*cp, [this](float v) { current = (int) std::lround(v); repaint(); });
            att->sendInitialUpdate();
        }
    }
    void paint(juce::Graphics& g) override {
        g.setColour(gold());
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)).withExtraKerningFactor(0.14f));
        g.drawText(title, 2, 0, getWidth(), 14, juce::Justification::left);
        const int cnt = to - from;
        if (cnt <= 0) return;
        for (int i = 0; i < cnt; ++i) {
            auto r = chipRect(i).toFloat();
            const bool on = (from + i) == current, hov = (from + i) == hover;
            if (on) g.setGradientFill(goldGradient(r)); else g.setColour(hov ? panelHi().brighter(0.15f) : panelHi());
            g.fillRoundedRectangle(r, 5.0f);
            if (!on) { g.setColour(hov ? violetBright() : line()); g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f); }
            g.setColour(on ? bg() : (hov ? textHi() : lavender()));
            g.setFont(juce::FontOptions(12.5f, on ? juce::Font::bold : juce::Font::plain));
            g.drawFittedText(labels[from + i], r.toNearestInt().reduced(3, 0), juce::Justification::centred, 1, 0.7f);
        }
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int h = hit(e.getPosition());
        if (h != hover) { hover = h; repaint(); if (hintOut && h >= 0) hintOut(hintFn(h)); }
    }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); if (hintOut) hintOut({}); }
    void mouseDown(const juce::MouseEvent& e) override {
        const int h = hit(e.getPosition());
        if (h >= 0 && att) att->setValueAsCompleteGesture((float) h);
    }
private:
    juce::Rectangle<int> chipRect(int i) const {
        auto r = getLocalBounds().withTrimmedTop(16);
        const int cnt = to - from, w = r.getWidth() / cnt;
        return { r.getX() + i * w + 2, r.getY(), w - 4, r.getHeight() };
    }
    int hit(juce::Point<int> p) const {
        for (int i = 0; i < to - from; ++i) if (chipRect(i).contains(p)) return from + i;
        return -1;
    }
    juce::String title; int from, to, current = -1, hover = -1;
    juce::StringArray labels;
    std::function<juce::String(int)> hintFn;
    std::function<void(const juce::String&)> hintOut;
    std::unique_ptr<juce::ParameterAttachment> att;
};

//==============================================================================
class PianoRoll : public juce::Component, private juce::Timer {
public:
    explicit PianoRoll(PsyMidiProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(abyss()); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line()); g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        auto pat = proc.getPattern();
        auto area = r.reduced(8.0f, 8.0f); area.removeFromLeft(34.0f);
        if (pat == nullptr || pat->pat.notes.empty()) { g.setColour(textDim()); g.drawText("empty pattern - raise Density", getLocalBounds(), juce::Justification::centred); return; }
        int lo = 127, hi = 0;
        for (auto& n : pat->pat.notes) { lo = std::min(lo, n.pitch); hi = std::max(hi, n.pitch); }
        lo -= 1; hi += 1; if (hi - lo < 12) { const int c = (hi + lo) / 2; lo = c - 6; hi = c + 6; }
        const float rowH = area.getHeight() / (float) (hi - lo + 1);
        const float total = (float) pat->pat.lengthTicks();
        // lanes + piano strip
        for (int p = lo; p <= hi; ++p) {
            const float y = area.getBottom() - (float) (p - lo + 1) * rowH;
            const int pc = p % 12; const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            g.setColour(black ? panel().withAlpha(0.65f) : panelHi().withAlpha(0.25f));
            g.fillRect(area.getX(), y, area.getWidth(), rowH);
            g.setColour(black ? panel() : lavender().withAlpha(0.85f));
            g.fillRect(r.getX() + 8.0f, y, 30.0f, rowH - 0.5f);
            if (pc == 0 && rowH > 5.0f) { g.setColour(bg()); g.setFont(9.0f); g.drawText("C" + juce::String(p / 12 - 1), (int) r.getX() + 12, (int) y, 26, (int) rowH + 1, juce::Justification::centredLeft); }
        }
        // beat / bar lines
        for (int t = 0; t <= pat->pat.lengthTicks(); t += pm::kPPQ) {
            const float x = area.getX() + area.getWidth() * (float) t / total;
            const bool bar = (t % (4 * pm::kPPQ)) == 0;
            g.setColour(bar ? violetBright().withAlpha(0.7f) : line().withAlpha(0.9f));
            g.drawVerticalLine((int) x, area.getY(), area.getBottom());
        }
        for (auto& n : pat->pat.notes) {
            const float x = area.getX() + area.getWidth() * (float) n.tick / total;
            const float w = std::max(2.5f, area.getWidth() * (float) n.len / total - 1.0f);
            const float y = area.getBottom() - (float) (n.pitch - lo + 1) * rowH;
            auto nr = juce::Rectangle<float>(x, y + 0.5f, w, std::max(2.0f, rowH - 1.0f));
            g.setColour(gold().withAlpha(0.35f + 0.65f * (float) n.vel / 127.0f));
            g.fillRoundedRectangle(nr, 2.0f);
            if (n.slide) { g.setColour(goldLight()); g.drawRoundedRectangle(nr, 2.0f, 1.0f); }
        }
        if (proc.uiPlaying.load()) {
            const float x = area.getX() + area.getWidth() * (float) (proc.uiPpq.load() * pm::kPPQ) / total;
            g.setColour(goldLight()); g.drawVerticalLine((int) x, area.getY(), area.getBottom());
        }
        g.setColour(textDim()); g.setFont(11.0f);
        g.drawText(juce::String((int) pat->pat.notes.size()) + " notes  |  " + juce::String(pat->pat.bars) + (pat->pat.bars == 1 ? " bar" : " bars")
                   + "  |  brighter = louder", getLocalBounds().reduced(14, 10), juce::Justification::topRight);
    }
private:
    void timerCallback() override {
        auto p = proc.getPattern();
        const bool playing = proc.uiPlaying.load();
        if (p != last || playing || wasPlaying) { last = p; wasPlaying = playing; repaint(); }
    }
    PsyMidiProcessor& proc;
    std::shared_ptr<const GenPattern> last; bool wasPlaying = false;
};

//==============================================================================
class SlotSwitch : public juce::Component {
public:
    SlotSwitch(std::function<int()> get, std::function<void(int)> set) : getSlot(std::move(get)), setSlot(std::move(set)) {}
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(abyss()); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(line()); g.drawRoundedRectangle(r, 6.0f, 1.0f);
        const int cur = getSlot();
        for (int i = 0; i < 2; ++i) {
            auto a = (i == 0 ? r.removeFromLeft(r.getWidth() * 0.5f) : r).reduced(3.0f);
            if (cur == i) g.setGradientFill(goldGradient(a)); else g.setColour(juce::Colours::transparentBlack);
            g.fillRoundedRectangle(a, 5.0f);
            g.setColour(cur == i ? bg() : textDim());
            g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
            g.drawText(i == 0 ? "A" : "B", a.toNearestInt(), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { setSlot(e.x < getWidth() / 2 ? 0 : 1); repaint(); }
    void mouseEnter(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
private:
    std::function<int()> getSlot; std::function<void(int)> setSlot;
};

class LockBar : public juce::Component {
public:
    LockBar(PsyMidiProcessor& p) : proc(p) {}
    void paint(juce::Graphics& g) override {
        const int bars = proc.currentParams().bars, mask = getMask();
        g.setColour(textDim()); g.setFont(juce::FontOptions(10.5f));
        auto all = getLocalBounds().toFloat();
        const float w = all.getWidth() / (float) bars;
        for (int b = 0; b < bars; ++b) {
            auto c = juce::Rectangle<float>(all.getX() + w * (float) b, all.getY(), w, all.getHeight()).reduced(2.0f, 2.0f);
            const bool lk = (mask >> b) & 1;
            if (lk) { g.setGradientFill(goldGradient(c)); g.fillRoundedRectangle(c, 4.0f); } else { g.setColour(abyss()); g.fillRoundedRectangle(c, 4.0f); g.setColour(line()); g.drawRoundedRectangle(c, 4.0f, 1.0f); }
            g.setColour(lk ? bg() : textDim());
            g.drawText(juce::String(lk ? "BAR " : "bar ") + juce::String(b + 1) + (lk ? "  LOCKED" : "  click to lock"), c.toNearestInt(), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int bars = proc.currentParams().bars; const int b = juce::jlimit(0, bars - 1, e.x * bars / juce::jmax(1, getWidth()));
        if (auto* prm = proc.apvts.getParameter("lockMask")) prm->setValueNotifyingHost(prm->convertTo0to1((float) (getMask() ^ (1 << b))));
        repaint();
    }
    void mouseEnter(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
private:
    int getMask() const { return (int) proc.apvts.getRawParameterValue("lockMask")->load(); }
    PsyMidiProcessor& proc;
};

class DragButton : public juce::Component {
public:
    explicit DragButton(PsyMidiProcessor& p) : proc(p) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setGradientFill(goldGradient(r)); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(bg());
        g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
        g.drawText("DRAG MIDI", r.withTrimmedBottom(r.getHeight() * 0.38f).toNearestInt(), juce::Justification::centred);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText("drag onto an Ableton MIDI track", r.withTrimmedTop(r.getHeight() * 0.58f).toNearestInt(), juce::Justification::centred);
    }
    // The file is written the moment the mouse goes down, so it already exists when the drag begins.
    // It is never deleted behind the host's back (Ableton reads it after the drop).
    void mouseDown(const juce::MouseEvent&) override {
        busy = false; ready = false;
        auto f = proc.tempMidiFile();   // local temp folder: Documents may sit in OneDrive, which can stall Live's file read
        if (proc.writeMidi(f)) { dragPath = f.getFullPathName(); ready = true; }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (busy || !ready || e.getDistanceFromDragStart() < 4) return;
        busy = true;
        const juce::String path = dragPath;
        juce::Component::SafePointer<DragButton> self(this);
        juce::DragAndDropContainer::performExternalDragDropOfFiles(juce::StringArray { path }, false, this, [self] { if (self != nullptr) self->busy = false; });
    }
    void mouseUp(const juce::MouseEvent&) override { busy = false; }
private:
    PsyMidiProcessor& proc; bool busy = false, ready = false; juce::String dragPath;
};

} // namespace ui
