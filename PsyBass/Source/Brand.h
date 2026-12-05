// SHAMAN APE brand kit (shared by every plugin). Purple + gold, taken from the SHAMAN APE logo.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace ui {

// ---- palette -------------------------------------------------------------------------------------------------
inline juce::Colour bg()           { return juce::Colour(0xff09050f); }   // Void
inline juce::Colour abyss()        { return juce::Colour(0xff10081f); }   // Abyss (window gradient end)
inline juce::Colour panel()        { return juce::Colour(0xff170b2b); }   // Panel
inline juce::Colour panelHi()      { return juce::Colour(0xff231340); }   // Panel raised
inline juce::Colour line()         { return juce::Colour(0xff35205f); }   // Hairline
inline juce::Colour violet()       { return juce::Colour(0xff8a3fe0); }   // Shaman Violet (brand)
inline juce::Colour violetBright() { return juce::Colour(0xffb07cff); }   // Violet for graphics on dark
inline juce::Colour lavender()     { return juce::Colour(0xffd9c4ff); }   // Lavender (secondary text, input signals)
inline juce::Colour gold()         { return juce::Colour(0xffffc83d); }   // Ape Gold (primary accent)
inline juce::Colour goldLight()    { return juce::Colour(0xffffe58a); }   // Gold highlight
inline juce::Colour goldDeep()     { return juce::Colour(0xffd89a12); }   // Gold shade
inline juce::Colour textHi()       { return juce::Colour(0xfff5f0ff); }
inline juce::Colour textDim()      { return juce::Colour(0xff9c8bc0); }

inline juce::ColourGradient goldGradient(juce::Rectangle<float> r) {
    // nearly flat gold (a whisper of gradient): looks like metal, not like candy
    return juce::ColourGradient(gold().brighter(0.06f), r.getX(), r.getY(), gold().darker(0.10f), r.getX(), r.getBottom(), false);
}

// ---- artwork -------------------------------------------------------------------------------------------------
inline const juce::Image& emblemImage() {
    static juce::Image img = juce::ImageCache::getFromMemory(BinaryData::emblem_png, BinaryData::emblem_pngSize);
    return img;
}
inline const juce::Image& logoImage() {
    static juce::Image img = juce::ImageCache::getFromMemory(BinaryData::logo_png, BinaryData::logo_pngSize);
    return img;
}

inline void drawDiamond(juce::Graphics& g, juce::Point<float> c, float r) {
    juce::Path p;
    p.startNewSubPath(c.x, c.y - r); p.lineTo(c.x + r * 0.75f, c.y); p.lineTo(c.x, c.y + r); p.lineTo(c.x - r * 0.75f, c.y);
    p.closeSubPath();
    g.fillPath(p);
}

// Window background: void to abyss with a soft violet glow behind the header, like the logo's halo.
inline void paintBackground(juce::Graphics& g, juce::Rectangle<int> r) {
    auto f = r.toFloat();
    g.setGradientFill(juce::ColourGradient(bg(), 0.0f, f.getY(), abyss(), 0.0f, f.getBottom(), false));
    g.fillRect(f);
    g.setGradientFill(juce::ColourGradient(violet().withAlpha(0.10f), f.getX() + 60.0f, f.getY() + 24.0f,
                                           juce::Colours::transparentBlack, f.getX() + 60.0f, f.getY() + 200.0f, true));
    g.fillRect(f.withHeight(240.0f));
}

// Header: emblem, SHAMAN APE (spaced gold), product name. Returns the emblem rectangle (clickable for About).
inline juce::Rectangle<int> paintHeader(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& product) {
    auto emb = juce::Rectangle<int>(area.getX(), area.getY() + 2, 50, 50);
    const auto& img = emblemImage();
    if (img.isValid()) g.drawImageWithin(img, emb.getX(), emb.getY(), emb.getWidth(), emb.getHeight(), juce::RectanglePlacement::centred);
    const int tx = emb.getRight() + 10;
    g.setColour(gold());
    g.setFont(juce::Font(10.5f, juce::Font::bold).withExtraKerningFactor(0.34f));
    g.drawText("SHAMAN APE", tx, area.getY() + 6, 220, 14, juce::Justification::left);
    g.setColour(textHi());
    g.setFont(juce::Font(24.0f, juce::Font::plain).withExtraKerningFactor(0.10f));
    g.drawText(product.toUpperCase(), tx, area.getY() + 20, 320, 30, juce::Justification::left);
    return emb;
}

// Full-logo "About" overlay. Click anywhere to close.
class AboutOverlay : public juce::Component {
public:
    AboutOverlay(juce::String productName, juce::String versionText) : product(std::move(productName)), version(std::move(versionText)) {
        setInterceptsMouseClicks(true, false);
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(bg().withAlpha(0.95f));
        auto area = getLocalBounds().reduced(24);
        auto text = area.removeFromBottom(54);
        const auto& logo = logoImage();
        if (logo.isValid()) g.drawImageWithin(logo, area.getX(), area.getY(), area.getWidth(), area.getHeight(), juce::RectanglePlacement::centred);
        g.setGradientFill(goldGradient(text.toFloat()));
        g.setFont(juce::Font(15.0f, juce::Font::bold).withExtraKerningFactor(0.2f));
        g.drawText(product + "  " + version, text.removeFromTop(26), juce::Justification::centred);
        g.setColour(textDim());
        g.setFont(12.0f);
        g.drawText("Psychedelic audio tools by SHAMAN APE. Click to close.", text, juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent&) override { setVisible(false); }
private:
    juce::String product, version;
};

} // namespace ui
