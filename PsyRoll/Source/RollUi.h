// PsyRoll UI parts (design only): a row of radio "chips" bound to a choice parameter.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "Brand.h"

namespace ui {

class ChipRow : public juce::Component {
public:
    ChipRow(juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& t,
            std::function<juce::String(int)> hintFor, std::function<void(const juce::String&)> onHint)
        : title(t), hintFn(std::move(hintFor)), hintOut(std::move(onHint)) {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) {
            labels = cp->choices;
            att = std::make_unique<juce::ParameterAttachment>(*cp, [this](float v) { current = (int) std::lround(v); repaint(); });
            att->sendInitialUpdate();
        }
    }
    void paint(juce::Graphics& g) override {
        g.setColour(gold());
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)).withExtraKerningFactor(0.14f));
        g.drawText(title, 2, 0, getWidth(), 14, juce::Justification::left);
        for (int i = 0; i < labels.size(); ++i) {
            auto r = chipRect(i).toFloat();
            const bool on = i == current, hov = i == hover;
            if (on) g.setGradientFill(goldGradient(r)); else g.setColour(hov ? panelHi().brighter(0.15f) : panelHi());
            g.fillRoundedRectangle(r, 5.0f);
            if (!on) { g.setColour(hov ? violetBright() : line()); g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f); }
            g.setColour(on ? bg() : (hov ? textHi() : lavender()));
            g.setFont(juce::FontOptions(12.5f, on ? juce::Font::bold : juce::Font::plain));
            g.drawFittedText(labels[i], r.toNearestInt().reduced(3, 0), juce::Justification::centred, 1, 0.7f);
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
        const int cnt = juce::jmax(1, labels.size()), w = r.getWidth() / cnt;
        return { r.getX() + i * w + 2, r.getY(), w - 4, r.getHeight() };
    }
    int hit(juce::Point<int> p) const {
        for (int i = 0; i < labels.size(); ++i) if (chipRect(i).contains(p)) return i;
        return -1;
    }
    juce::String title; int current = -1, hover = -1;
    juce::StringArray labels;
    std::function<juce::String(int)> hintFn;
    std::function<void(const juce::String&)> hintOut;
    std::unique_ptr<juce::ParameterAttachment> att;
};

} // namespace ui
