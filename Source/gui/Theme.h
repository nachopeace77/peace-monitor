// Peace Monitor - Peace Audio inc.
// Visual identity: carbon / graphite surfaces, white & silver text, gold only as detail.
#pragma once

#include <JuceHeader.h>
#include "Lang.h"

namespace theme
{
// ---------------------------------------------------------------- colours
const juce::Colour background   { 0xff09090a };
const juce::Colour backgroundHi { 0xff121214 };
const juce::Colour panel        { 0xff131315 };
const juce::Colour panelHi      { 0xff1b1b1e };
const juce::Colour well         { 0xff0c0c0d };
const juce::Colour border       { 0xff2a2a2e };
const juce::Colour borderHi     { 0xff3b3b41 };
const juce::Colour grid         { 0xff1f1f23 };
const juce::Colour gridHi       { 0xff2c2c31 };
const juce::Colour text         { 0xffeeeef0 };
const juce::Colour silver       { 0xffb4b8bf };
const juce::Colour dim          { 0xff7a7e86 };
const juce::Colour faint        { 0xff4a4d53 };
const juce::Colour gold         { 0xffcaa560 };
const juce::Colour goldLight    { 0xffe9cd8f };
const juce::Colour goldDark     { 0xff7c5f2c };
const juce::Colour alert        { 0xffd25a4e };
const juce::Colour good         { 0xff9fb8a0 };

constexpr int baseWidth = 1280;
constexpr int baseHeight = 720;

// ---------------------------------------------------------------- fonts
/** Embedded typefaces. Owned by the open editor(s) through juce::SharedResourcePointer<Fonts>,
    so they are released when the last plugin window closes. (They must never live in a
    global/static object: releasing system fonts while Windows unloads the plugin DLL can leave
    the host process hanging when it quits.) */
struct Fonts
{
    Fonts()  { instance() = this; }
    ~Fonts() { if (instance() == this) instance() = nullptr; }

    static juce::Typeface::Ptr load (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }

    static Fonts*& instance() noexcept
    {
        static Fonts* current = nullptr;   // plain pointer: nothing to destroy at unload
        return current;
    }

    static const Fonts& get()
    {
        jassert (instance() != nullptr);   // a SharedResourcePointer<Fonts> must be alive
        return *instance();
    }

    juce::Typeface::Ptr light    = load (BinaryData::BarlowLight_ttf, BinaryData::BarlowLight_ttfSize);
    juce::Typeface::Ptr regular  = load (BinaryData::BarlowRegular_ttf, BinaryData::BarlowRegular_ttfSize);
    juce::Typeface::Ptr medium   = load (BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize);
    juce::Typeface::Ptr semibold = load (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
    juce::Typeface::Ptr script   = load (BinaryData::GreatVibesRegular_ttf, BinaryData::GreatVibesRegular_ttfSize);
};

inline juce::Font font (const juce::Typeface::Ptr& tf, float height, float kerning = 0.0f)
{
    return juce::Font (juce::FontOptions (tf).withHeight (height).withKerningFactor (kerning));
}
inline juce::Font light (float h, float k = 0.0f)    { return font (Fonts::get().light, h, k); }
inline juce::Font regular (float h, float k = 0.0f)  { return font (Fonts::get().regular, h, k); }
inline juce::Font medium (float h, float k = 0.0f)   { return font (Fonts::get().medium, h, k); }
inline juce::Font semibold (float h, float k = 0.0f) { return font (Fonts::get().semibold, h, k); }
inline juce::Font script (float h)                   { return font (Fonts::get().script, h); }

inline float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

// ---------------------------------------------------------------- formatting
inline juce::String formatLevel (float v, int decimals = 1, float floor = -99.0f)
{
    if (! std::isfinite (v) || v <= floor) return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")); // em dash
    return juce::String (v, decimals);
}

inline juce::String formatSigned (float v, int decimals = 1)
{
    if (! std::isfinite (v)) return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
    return (v > 0.0f ? "+" : "") + juce::String (v, decimals);
}

inline juce::String formatHz (float hz)
{
    if (hz >= 1000.0f)
    {
        const float k = hz / 1000.0f;
        return (std::abs (k - std::round (k)) < 0.05f ? juce::String (juce::roundToInt (k)) : juce::String (k, 1)) + "k";
    }
    return juce::String (juce::roundToInt (hz));
}

// ---------------------------------------------------------------- drawing helpers
/** Hardware-style panel: brushed graphite gradient, hairline border, soft top highlight. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 7.0f)
{
    juce::ColourGradient grad (panelHi, r.getX(), r.getY(), panel, r.getX(), r.getBottom(), false);
    grad.addColour (0.35, panel.brighter (0.02f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, radius);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r.expanded (0.5f), radius + 0.5f, 1.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);

    // subtle top light
    juce::ColourGradient hl (juce::Colours::white.withAlpha (0.07f), r.getCentreX(), r.getY(),
                             juce::Colours::transparentWhite, r.getRight(), r.getY(), true);
    g.setGradientFill (hl);
    g.fillRect (r.getX() + radius, r.getY() + 1.0f, r.getWidth() - 2.0f * radius, 1.0f);
}

/** Recessed display "well" for graphs. */
inline void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float radius = 4.0f)
{
    g.setColour (well);
    g.fillRoundedRectangle (r, radius);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, radius, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.drawLine (r.getX() + radius, r.getBottom() - 0.5f, r.getRight() - radius, r.getBottom() - 0.5f, 1.0f);
}

inline void drawPanelTitle (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title,
                            juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (text.withAlpha (0.92f));
    g.setFont (medium (15.5f, 0.06f));
    g.drawText (lang::upper (tr (title)), r, j, false);
}

inline void drawSmallCaps (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& s,
                           juce::Colour c = dim, float h = 11.0f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (medium (h, 0.08f));
    g.drawText (lang::upper (tr (s)), r, j, false);
}

/** Minimal geometric "NP" monogram: one continuous monoline where the right stem
    of the N is also the stem of the P. */
inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> box)
{
   #if PEACE_CUSTOM_LOGO
    // Official Peace Audio NP logo (Resources/logo.png)
    // ImageCache keeps it between repaints and is cleared when JUCE shuts down (no static Image).
    const juce::Image logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    if (logo.isValid())
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (logo, box, juce::RectanglePlacement::centred);
        return;
    }
   #endif

    const float s = juce::jmin (box.getWidth(), box.getHeight() * 1.25f);
    const float h = s * 0.8f, w = s;
    auto r = juce::Rectangle<float> (w, h).withCentre (box.getCentre());
    const float t = h * 0.105f;               // stroke thickness
    const float x0 = r.getX() + t * 0.5f, y0 = r.getY() + t * 0.5f;
    const float x1 = x0 + w * 0.40f;           // shared stem
    const float y1 = r.getBottom() - t * 0.5f;
    const float bowlH = (y1 - y0) * 0.56f;
    const float bowlW = w * 0.40f;

    juce::Path n;
    n.startNewSubPath (x0, y1);
    n.lineTo (x0, y0);
    n.lineTo (x1, y1);
    n.lineTo (x1, y0);

    juce::Path p;
    p.startNewSubPath (x1, y0);
    p.lineTo (x1 + bowlW - bowlH * 0.5f, y0);
    p.addCentredArc (x1 + bowlW - bowlH * 0.5f, y0 + bowlH * 0.5f, bowlH * 0.5f, bowlH * 0.5f, 0.0f,
                     0.0f, juce::MathConstants<float>::pi, false);
    p.lineTo (x1, y0 + bowlH);

    const juce::PathStrokeType stroke (t, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);

    juce::ColourGradient metal (juce::Colour (0xfff4f4f6), r.getX(), r.getY(), juce::Colour (0xff7d8189), r.getRight(), r.getBottom(), false);
    metal.addColour (0.45, juce::Colour (0xffc9ccd2));
    metal.addColour (0.62, juce::Colour (0xff9a9ea6));
    g.setGradientFill (metal);
    g.strokePath (n, stroke);

    juce::ColourGradient goldGrad (goldLight, r.getX(), r.getY(), goldDark, r.getRight(), r.getBottom(), false);
    goldGrad.addColour (0.5, gold);
    g.setGradientFill (goldGrad);
    g.strokePath (p, stroke);
}
} // namespace theme
