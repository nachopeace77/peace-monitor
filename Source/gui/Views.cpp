// Peace Monitor - Peace Audio inc.
#include "Views.h"
#include "../References.h"

using namespace theme;

namespace
{
    float lerp (float a, float b, float t) { return a + (b - a) * t; }

    juce::String rangeText (float lo, float hi)
    {
        auto fmt = [] (float f, bool unit)
        {
            if (f >= 1000.0f)
            {
                const float k = f / 1000.0f;
                auto s = std::abs (k - std::round (k)) < 0.05f ? juce::String (juce::roundToInt (k)) : juce::String (k, 1);
                return s + (unit ? " kHz" : "");
            }
            return juce::String (juce::roundToInt (f)) + (unit ? " Hz" : "");
        };
        const juce::String dash (juce::CharPointer_UTF8 (" \xe2\x80\x93 "));
        if (hi < 1000.0f)  return fmt (lo, false) + dash + fmt (hi, true);
        if (lo >= 1000.0f) return fmt (lo, false) + dash + fmt (hi, true);
        return fmt (lo, true) + dash + fmt (hi, true);
    }

    std::array<float, 5> bandEdges (const juce::AudioProcessorValueTreeState& st)
    {
        std::array<float, 3> x { st.getRawParameterValue (ParamIDs::xover1)->load(),
                                 st.getRawParameterValue (ParamIDs::xover2)->load(),
                                 st.getRawParameterValue (ParamIDs::xover3)->load() };
        std::sort (x.begin(), x.end());
        return { 20.0f, x[0], x[1], x[2], 20000.0f };
    }

    /** Live long-term level at f: 1/2 octave, +4.5 dB/oct tilt around 1 kHz (not normalised). */
    float rawTonal (AnalysisHub& hub, float f)
    {
        return AnalysisHub::bandLevelDb (hub.getLongTermPower(), hub.getSampleRate(), f, 0.5)
               + 4.5f * std::log2 (f / 1000.0f);
    }

    /** Average of the tilted curve over 200 Hz - 5 kHz, used as 0 dB reference. */
    float tonalReference (AnalysisHub& hub)
    {
        float sum = 0.0f;
        constexpr int n = 24;
        for (int i = 0; i < n; ++i)
            sum += rawTonal (hub, 200.0f * std::pow (25.0f, (float) i / (float) (n - 1)));
        return sum / (float) n;
    }

    void drawDashedVLine (juce::Graphics& g, float x, float y0, float y1, juce::Colour c)
    {
        g.setColour (c);
        for (float y = y0; y < y1; y += 6.0f)
            g.fillRect (x - 0.5f, y, 1.0f, juce::jmin (3.0f, y1 - y));
    }

    juce::String noteName (float f)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int midi = juce::roundToInt (69.0f + 12.0f * std::log2 (f / 440.0f));
        if (midi < 0 || midi > 135) return {};
        return juce::String (names[midi % 12]) + juce::String (midi / 12 - 1);
    }
}

//==============================================================================
namespace viewhelpers
{
float tonalTargetAt (int genre, float f, float* toleranceOut)
{
    const auto& g = pm::kGenres[(size_t) juce::jlimit (0, (int) pm::kGenres.size() - 1, genre)];
    const auto& fr = pm::kTonalFreqs;
    const float lf = std::log2 (juce::jlimit (fr.front(), fr.back(), f));
    for (size_t i = 0; i + 1 < fr.size(); ++i)
    {
        const float a = std::log2 (fr[i]), b = std::log2 (fr[i + 1]);
        if (lf <= b)
        {
            const float t = (lf - a) / (b - a);
            // smoothstep between points for a natural curve
            const float s = t * t * (3.0f - 2.0f * t);
            if (toleranceOut) *toleranceOut = lerp (pm::kTonalTolerance[i], pm::kTonalTolerance[i + 1], s);
            return lerp (g.curve[i], g.curve[i + 1], s);
        }
    }
    if (toleranceOut) *toleranceOut = pm::kTonalTolerance.back();
    return g.curve.back();
}

juce::String bandName (int b)
{
    static const char* n[] = { "LOW", "LOW MID", "HIGH MID", "HIGH" };
    return tr (n[juce::jlimit (0, 3, b)]);
}

// Physical-pixel grid of the component being painted (set by PixelGridScope), so 1 px LEDs stay
// 1 px sharp even when the window is scaled.
static struct { float ox = 0.0f, oy = 0.0f, s = 1.0f; bool set = false; } pixelGrid;

PixelGridScope::PixelGridScope (const juce::Component& c)
{
    const float S = juce::jmax (0.25f, juce::Component::getApproximateScaleFactorForComponent (&c));
    auto* top = c.getTopLevelComponent();
    const auto o  = top != nullptr ? top->getLocalPoint (&c, juce::Point<float>()) : juce::Point<float>();
    const auto o1 = top != nullptr ? top->getLocalPoint (&c, juce::Point<float> (1.0f, 1.0f)) : juce::Point<float> (1.0f, 1.0f);
    const float local = juce::jmax (0.01f, o1.x - o.x);
    const float disp = S / local;                       // desktop / display scale
    pixelGrid.ox = o.x * disp; pixelGrid.oy = o.y * disp; pixelGrid.s = S; pixelGrid.set = true;
}
PixelGridScope::~PixelGridScope() { pixelGrid.set = false; }

float ledTrackX (juce::Rectangle<float> r, float t)
{
    return r.getCentreX() + juce::jlimit (-1.0f, 1.0f, t) * (r.getWidth() * 0.5f - 4.0f);
}

// LED track copied from bx_meter, measured on screen in native pixels: 1 px light-grey frame,
// 1 px LEDs (brightest a third of the way down = round look), up to 17 LEDs on each side of a
// marked centre slot (never closer than 5 px), and a lit marker (4 px hot core + fading coloured
// edges, ~10 px like bx_meter) that always stays inside the frame.
int centreStyle = 2;
static void drawLedTrack (juce::Graphics& g, juce::Rectangle<float> r, float t, juce::Colour marker, float heightPx = 15.0f, bool filledCentre = false)
{
    const float S  = pixelGrid.set ? pixelGrid.s : juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float ox = pixelGrid.set ? pixelGrid.ox : 0.0f, oy = pixelGrid.set ? pixelGrid.oy : 0.0f;
    const float px = 1.0f / S;
    auto sx = [=] (float v) { return (std::round (ox + v * S) - ox) / S; };
    auto sy = [=] (float v) { return (std::round (oy + v * S) - oy) / S; };

    const float h = heightPx * px;
    const float x0 = sx (r.getX()), x1 = sx (r.getRight());
    const float y0f = sy (r.getCentreY() - h * 0.5f);
    auto fr = juce::Rectangle<float>::leftTopRightBottom (x0, y0f, x1, y0f + h);
    g.setColour (juce::Colour (0xff030304));
    g.fillRect (fr);
    g.setColour (juce::Colour (0xff5a5a5f));                               // frame, like bx_meter
    g.fillRect (fr.getX(), fr.getY(), fr.getWidth(), px);
    g.fillRect (fr.getX(), fr.getBottom() - px, fr.getWidth(), px);
    g.fillRect (fr.getX(), fr.getY(), px, fr.getHeight());
    g.fillRect (fr.getRight() - px, fr.getY(), px, fr.getHeight());

    const float y0 = fr.getY() + px, ledH = h - 2.0f * px;
    const float c  = sx (fr.getCentreX());
    const float half = (fr.getWidth() * 0.5f) - 3.0f * px;
    const int   gaps = juce::jlimit (1, 16, (int) std::floor ((half - 9.0f * px) / (5.0f * px)));
    const float pitch = (half - 9.0f * px) / (float) gaps;                  // each LED snapped to a pixel
    juce::ColourGradient led (juce::Colour (0xff646469), 0, y0, juce::Colour (0xff606065), 0, y0 + ledH, false);
    led.addColour (0.25, juce::Colour (0xff939398));
    led.addColour (0.33, juce::Colour (0xffa6a6ab));
    led.addColour (0.60, juce::Colour (0xff737378));
    led.addColour (0.72, juce::Colour (0xff5b5b60));
    led.addColour (0.88, juce::Colour (0xff66666b));
    g.setGradientFill (led);
    for (int k = 0; k <= gaps; ++k)
    {
        const float dx = 8.0f * px + pitch * (float) k;
        g.fillRect (sx (c - dx), y0, px, ledH);
        g.fillRect (sx (c + dx) - px, y0, px, ledH);
    }
    // centre slot: two LEDs 5 px apart, faint fill, brighter frame above and below
    g.fillRect (c - 3.0f * px, y0, px, ledH);
    g.fillRect (c + 2.0f * px, y0, px, ledH);
    if (filledCentre)
    {
        // filled centre slot (correlation): marks where 0 is
        const auto slot = juce::Rectangle<float> (c - 2.0f * px, y0, 4.0f * px, ledH);
        switch (centreStyle)
        {
            case 0:  g.setColour (juce::Colour (0xff3a3a3f)); g.fillRect (slot); break;                       // A: dark grey
            case 1:  g.setColour (juce::Colour (0xff5c5c62)); g.fillRect (slot); break;                       // B: medium grey
            case 2:                                                                                           // C: grey cylinder like the LEDs
            {
                juce::ColourGradient cg (juce::Colour (0xff55555b), 0, y0, juce::Colour (0xff3c3c41), 0, y0 + ledH, false);
                cg.addColour (0.30, juce::Colour (0xff8e8e94));
                cg.addColour (0.70, juce::Colour (0xff4a4a50));
                g.setGradientFill (cg); g.fillRect (slot); break;
            }
            default: g.setColour (juce::Colour (0xff8a8a90)); g.fillRect (slot); break;                       // D: light silver
        }
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (c - 2.0f * px, y0, 4.0f * px, ledH);
    }
    g.setColour (juce::Colour (0xff9a9a9f));
    g.fillRect (c - 4.0f * px, fr.getY(), 8.0f * px, px);
    g.fillRect (c - 4.0f * px, fr.getBottom() - px, 8.0f * px, px);

    // lit marker, measured on bx_meter: 4 px hot pastel core, then 1 px saturated, 1 px half, 1 px faint
    const float span = 8.0f * px + pitch * (float) gaps;
    const float xv = juce::jlimit (fr.getX() + 6.0f * px, fr.getRight() - 6.0f * px,
                                   sx (c + juce::jlimit (-1.0f, 1.0f, t) * span));
    auto lit = [&] (float x, float w, juce::Colour col)
    {
        juce::ColourGradient vg (col.brighter (0.15f), 0, y0, col.darker (0.08f), 0, y0 + ledH, false);
        vg.addColour (0.30, col.brighter (0.4f));
        g.setGradientFill (vg);
        g.fillRect (x, y0, w, ledH);
    };
    const auto core = marker.interpolatedWith (juce::Colours::white, 0.62f);
    lit (xv - 5.0f * px, px, marker.withMultipliedBrightness (0.35f));
    lit (xv + 4.0f * px, px, marker.withMultipliedBrightness (0.35f));
    lit (xv - 4.0f * px, px, marker.withMultipliedBrightness (0.65f));
    lit (xv + 3.0f * px, px, marker.withMultipliedBrightness (0.65f));
    lit (xv - 3.0f * px, px, marker);
    lit (xv + 2.0f * px, px, marker);
    lit (xv - 2.0f * px, 4.0f * px, core);                                   // hot centre
}

void drawCorrelationBar (juce::Graphics& g, juce::Rectangle<float> r, float value, float minValue, float alertThreshold, bool goldFill, float trackHeight)
{
    juce::ignoreUnused (alertThreshold, goldFill);
    // bright gold on the in-phase side, bright red once it crosses to the out-of-phase side
    const juce::Colour marker = value < 0.0f ? juce::Colour (0xffff2236) : juce::Colour (0xffffc23a);   // bright red like bx_meter
    drawLedTrack (g, r, value, marker, trackHeight, true);

    if (minValue < 0.999f)   // minimum (since reset), only where a caller asks for it
    {
        const float xm = r.getCentreX() + juce::jlimit (-1.0f, 1.0f, minValue) * (r.getWidth() * 0.5f - 6.0f);
        juce::Path tri;
        tri.addTriangle (xm - 3.5f, r.getBottom() + 5.0f, xm + 3.5f, r.getBottom() + 5.0f, xm, r.getBottom() + 0.5f);
        g.setColour (minValue < 0.0f ? juce::Colour (0xffff4d42) : gold);
        g.fillPath (tri);
    }
}

void drawBalanceBar (juce::Graphics& g, juce::Rectangle<float> area, float balanceDb, bool endLetters)
{
    // "L" and "R" at the ends, like a classic balance meter (the big RMS view labels it above instead)
    if (endLetters)
    {
        g.setFont (medium (11.0f, 0.05f));
        g.setColour (dim);
        g.drawText ("L", area.removeFromLeft (12.0f), juce::Justification::centredLeft, false);
        g.drawText ("R", area.removeFromRight (12.0f), juce::Justification::centredRight, false);
    }
    auto r = area.reduced (endLetters ? 2.0f : 0.0f, 0.0f);
    // positive = left louder -> marker to the left; bright green while centred, bright gold off-centre
    const bool centred = std::abs (balanceDb) <= 0.5f;
    drawLedTrack (g, r, -balanceDb / 12.0f, centred ? juce::Colour (0xff3cf06a) : juce::Colour (0xffffc94a));
}
} // namespace viewhelpers

//==============================================================================
//  LEVEL METER PANEL
//==============================================================================
void LevelMeterPanel::drawBar (juce::Graphics& g, juce::Rectangle<float> r, float level, float hold, float accentFrom,
                               bool silverOnly, juce::Colour accent)
{
    auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (scaleBottom, scaleTop, db), scaleTop, scaleBottom, r.getY(), r.getBottom()); };

    g.setColour (well);
    g.fillRect (r.expanded (2.0f, 2.0f));

    const float segH = 3.0f, pitch = 4.5f;
    for (float y = r.getBottom() - segH; y >= r.getY() - 0.1f; y -= pitch)
    {
        const float db = juce::jmap (y + segH * 0.5f, r.getY(), r.getBottom(), scaleTop, scaleBottom);
        const bool lit = db <= level;
        juce::Colour c;
        if (! lit)
            c = juce::Colour (0xff1b1b1e);
        else if (db > accentFrom)
            c = accent;
        else
        {
            const float t = (db - scaleBottom) / (scaleTop - scaleBottom);
            c = silverOnly ? juce::Colour (0xff5d6067).interpolatedWith (juce::Colour (0xfff2f2f4), t)
                           : juce::Colour (0xff6b6e75).interpolatedWith (juce::Colour (0xffe6e6e9), t);
        }
        g.setColour (c);
        g.fillRect (r.getX(), y, r.getWidth(), segH);
    }

    if (hold > scaleBottom)
    {
        g.setColour (hold > accentFrom ? accent : text);
        g.fillRect (r.getX() - 1.0f, dbToY (hold) - 1.0f, r.getWidth() + 2.0f, 2.0f);
    }
}

void LevelMeterPanel::drawPeakStrip (juce::Graphics& g, juce::Rectangle<float> r, float level, float hold)
{
    // bx_meter colours: white low, turning orange towards -6 dB and orange up to the top,
    // red only in the last dB before 0 dBFS
    auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (scaleBottom, scaleTop, db), scaleTop, scaleBottom, r.getY(), r.getBottom()); };
    const juce::Colour white (0xffd9d9dc), orange (0xffeb9a2e), red (0xffe8433a);
    auto colourFor = [&] (float db)
    {
        if (db > -1.0f)  return red;
        if (db > -6.0f)  return orange;
        if (db > -12.0f) return white.interpolatedWith (orange, (db + 12.0f) / 6.0f);
        return white;
    };
    g.setColour (juce::Colour (0xff101012));
    g.fillRect (r.expanded (1.0f, 2.0f));
    const float segH = 3.0f, pitch = 4.5f;
    for (float y = r.getBottom() - segH; y >= r.getY() - 0.1f; y -= pitch)
    {
        const float db = juce::jmap (y + segH * 0.5f, r.getY(), r.getBottom(), scaleTop, scaleBottom);
        g.setColour (db <= level ? colourFor (db) : juce::Colour (0xff1b1b1e));
        g.fillRect (r.getX(), y, r.getWidth(), segH);
    }
    if (hold > scaleBottom)   // peak line
    {
        g.setColour (hold > -1.0f ? red : juce::Colour (0xfff2f2f4));
        g.fillRect (r.getX() - 1.0f, dbToY (hold) - 1.0f, r.getWidth() + 2.0f, 2.0f);
    }
}

// cylindrical 3-D look like bx_meter: a soft white highlight a third of the way across, darker edges
static void drawGloss (juce::Graphics& g, juce::Rectangle<float> r, float strength)
{
    if (r.getWidth() < 1.0f || r.getHeight() < 0.5f) return;
    juce::ColourGradient gl (juce::Colours::black.withAlpha (0.50f * strength), r.getX(), 0,
                             juce::Colours::black.withAlpha (0.62f * strength), r.getRight(), 0, false);
    gl.addColour (0.14, juce::Colours::white.withAlpha (0.18f * strength));
    gl.addColour (0.32, juce::Colours::white.withAlpha (0.75f * strength));
    gl.addColour (0.55, juce::Colours::white.withAlpha (0.06f * strength));
    gl.addColour (0.80, juce::Colours::transparentBlack);
    g.setGradientFill (gl);
    g.fillRect (r);
}

static void drawTube (juce::Graphics& g, juce::Rectangle<float> r)
{
    // recessed meter tube, like bx_meter: dark rounded well with a bevel (shadow top-left, light bottom-right)
    const float rad = 3.0f;
    g.setColour (juce::Colour (0xff0b0b0d));
    g.fillRoundedRectangle (r, rad);
    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    drawGloss (g, r.reduced (1.5f), 0.28f);                                // faint glass reflection inside the tube
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (r.getX() + rad, r.getBottom() + 0.5f, r.getRight() - rad, r.getBottom() + 0.5f, 1.0f);
    g.drawLine (r.getRight() + 0.5f, r.getY() + rad, r.getRight() + 0.5f, r.getBottom() - rad, 1.0f);
}

static void drawFineBar (juce::Graphics& g, juce::Rectangle<float> r, float yLevel)
{
    // bx_meter RMS bar: fine horizontal lines, light silver, brighter towards the top
    const float lineH = 2.0f, pitch = 3.0f;
    for (float y = r.getBottom() - lineH; y >= r.getY() - 0.1f; y -= pitch)
    {
        const bool lit = y + lineH * 0.5f >= yLevel;
        const float t = (r.getBottom() - y) / juce::jmax (1.0f, r.getHeight());
        g.setColour (lit ? juce::Colour (0xff86888e).interpolatedWith (juce::Colour (0xffd9dade), juce::jmin (1.0f, t * 1.6f))
                         : juce::Colour (0xff17171a));
        g.fillRect (r.getX(), y, r.getWidth(), lineH);
    }
    const float top = juce::jlimit (r.getY(), r.getBottom(), yLevel);
    if (r.getBottom() - top > 1.0f)                                         // 3-D shine on the lit lines
    {
        drawGloss (g, juce::Rectangle<float>::leftTopRightBottom (r.getX(), top, r.getRight(), r.getBottom()), 1.0f);
        g.setColour (juce::Colour (0xff0b0b0d));                            // keep the gaps between lines dark
        for (float y = r.getBottom() - lineH; y >= top - 0.1f; y -= pitch)
            g.fillRect (r.getX(), y - (pitch - lineH), r.getWidth(), pitch - lineH);
    }
}

void LevelMeterPanel::drawRmsChannel (juce::Graphics& g, juce::Rectangle<float> bar, int c, bool stripOnLeft)
{
    // bx_meter channel: one recessed tube holding a thin peak strip (outer side) and the RMS bar
    auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (scaleBottom, scaleTop, db), scaleTop, scaleBottom, bar.getY(), bar.getBottom()); };
    const float stripW = large ? 4.0f : 3.0f, gap = 2.0f;
    auto tube = bar.expanded (3.0f, 3.0f);
    drawTube (g, tube);
    auto inner = bar;
    auto strip = stripOnLeft ? inner.removeFromLeft (stripW) : inner.removeFromRight (stripW);
    if (stripOnLeft) inner.removeFromLeft (gap); else inner.removeFromRight (gap);

    drawFineBar (g, inner, dbToY (hub.rmsDb (c)));
    const float h = hub.rmsHold[c];
    if (h > scaleBottom && h > hub.rmsDb (c) + 0.05f)      // red recent-max tick
    {
        g.setColour (juce::Colour (0xffff3b30));
        g.fillRect (inner.getX(), dbToY (h) - 1.0f, inner.getWidth(), 2.0f);
    }

    // thin peak strip like bx_meter: plain peak meter (rises instantly, falls), white low,
    // orange from about -6 dB up to the top, no red zone
    const float pk = hub.stripPeak[c];
    if (pk > scaleBottom)
    {
        const float yPk = dbToY (pk), y6 = dbToY (-6.0f), y12 = dbToY (-12.0f);
        auto s = juce::Rectangle<float>::leftTopRightBottom (strip.getX(), yPk, strip.getRight(), strip.getBottom());
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeb9a2e), 0, y6, juce::Colour (0xffe6e6e9), 0, y12, false));
        g.fillRect (s);
        drawGloss (g, s, 0.8f);
    }
    const float hold = hub.peak[c].hold;
    if (hold > scaleBottom)                                 // peak hold line
    {
        g.setColour (juce::Colour (0xfff2f2f4));
        g.fillRect (strip.getX() - 1.0f, dbToY (hold) - 1.0f, strip.getWidth() + 2.0f, 2.0f);
    }
}

void LevelMeterPanel::drawDynamic (juce::Graphics& g, juce::Rectangle<float> r, float anchorDb, float dynamicDb, bool show)
{
    // Dynamic (peak - RMS) drawn like bx_meter: the band hangs from the anchor (Float: the peak
    // level on the meter scale, so it moves with the music and falls on pause; Float off: 0 dB)
    // on a zoomed Dynamic scale. Peak under the RMS, silence, dither: no band.
    drawTube (g, r);

    if (! show || anchorDb < -99.f || dynamicDb < 0.05f) return;
    const auto inner = r.reduced (1.0f);
    const float yTop = juce::jlimit (inner.getY(), inner.getBottom(), dynamicY (r, anchorDb, 0.0f));
    const float yEnd = juce::jlimit (inner.getY(), inner.getBottom(), dynamicY (r, anchorDb, dynamicDb));
    if (yEnd - yTop < 1.0f) return;
    auto col = juce::Rectangle<float>::leftTopRightBottom (inner.getX(), yTop, inner.getRight(), yEnd);
    g.setGradientFill (juce::ColourGradient (goldLight, 0, col.getY(), gold, 0, col.getBottom(), false));
    g.fillRect (col);
    drawGloss (g, col, 1.0f);                                              // 3-D shine, like bx_meter
    g.setColour (juce::Colour (0xfff6dc9a));
    g.fillRect (col.getX(), col.getY(), col.getWidth(), 1.5f);            // peak edge
    g.setColour (goldDark);
    g.fillRect (col.getX(), col.getBottom() - 1.5f, col.getWidth(), 1.5f);  // RMS edge
}

float LevelMeterPanel::dynamicY (juce::Rectangle<float> r, float anchorDb, float dbBelowAnchor) const
{
    // anchor on the meter scale; the Dynamic scale below it is zoomed like bx_meter's
    // (0.44 x the meter's dB spacing), so 0, -3 ... -12 move together with the anchor
    const float perDb = r.getHeight() / (scaleTop - scaleBottom);
    const float y0 = r.getY() + (scaleTop - juce::jlimit (scaleBottom - 60.0f, scaleTop, anchorDb)) * perDb;
    // the Dynamic band keeps the size it has on the 0 to -24 scale also on 0 to -48
    const float dynPerDb = kDynamicZoom * r.getHeight() / 24.0f;
    return y0 + dynPerDb * juce::jmax (0.0f, dbBelowAnchor);
}

void LevelMeterPanel::drawDynamicLabels (juce::Graphics& g, juce::Rectangle<float> lab, juce::Rectangle<float> col,
                                         float anchorDb, bool rightAligned)
{
    if (anchorDb < -99.f) return;
    const float dot = large ? 2.0f : 1.5f;
    const float dotX = rightAligned ? lab.getRight() + 1.0f : lab.getX() - 1.0f;   // next to the column
    for (int db = 0; db <= 12; ++db)
    {
        const float y = dynamicY (col, anchorDb, (float) db);
        if (y < col.getY() - 2.0f || y > col.getBottom() - 4.0f) continue;   // only inside the column
        if (db % 3 != 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));            // white dots at every dB, like bx_meter
            g.fillEllipse (dotX - dot * 0.5f, y - dot * 0.5f, dot, dot);
            continue;
        }
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        const auto t = db == 0 ? juce::String ("0") : "-" + juce::String (db);
        g.drawText (t, juce::Rectangle<float> (rightAligned ? lab.getX() - 2.0f : lab.getX() + 1.0f, y - 6.0f, lab.getWidth() + 1.0f, 12.0f),
                    rightAligned ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
    }
}

LevelMeterPanel::LevelMeterPanel (AnalysisHub& h, Kind k) : HubView (h), kind (k)
{
    // All meters are zoomed like bx_meter: 0 to -24 dB, a mark every 3 dB (or 0 to -48 dB).
    addChildComponent (expandButton);
    expandButton.onClick = [this] { if (onExpand) onExpand (kind); };

    auto& proc = hub.processor;
    addChildComponent (floatButton);
    floatButton.isOn = [&proc] { return proc.dynFloat.load(); };
    floatButton.onClick = [this, &proc] { proc.dynFloat = ! proc.dynFloat.load(); repaint(); };

    addChildComponent (guideButton);
    guideButton.isOn = [this] { return showGuideLine(); };
    guideButton.onClick = [this] { toggleGuideLine(); repaint(); };

    addChildComponent (holdButton);
    holdButton.isOn = [this] { return param (ParamIDs::peakHold) > 0.5f; };
    holdButton.onClick = [this]
    {
        if (auto* p = hub.processor.getState().getParameter (ParamIDs::peakHold))
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        repaint();
    };

    for (auto* sb : { &scale24Button, &scale48Button })
    {
        addChildComponent (*sb);
        sb->onClick = [this, sb] { setScale48 (sb->deep); repaint(); };
    }
}

void LevelMeterPanel::setLarge (bool shouldBeLarge)
{
    large = shouldBeLarge;
    setOpaque (! large);   // big window: drawn straight on the window surface, no panel frame
    for (juce::Component* c : { (juce::Component*) &scale24Button, (juce::Component*) &scale48Button, (juce::Component*) &guideButton })
        c->setVisible (large);
    floatButton.setVisible (large && kind == Kind::rms);
    holdButton.setVisible (large && kind == Kind::truePeak);
    guideButton.setButtonText (kind == Kind::truePeak ? "Limit" : "Target");
    guideButton.setTooltip (kind == Kind::truePeak ? "Limit: shows or hides the gold true peak limit line inside the meter"
                                                   : "Target: shows or hides the gold target line inside the meter");
    updateExpandButton();   // in the big window the "back" icon lives in the window header (SoloMeterView)
    resized();
    repaint();
}

//------------------------------------------------------------------------------ settings per family
bool LevelMeterPanel::scaleIs48() const
{
    if (kind == Kind::rms)      return param (ParamIDs::rmsScale) > 0.5f;
    if (kind == Kind::truePeak) return hub.processor.tpScale48.load();
    return hub.processor.lufsScale48.load();
}

void LevelMeterPanel::setScale48 (bool deep)
{
    if (kind == Kind::rms)
    {
        if (auto* p = hub.processor.getState().getParameter (ParamIDs::rmsScale))
            p->setValueNotifyingHost (deep ? 1.0f : 0.0f);
    }
    else if (kind == Kind::truePeak) hub.processor.tpScale48 = deep;
    else                             hub.processor.lufsScale48 = deep;
}

bool LevelMeterPanel::showGuideLine() const
{
    if (kind == Kind::rms)      return hub.processor.rmsTargetLine.load();
    if (kind == Kind::truePeak) return hub.processor.tpLimitLine.load();
    return hub.processor.lufsTargetLine.load();
}

void LevelMeterPanel::toggleGuideLine()
{
    auto& p = hub.processor;
    if (kind == Kind::rms)           p.rmsTargetLine = ! p.rmsTargetLine.load();
    else if (kind == Kind::truePeak) p.tpLimitLine = ! p.tpLimitLine.load();
    else                             p.lufsTargetLine = ! p.lufsTargetLine.load();
}

void LevelMeterPanel::updateScale()
{
    const bool deep = scaleIs48();
    scaleBottom = deep ? -48.0f : -24.0f;
    scaleStep = deep ? 6 : 3;
}

//------------------------------------------------------------------------------ layout / mouse
void LevelMeterPanel::resized()
{
    expandButton.setBounds (getWidth() - 24, 6, 18, 18);
    if (large)
    {
        // top row:  [-24]          [x] Target / Limit          [-48]
        scale24Button.setBounds (4, 2, 40, 18);
        scale48Button.setBounds (getWidth() - 44, 2, 40, 18);
        guideButton.setBounds (getWidth() / 2 - 50, 1, 100, 20);
        // bottom row (RMS / True Peak): same centre line as LEFT / RIGHT
        floatButton.setBounds (getWidth() / 2 - 40, getHeight() - 30, 80, 26);
        holdButton.setBounds (getWidth() / 2 - 40, getHeight() - 30, 80, 26);
    }
}

void LevelMeterPanel::mouseUp (const juce::MouseEvent& e)
{
    // like bx_meter: clicking the number displays clears the held values
    if (large && resetArea.contains (e.position))
        hub.processor.requestReset();
}

//------------------------------------------------------------------------------ small parts
void LevelMeterPanel::CheckButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool on = isOn ? isOn() : getToggleState();
    auto r = getLocalBounds().toFloat();
    const auto f = medium (size, 0.04f);
    const juce::String s = getButtonText();
    const float tw = theme::textWidth (f, s), gapW = 6.0f, boxW = 13.0f;
    const float x0 = r.getCentreX() - (boxW + gapW + tw) * 0.5f;   // box + gap + text, centred as one block
    auto box = juce::Rectangle<float> (x0, r.getCentreY() - boxW * 0.5f, boxW, boxW);
    g.setColour (well);
    g.fillRoundedRectangle (box, 2.0f);
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (goldLight, 0, box.getY(), gold, 0, box.getBottom(), false));
        g.fillRoundedRectangle (box.reduced (2.0f), 1.5f);
    }
    g.setColour (over ? goldLight : (on ? gold : borderHi));
    g.drawRoundedRectangle (box, 2.0f, 1.0f);
    g.setColour (on ? theme::text : silver);
    g.setFont (f);
    g.drawText (s, juce::Rectangle<float> (box.getRight() + gapW, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
}

void LevelMeterPanel::ScaleButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool active = owner.scaleIs48() == deep;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (active)
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3122), 0, r.getY(), juce::Colour (0xff221d14), 0, r.getBottom(), false));
    else
        g.setColour (juce::Colour (0xff0a0a0b));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (active ? gold.withAlpha (0.85f) : (over ? gold.withAlpha (0.6f) : borderHi));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (active ? goldLight : (over ? silver : dim));
    g.setFont (medium (11.5f, 0.04f));
    g.drawText (getName(), r, juce::Justification::centred, false);
}

void LevelMeterPanel::drawValueBox (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& v, juce::Colour c, float fontSize)
{
    g.setColour (juce::Colour (0xff0a0a0b));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (borderHi);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (c);
    g.setFont (medium (fontSize));
    g.drawText (v, r, juce::Justification::centred, false);
}

void LevelMeterPanel::drawScale (juce::Graphics& g, juce::Rectangle<float> scaleL, juce::Rectangle<float> scaleR,
                                 juce::Rectangle<float> bars, bool redMarks)
{
    const float w = scaleL.getWidth();
    g.setFont (regular (large ? 12.0f : 11.0f));
    for (int db = 0; db >= (int) scaleBottom; db -= scaleStep)
    {
        const float y = juce::jmap ((float) db, scaleTop, scaleBottom, bars.getY(), bars.getBottom());
        g.setColour (redMarks && (db == -6 || db == -12) ? juce::Colour (0xffff2a2a) : juce::Colours::white.withAlpha (0.92f));   // bright red -6/-12, white numbers, like bx_meter
        g.drawText (juce::String (db), juce::Rectangle<float> (scaleL.getX() - 4.0f, y - 7.0f, w, 14.0f), juce::Justification::centredRight, false);
        g.drawText (juce::String (db), juce::Rectangle<float> (scaleR.getX() + 4.0f, y - 7.0f, w, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (faint);
        g.fillRect (scaleL.getRight() - 2.0f, y - 0.5f, 4.0f, 1.0f);
        g.fillRect (scaleR.getX() - 2.0f, y - 0.5f, 4.0f, 1.0f);
    }
    // small white dots at every dB, like bx_meter
    const float dot = large ? 2.0f : 1.5f;
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    for (int db = 0; db >= (int) scaleBottom; --db)
    {
        if (db % scaleStep == 0) continue;
        const float y = juce::jmap ((float) db, scaleTop, scaleBottom, bars.getY(), bars.getBottom());
        g.fillEllipse (scaleL.getRight() - dot * 0.5f, y - dot * 0.5f, dot, dot);
        g.fillEllipse (scaleR.getX() - dot * 0.5f, y - dot * 0.5f, dot, dot);
    }
}

void LevelMeterPanel::drawInnerDots (juce::Graphics& g, juce::Rectangle<float> lBar, juce::Rectangle<float> rBar)
{
    const float dot = large ? 2.0f : 1.5f;
    for (int db = 0; db >= (int) scaleBottom; --db)
    {
        const float y = juce::jmap ((float) db, scaleTop, scaleBottom, lBar.getY(), lBar.getBottom());
        const bool major = db % scaleStep == 0;
        g.setColour (juce::Colours::white.withAlpha (major ? 0.95f : 0.8f));
        const float d = major ? dot + 0.6f : dot;
        g.fillEllipse (lBar.getRight() + 6.0f - d * 0.5f, y - d * 0.5f, d, d);
        g.fillEllipse (rBar.getX() - 6.0f - d * 0.5f, y - d * 0.5f, d, d);
    }
}

void LevelMeterPanel::drawGuideLine (juce::Graphics& g, float db, juce::Rectangle<float> from, juce::Rectangle<float> to)
{
    // gold line from the first to the last bar, arrow on the right
    if (db > scaleTop || db < scaleBottom) return;
    const float y = juce::jmap (db, scaleTop, scaleBottom, from.getY(), from.getBottom());
    g.setColour (gold);
    g.fillRect (from.getX() - 5.0f, y - 0.75f, to.getRight() - from.getX() + 10.0f, 1.5f);
    juce::Path tri;
    tri.addTriangle (to.getRight() + 5.0f, y, to.getRight() + 10.0f, y - 4.0f, to.getRight() + 10.0f, y + 4.0f);
    g.fillPath (tri);
}

void LevelMeterPanel::paintLargeRms (juce::Graphics& g)
{
    // bx_meter layout:   PEAK [L]   DYNAMIC   [R] PEAK
    //                    RMS  [L]  [dL] [dR]  [R] RMS
    //                    L bar | scale | Dyn L | Dyn R | scale | R bar
    //                    LEFT        [x] Float        RIGHT
    auto b = getLocalBounds().toFloat().reduced (4.0f, 4.0f);
    b.removeFromTop (22.0f);                              // scale switch (left) and the little window icon (right)

    // ---- L/R balance, like bx_meter:   12L   BALANCE   12R  /  bar (positive = left louder)
    {
        auto head = b.removeFromTop (14.0f);
        g.setFont (medium (11.0f, 0.04f));
        g.setColour (dim);
        g.drawText ("12L", head, juce::Justification::centredLeft, false);
        g.drawText ("12R", head, juce::Justification::centredRight, false);
        g.setColour (silver);
        g.setFont (medium (10.5f, 0.08f));
        g.drawText ("BALANCE", head, juce::Justification::centred, false);
        b.removeFromTop (3.0f);
        viewhelpers::drawBalanceBar (g, b.removeFromTop (15.0f).reduced (1.0f, 0.0f), hub.balanceSmooth, false);   // bx_meter height
        b.removeFromTop (5.0f);
    }

    // ---- overall correlation, like bx_meter:   -1   CORRELATION   +1  /  bar
    {
        auto head = b.removeFromTop (14.0f);
        g.setFont (medium (11.0f, 0.04f));
        g.setColour (dim);
        g.drawText ("-1", head, juce::Justification::centredLeft, false);
        g.drawText ("+1", head, juce::Justification::centredRight, false);
        g.setColour (silver);
        g.setFont (medium (10.5f, 0.08f));
        g.drawText ("CORRELATION", head, juce::Justification::centred, false);
        b.removeFromTop (3.0f);
        viewhelpers::drawCorrelationBar (g, b.removeFromTop (15.0f).reduced (1.0f, 0.0f), hub.corrSmooth,
                                         1.0f /* no minimum arrow here, like bx_meter */, param (ParamIDs::corrAlert), true);
        b.removeFromTop (7.0f);
    }
    const float labW = 32.0f, boxW = juce::jmin (58.0f, (b.getWidth() - 2.0f * labW - 52.0f) * 0.5f);
    const float rowH = 22.0f;

    auto box = [&] (juce::Rectangle<float> r, const juce::String& v, juce::Colour c) { drawValueBox (g, r, v, c); };
    resetArea = b.withHeight (rowH * 2.0f + 4.0f);
    auto label = [&] (juce::Rectangle<float> r, const juce::String& s, juce::Justification j)
    {
        g.setColour (silver);
        g.setFont (medium (11.0f, 0.06f));
        g.drawText (s, r, j, false);
    };
    auto peakText = [] (float db) { return db > -99.f ? juce::String (db, 1) : juce::String ("-inf"); };

    // ---- row 1: Peak
    {
        auto row = b.removeFromTop (rowH);
        auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
        auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
        label (lL, "PEAK", juce::Justification::centredLeft);
        label (lR, "PEAK", juce::Justification::centredRight);
        const float pl = hub.peak[0].hold, pr = hub.peak[1].hold;
        box (bL.reduced (1.0f, 0.0f), peakText (pl), pl > -0.1f ? alert : theme::text);
        box (bR.reduced (1.0f, 0.0f), peakText (pr), pr > -0.1f ? alert : theme::text);
        g.setColour (goldLight);
        g.setFont (medium (10.5f, 0.06f));
        g.drawText ("DYNAMIC", row.expanded (6.0f, 0.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);
    }
    b.removeFromTop (4.0f);
    // ---- row 2: Rms + Dynamic L/R
    {
        auto row = b.removeFromTop (rowH);
        auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
        auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
        label (lL, "RMS", juce::Justification::centredLeft);
        label (lR, "RMS", juce::Justification::centredRight);
        box (bL.reduced (1.0f, 0.0f), formatLevel (hub.display.rmsL), theme::text);
        box (bR.reduced (1.0f, 0.0f), formatLevel (hub.display.rmsR), theme::text);
        auto dL = row.removeFromLeft (row.getWidth() * 0.5f).reduced (2.0f, 0.0f), dR = row.reduced (2.0f, 0.0f);
        box (dL, hub.display.dynOnL ? juce::String (hub.display.dynL, 1) : juce::String ("--"), goldLight);
        box (dR, hub.display.dynOnR ? juce::String (hub.display.dynR, 1) : juce::String ("--"), goldLight);
    }

    // ---- meters
    b.removeFromTop (12.0f);
    auto bottom = b.removeFromBottom (26.0f);
    b.removeFromBottom (6.0f);
    auto scaleL = b.removeFromLeft (26.0f), scaleR = b.removeFromRight (26.0f);
    auto bars = b.reduced (3.0f, 0.0f);
    drawScale (g, scaleL, scaleR, bars, true);   // -6 / -12 in red, like bx_meter

    const float bw = 28.0f, dw = 18.0f, gap = 4.0f, lab = 18.0f;
    auto group = bars.withSizeKeepingCentre (juce::jmin (bars.getWidth(), bw * 2.0f + gap * 2.0f + lab * 2.0f + dw * 2.0f + 3.0f), bars.getHeight());
    auto lBar = group.removeFromLeft (bw);
    auto rBar = group.removeFromRight (bw);
    group.reduce (gap, 0.0f);
    auto labL = group.removeFromLeft (lab), labR = group.removeFromRight (lab);
    auto dLc = group.removeFromLeft (dw), dRc = group.removeFromRight (dw);
    g.setFont (regular (11.0f));
    drawDynamicLabels (g, labL, dLc, dynamicScaleTop (0), true);    // the Dynamic scale moves with the peak (Float)
    drawDynamicLabels (g, labR, dRc, dynamicScaleTop (1), false);
    drawRmsChannel (g, lBar, 0, true);
    drawRmsChannel (g, rBar, 1, false);
    drawInnerDots (g, lBar, rBar);   // dots beside the RMS bars too (peak side + RMS side), like bx_meter
    drawDynamic (g, dLc, dynamicTop (0), hub.dynamic[0], hub.dynActive[0]);
    drawDynamic (g, dRc, dynamicTop (1), hub.dynamic[1], hub.dynActive[1]);
    if (showGuideLine())   // gold RMS target line, over both bars but not across the Dynamic columns
    {
        const float tdb = hub.processor.getRmsTarget();
        if (tdb <= scaleTop && tdb >= scaleBottom)
        {
            const float y = juce::jmap (tdb, scaleTop, scaleBottom, lBar.getY(), lBar.getBottom());
            g.setColour (gold);
            g.fillRect (lBar.getX() - 5.0f, y - 0.75f, lBar.getWidth() + 5.0f, 1.5f);
            g.fillRect (rBar.getX(), y - 0.75f, rBar.getWidth() + 5.0f, 1.5f);
            juce::Path tri;
            tri.addTriangle (rBar.getRight() + 5.0f, y, rBar.getRight() + 10.0f, y - 4.0f, rBar.getRight() + 10.0f, y + 4.0f);
            g.fillPath (tri);
        }
    }

    // ---- LEFT  [x] Float  RIGHT
    g.setColour (silver);
    g.setFont (medium (12.0f, 0.06f));
    g.drawText ("LEFT", juce::Rectangle<float> (lBar.getCentreX() - 30.0f, bottom.getY(), 60.0f, bottom.getHeight()), juce::Justification::centred, false);
    g.drawText ("RIGHT", juce::Rectangle<float> (rBar.getCentreX() - 30.0f, bottom.getY(), 60.0f, bottom.getHeight()), juce::Justification::centred, false);
}

void LevelMeterPanel::paintLargeLufs (juce::Graphics& g)
{
    // The three LUFS meters in one window:
    //      INTEGRATED     SHORT-TERM     MOMENTARY
    //       [ -11.1 ]      [ -10.8 ]      [ -9.6 ]
    //       LRA 3.2 LU     MAX -5.5       MAX -4.7
    //              TARGET -14.0 LUFS  ·  +2.9 LU
    //   scale |  I bar  |  S bar  |  M bar | scale
    //           INT        SHORT       MOM
    auto& rd = hub.readings;
    const float target = hub.processor.getTargetLufs();
    auto b = getLocalBounds().toFloat().reduced (4.0f, 4.0f);
    b.removeFromTop (24.0f);                     // -24 / Target / -48

    const float side = 28.0f;                    // same width as the scales, so columns sit over the bars
    auto block = b.withTrimmedLeft (side).withTrimmedRight (side);
    resetArea = block.withHeight (62.0f);
    const float colW = block.getWidth() / 3.0f;
    const char* names[] = { "INTEGRATED", "SHORT-TERM", "MOMENTARY" };
    const float values[] = { hub.display.integrated, hub.display.shortTerm, hub.display.momentary };
    const juce::String infos[] = { "LRA  " + juce::String (rd.loudnessRange.load(), 1) + " LU",
                                   tr ("MAX") + "  " + formatLevel (rd.maxShortTerm.load()),
                                   tr ("MAX") + "  " + formatLevel (rd.maxMomentary.load()) };
    for (int i = 0; i < 3; ++i)
    {
        auto col = juce::Rectangle<float> (block.getX() + colW * (float) i, block.getY(), colW, 62.0f).reduced (3.0f, 0.0f);
        g.setColour (silver);
        g.setFont (medium (10.0f, 0.05f));
        g.drawText (tr (names[i]), col.removeFromTop (14.0f).expanded (6.0f, 0.0f), juce::Justification::centred, false);
        col.removeFromTop (2.0f);
        drawValueBox (g, col.removeFromTop (26.0f), formatLevel (values[i]), theme::text, 16.0f);
        col.removeFromTop (3.0f);
        g.setColour (dim);
        g.setFont (medium (10.5f, 0.03f));
        g.drawText (infos[i], col.removeFromTop (14.0f).expanded (6.0f, 0.0f), juce::Justification::centred, false);
    }
    b.removeFromTop (66.0f);
    {
        const float i = hub.display.integrated;
        const juce::String t = tr ("TARGET") + "  " + juce::String (target, 1) + " LUFS"
                               + (i > -99.f ? "   " + juce::String (juce::CharPointer_UTF8 ("\xce\x94 ")) + formatSigned (i - target) + " LU" : juce::String());
        g.setColour (goldLight);
        g.setFont (medium (11.0f, 0.06f));
        g.drawText (t, b.removeFromTop (16.0f), juce::Justification::centred, false);
    }

    // ---- meters
    b.removeFromTop (12.0f);
    auto bottom = b.removeFromBottom (22.0f);
    b.removeFromBottom (6.0f);
    auto scaleL = b.removeFromLeft (side), scaleR = b.removeFromRight (side);
    auto bars = b.reduced (3.0f, 0.0f);
    drawScale (g, scaleL, scaleR, bars, false);

    const float gap = 16.0f, bw = juce::jmin (56.0f, (bars.getWidth() - 2.0f * gap - 8.0f) / 3.0f);
    auto group = bars.withSizeKeepingCentre (bw * 3.0f + gap * 2.0f, bars.getHeight());
    juce::Rectangle<float> bar[3];
    for (int i = 0; i < 3; ++i) bar[i] = group.withX (group.getX() + (bw + gap) * (float) i).withWidth (bw);
    // same colours as the big RMS window (bx_meter): white, orange from -6, red from -1
    drawPeakStrip (g, bar[0], rd.integrated.load(), -150.f);
    drawPeakStrip (g, bar[1], rd.shortTerm.load(), rd.maxShortTerm.load());
    drawPeakStrip (g, bar[2], rd.momentary.load(), rd.maxMomentary.load());
    if (showGuideLine()) drawGuideLine (g, target, bar[0], bar[2]);

    const char* shortNames[] = { "INT", "SHORT", "MOM" };
    g.setColour (silver);
    g.setFont (medium (12.0f, 0.06f));
    for (int i = 0; i < 3; ++i)
        g.drawText (tr (shortNames[i]), juce::Rectangle<float> (bar[i].getCentreX() - 34.0f, bottom.getY(), 68.0f, bottom.getHeight()),
                    juce::Justification::centred, false);
}

void LevelMeterPanel::paintLargeTruePeak (juce::Graphics& g)
{
    // Same layout as the big RMS:   TP  [L]   LIMIT   [R] TP
    //                               SPK [L]  [-1.0]   [R] SPK
    //                               scale | L bar | R bar | scale
    //                               LEFT    [x] Hold    RIGHT
    auto& rd = hub.readings;
    const float limit = hub.processor.getTruePeakLimit();
    auto b = getLocalBounds().toFloat().reduced (4.0f, 4.0f);
    b.removeFromTop (24.0f);

    const float labW = 32.0f, rowH = 22.0f;
    const float boxW = juce::jmin (58.0f, (b.getWidth() - 2.0f * labW - 52.0f) * 0.5f);
    auto label = [&] (juce::Rectangle<float> r, const juce::String& s, juce::Justification j)
    {
        g.setColour (silver);
        g.setFont (medium (11.0f, 0.06f));
        g.drawText (s, r, j, false);
    };
    auto dbText = [] (float db) { return db > -99.f ? juce::String (db, 1) : juce::String ("-inf"); };
    resetArea = b.withHeight (rowH * 2.0f + 4.0f);
    {
        auto row = b.removeFromTop (rowH);
        auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
        auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
        label (lL, "TP", juce::Justification::centredLeft);
        label (lR, "TP", juce::Justification::centredRight);
        const float tl = pm::gainToDb (rd.truePeakMax[0].load()), tr_ = pm::gainToDb (rd.truePeakMax[1].load());
        drawValueBox (g, bL.reduced (1.0f, 0.0f), dbText (tl), tl > limit ? alert : theme::text);
        drawValueBox (g, bR.reduced (1.0f, 0.0f), dbText (tr_), tr_ > limit ? alert : theme::text);
        g.setColour (goldLight);
        g.setFont (medium (10.5f, 0.06f));
        g.drawText ("LIMIT", row.expanded (6.0f, 0.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);
    }
    b.removeFromTop (4.0f);
    {
        auto row = b.removeFromTop (rowH);
        auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
        auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
        label (lL, "SPK", juce::Justification::centredLeft);
        label (lR, "SPK", juce::Justification::centredRight);
        drawValueBox (g, bL.reduced (1.0f, 0.0f), dbText (pm::gainToDb (rd.peakMax[0].load())), theme::text);
        drawValueBox (g, bR.reduced (1.0f, 0.0f), dbText (pm::gainToDb (rd.peakMax[1].load())), theme::text);
        drawValueBox (g, row.reduced (2.0f, 0.0f), juce::String (limit, 1), goldLight);
    }
    b.removeFromTop (4.0f);
    g.setColour (dim);
    g.setFont (medium (10.0f, 0.06f));
    g.drawText ("TRUE PEAK  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + juce::String (rd.truePeakFactor.load()) + "x OVERSAMPLING",
                b.removeFromTop (14.0f), juce::Justification::centred, false);

    // ---- meters
    b.removeFromTop (10.0f);
    auto bottom = b.removeFromBottom (26.0f);
    b.removeFromBottom (6.0f);
    auto scaleL = b.removeFromLeft (26.0f), scaleR = b.removeFromRight (26.0f);
    auto bars = b.reduced (3.0f, 0.0f);
    drawScale (g, scaleL, scaleR, bars, false);

    // bars apart enough for LEFT  [x] Hold  RIGHT underneath, like the big RMS
    const float bw = 34.0f, gap = juce::jmax (40.0f, juce::jmin (86.0f, bars.getWidth() - bw * 2.0f));
    auto group = bars.withSizeKeepingCentre (juce::jmin (bars.getWidth(), bw * 2.0f + gap), bars.getHeight());
    auto lBar = group.removeFromLeft (bw), rBar = group.removeFromRight (bw);
    drawPeakStrip (g, lBar, hub.truePeak[0].level, hub.truePeak[0].hold);   // bx_meter colours, like the big RMS
    drawPeakStrip (g, rBar, hub.truePeak[1].level, hub.truePeak[1].hold);
    if (showGuideLine()) drawGuideLine (g, limit, lBar, rBar);

    g.setColour (silver);
    g.setFont (medium (12.0f, 0.06f));
    g.drawText ("LEFT", juce::Rectangle<float> (lBar.getCentreX() - 30.0f, bottom.getY(), 60.0f, bottom.getHeight()), juce::Justification::centred, false);
    g.drawText ("RIGHT", juce::Rectangle<float> (rBar.getCentreX() - 30.0f, bottom.getY(), 60.0f, bottom.getHeight()), juce::Justification::centred, false);
}

float LevelMeterPanel::dynamicTop (int c) const
{
    // Float on: the band hangs from the (smoothed) peak. Off: it hangs from 0 dB, like before.
    if (hub.processor.dynFloat.load()) return hub.dynTop[c];
    return 0.0f;
}

float LevelMeterPanel::dynamicScaleTop (int c) const
{
    // Float on: the 0..-12 numbers follow the slow peak directly; the band trails behind them
    // (bx_meter: numbers and band move independently). Off: both fixed at 0 dB.
    if (hub.processor.dynFloat.load()) return hub.bxPeak[c] < -140.f ? -150.f : hub.bxPeak[c];
    return 0.0f;
}

void LevelMeterPanel::ExpandButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    // Discreet "pop out" icon: a small frame with an arrow leaving its top right corner.
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const auto ink = down ? goldLight : (over ? gold : dim.withAlpha (0.85f));
    if (over)
    {
        g.setColour (gold.withAlpha (0.12f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f);
    }
    g.setColour (ink);
    juce::Path frame;
    const float s = r.getWidth();
    frame.startNewSubPath (r.getX() + s * 0.45f, r.getY());
    frame.lineTo (r.getX(), r.getY());
    frame.lineTo (r.getX(), r.getBottom());
    frame.lineTo (r.getRight(), r.getBottom());
    frame.lineTo (r.getRight(), r.getY() + s * 0.55f);
    g.strokePath (frame, juce::PathStrokeType (1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    juce::Path arrow;
    arrow.startNewSubPath (r.getX() + s * 0.42f, r.getY() + s * 0.58f);
    arrow.lineTo (r.getRight() + 0.5f, r.getY() - 0.5f);
    g.strokePath (arrow, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path head;
    head.addTriangle (r.getRight() + 1.0f, r.getY() - 1.0f, r.getRight() - s * 0.42f, r.getY() - 1.0f, r.getRight() + 1.0f, r.getY() + s * 0.42f);
    g.fillPath (head);
}

void LevelMeterPanel::paint (juce::Graphics& g)
{
    const viewhelpers::PixelGridScope pixelGridScope (*this);
    updateScale();
    if (large)
    {
        // big window: transparent, drawn on the window's own surface
        if (kind == Kind::rms)           paintLargeRms (g);
        else if (kind == Kind::truePeak) paintLargeTruePeak (g);
        else                             paintLargeLufs (g);
        return;
    }

    paintBackground (g);
    auto& rd = hub.readings;
    const auto& proc = hub.processor;
    const float target = proc.getTargetLufs();
    const float tpLimit = proc.getTruePeakLimit();

    auto b = getLocalBounds().toFloat().reduced (10.0f, 8.0f);

    juce::String l1 = "LUFS", l2, unit = "LUFS", value, foot1, foot2;
    juce::Colour valueColour = text;
    float tpMaxDb = juce::jmax (pm::gainToDb (rd.truePeakMax[0].load()), pm::gainToDb (rd.truePeakMax[1].load()));

    switch (kind)
    {
        case Kind::integrated:
        {
            l2 = "INTEGRATED";
            const float i = hub.display.integrated;
            value = formatLevel (i);
            foot1 = "LRA  " + juce::String (rd.loudnessRange.load(), 1) + " LU";
            foot2 = juce::String (juce::CharPointer_UTF8 ("\xce\x94 ")) + (lang::isSpanish() ? juce::String ("OBJ.") : juce::String ("TARGET")) + "  " + (i > -99.f ? formatSigned (i - target) + " LU" : juce::String ("--"));
            break;
        }
        case Kind::shortTerm:
            l2 = "SHORT-TERM";
            value = formatLevel (hub.display.shortTerm);
            foot1 = tr ("MAX") + "  " + formatLevel (rd.maxShortTerm.load());
            foot2 = tr ("TARGET") + "  " + juce::String (target, 1);
            break;
        case Kind::momentary:
        {
            l2 = "MOMENTARY";
            value = formatLevel (hub.display.momentary);
            foot1 = tr ("MAX") + "  " + formatLevel (rd.maxMomentary.load());
            const float i = rd.integrated.load();
            foot2 = "PLR  " + (i > -99.f && tpMaxDb > -99.f ? juce::String (tpMaxDb - i, 1) + " LU" : juce::String ("--"));
            break;
        }
        case Kind::rms:
            l1 = "RMS"; l2 = "STEREO"; unit = "dBFS";
            value = formatLevel (hub.display.rmsStereo);
            // same footer as the LUFS meters: maximum and target (L / R moved up, in boxes)
            foot1 = tr ("MAX") + "  " + formatLevel (hub.rmsStereoMaxDb());
            foot2 = tr ("TARGET") + "  " + juce::String (proc.getRmsTarget(), 1);
            break;
        case Kind::truePeak:
        {
            l1 = "TRUE PEAK"; l2 = "MAX L / R"; unit = "dBTP";
            value = tpMaxDb > -99.f ? formatSigned (tpMaxDb) : formatLevel (tpMaxDb);
            if (tpMaxDb > tpLimit) valueColour = alert;
            const float sp = juce::jmax (pm::gainToDb (rd.peakMax[0].load()), pm::gainToDb (rd.peakMax[1].load()));
            foot1 = "SAMPLE PK  " + (sp > -99.f ? formatSigned (sp) : formatLevel (sp));
            foot2 = tr ("LIMIT") + "  " + juce::String (tpLimit, 1) + "  " + juce::String (rd.truePeakFactor.load()) + "x";
            break;
        }
    }

    // ---- Title
    g.setColour (text.withAlpha (0.9f));
    g.setFont (medium (14.5f, 0.06f));
    g.drawText (tr (l1), b.removeFromTop (18.0f), juce::Justification::centred, false);
    g.setColour (silver);
    g.setFont (medium (13.0f, 0.06f));
    g.drawText (tr (l2), b.removeFromTop (16.0f), juce::Justification::centred, false);

    // ---- Value (RMS: its PEAK / RMS / DYNAMIC number block takes this same space, so every
    //      meter's bars start and end at the same height)
    auto valueArea = b.removeFromTop (57.0f);
    if (kind != Kind::rms)
    {
        valueArea.removeFromTop (2.0f);
        g.setColour (valueColour);
        g.setFont (regular (38.0f));
        g.drawText (value, valueArea.removeFromTop (40.0f), juce::Justification::centred, false);
        g.setColour (gold);
        g.setFont (medium (12.5f, 0.1f));
        g.drawText (unit, valueArea.removeFromTop (15.0f), juce::Justification::centred, false);
    }

    // ---- RMS: the same number block as the big RMS window
    //        PEAK [L]  DYNAMIC  [R] PEAK
    //        RMS  [L] [dL] [dR] [R] RMS
    if (kind == Kind::rms)
    {
        auto bb = valueArea;
        bb.removeFromTop (3.0f);
        const float rowH = 23.0f, labW = 32.0f;
        const float boxW = juce::jmin (50.0f, (bb.getWidth() - 2.0f * labW - 50.0f) * 0.5f);
        auto label = [&] (juce::Rectangle<float> r, const juce::String& t, juce::Justification j)
        {
            g.setColour (silver);
            g.setFont (medium (11.0f, 0.05f));
            g.drawText (t, r, j, false);
        };
        auto peakText = [] (float db) { return db > -99.f ? juce::String (db, 1) : juce::String ("-inf"); };
        {
            auto row = bb.removeFromTop (rowH);
            auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
            auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
            label (lL, "PEAK", juce::Justification::centredLeft);
            label (lR, "PEAK", juce::Justification::centredRight);
            const float pl = hub.peak[0].hold, pr = hub.peak[1].hold;
            drawValueBox (g, bL, peakText (pl), pl > -0.1f ? alert : text, 13.5f);
            drawValueBox (g, bR, peakText (pr), pr > -0.1f ? alert : text, 13.5f);
            g.setColour (goldLight);
            g.setFont (medium (9.5f, 0.04f));
            g.drawText ("DYNAMIC", row.expanded (6.0f, 0.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);
        }
        bb.removeFromTop (4.0f);
        {
            auto row = bb.removeFromTop (rowH);
            auto lL = row.removeFromLeft (labW), lR = row.removeFromRight (labW);
            auto bL = row.removeFromLeft (boxW), bR = row.removeFromRight (boxW);
            label (lL, "RMS", juce::Justification::centredLeft);
            label (lR, "RMS", juce::Justification::centredRight);
            drawValueBox (g, bL, formatLevel (hub.display.rmsL), text, 13.5f);
            drawValueBox (g, bR, formatLevel (hub.display.rmsR), text, 13.5f);
            auto dL = row.removeFromLeft (row.getWidth() * 0.5f).reduced (2.0f, 0.0f), dR = row.reduced (2.0f, 0.0f);
            drawValueBox (g, dL, hub.display.dynOnL ? juce::String (hub.display.dynL, 1) : juce::String ("--"), goldLight, 12.5f);
            drawValueBox (g, dR, hub.display.dynOnR ? juce::String (hub.display.dynR, 1) : juce::String ("--"), goldLight, 12.5f);
        }
    }

    // ---- Footer readouts
    auto foot = b.removeFromBottom (34.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (foot.getX(), foot.getY(), foot.getWidth(), 1.0f);
    foot.removeFromTop (3.0f);
    g.setFont (medium (12.0f, 0.05f));
    g.setColour (silver);
    g.drawText (foot1, foot.removeFromTop (15.0f), juce::Justification::centred, false);
    g.setColour (dim);
    g.drawText (foot2, foot, juce::Justification::centred, false);

    // ---- Scale + bars
    b.removeFromTop (8.0f);
    b.removeFromBottom (8.0f);
    // dB scale on both sides of the meter, like bx_meter
    auto scaleL = b.removeFromLeft (22.0f);
    auto scaleR = b.removeFromRight (22.0f);
    auto bars = b.reduced (3.0f, 0.0f);
    drawScale (g, scaleL, scaleR, bars, false);

    auto single = bars.withSizeKeepingCentre (juce::jmin (34.0f, bars.getWidth() - 20.0f), bars.getHeight());
    const float lw = juce::jmin (20.0f, (bars.getWidth() - 14.0f) * 0.5f);
    auto pair = bars.withSizeKeepingCentre (lw * 2.0f + 8.0f, bars.getHeight());
    auto left = pair.withWidth (lw), right = pair.withTrimmedLeft (lw + 8.0f);
    const bool guide = showGuideLine();

    switch (kind)
    {
        case Kind::integrated:
            drawBar (g, single, rd.integrated.load(), -150.f, target, false, gold);
            if (guide) drawGuideLine (g, target, single, single);
            break;
        case Kind::shortTerm:
            drawBar (g, single, rd.shortTerm.load(), rd.maxShortTerm.load(), target, false, gold);
            if (guide) drawGuideLine (g, target, single, single);
            break;
        case Kind::momentary:
            drawBar (g, single, rd.momentary.load(), rd.maxMomentary.load(), target, false, gold);
            if (guide) drawGuideLine (g, target, single, single);
            break;
        case Kind::rms:
        {
            // L bar | scale | Dynamic L | Dynamic R | scale | R bar   (like bx_meter)
            const float bw = 20.0f, dw = 16.0f, gap = 3.0f, lab = 18.0f;
            auto group = bars.withSizeKeepingCentre (juce::jmin (bars.getWidth(), bw * 2.0f + gap * 2.0f + lab * 2.0f + dw * 2.0f + 3.0f), bars.getHeight());
            auto lBar = group.removeFromLeft (bw);
            auto rBar = group.removeFromRight (bw);
            group.reduce (gap, 0.0f);
            auto labL = group.removeFromLeft (lab), labR = group.removeFromRight (lab);
            auto dL = group.removeFromLeft (dw), dR = group.removeFromRight (dw);
            // dynamic scale 0, -3, -6, -9, -12 on both sides of the Dynamic columns
            g.setFont (regular (9.5f));
            drawDynamicLabels (g, labL, dL, dynamicScaleTop (0), true);
            drawDynamicLabels (g, labR, dR, dynamicScaleTop (1), false);
            drawRmsChannel (g, lBar, 0, true);
            drawRmsChannel (g, rBar, 1, false);
            drawInnerDots (g, lBar, rBar);
            drawDynamic (g, dL, dynamicTop (0), hub.dynamic[0], hub.dynActive[0]);
            drawDynamic (g, dR, dynamicTop (1), hub.dynamic[1], hub.dynActive[1]);
            // RMS target: gold line over both bars (not across the Dynamic columns), arrow on the right
            if (guide)
            {
                const float tdb = proc.getRmsTarget();
                if (tdb <= scaleTop && tdb >= scaleBottom)
                {
                    const float y = juce::jmap (tdb, scaleTop, scaleBottom, lBar.getY(), lBar.getBottom());
                    g.setColour (gold);
                    g.fillRect (lBar.getX() - 5.0f, y - 0.75f, lBar.getWidth() + 5.0f, 1.5f);
                    drawGuideLine (g, tdb, rBar, rBar);
                }
            }
            break;
        }
        case Kind::truePeak:
            drawBar (g, left, hub.truePeak[0].level, hub.truePeak[0].hold, tpLimit, true, alert);
            drawBar (g, right, hub.truePeak[1].level, hub.truePeak[1].hold, tpLimit, true, alert);
            if (guide) drawGuideLine (g, tpLimit, left, right);
            break;
    }
}

//==============================================================================
//  VECTORSCOPE
//==============================================================================
void VectorscopeView::paint (juce::Graphics& g)
{
    const viewhelpers::PixelGridScope pixelGridScope (*this);
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    {
        auto t = b.removeFromTop (26.0f);
        if (onClose) t = t.withTrimmedLeft (titleLeft ? 0.0f : 22.0f).withTrimmedRight (22.0f);   // keep the title clear of the X
        // full title, smaller font when the panel is narrow (never cut)
        const auto title = lang::upper (tr ("Stereo Vectorscope"));
        float fs = 15.5f;
        while (fs > 11.0f && theme::textWidth (medium (fs, 0.06f), title) > t.getWidth() - 4.0f) fs -= 0.5f;
        g.setColour (text.withAlpha (0.92f));
        g.setFont (medium (fs, 0.06f));
        g.drawText (title, t, titleLeft ? juce::Justification::centredLeft : juce::Justification::centred, false);
    }
    if (onClose)
    {
        const auto x = closeArea();
        if (overClose) { g.setColour (gold.withAlpha (0.14f)); g.fillRoundedRectangle (x, 4.0f); }
        g.setColour (overClose ? goldLight : dim);
        const auto in = x.reduced (7.0f);
        g.drawLine (in.getX(), in.getY(), in.getRight(), in.getBottom(), 1.4f);
        g.drawLine (in.getRight(), in.getY(), in.getX(), in.getBottom(), 1.4f);
    }

    auto& rd = hub.readings;
    const float alertThr = param (ParamIDs::corrAlert);

    auto bottom = b.removeFromBottom (isLarge ? 0.0f : 64.0f);
    const float size = juce::jmin (b.getWidth() - 20.0f, b.getHeight() - 8.0f);
    auto circle = juce::Rectangle<float> (size, size).withCentre (b.getCentre());
    const float R = size * 0.5f;
    const auto c = circle.getCentre();

    // ---- dial
    g.setColour (well);
    g.fillEllipse (circle);
    juce::ColourGradient vignette (juce::Colours::white.withAlpha (0.035f), c.x, c.y, juce::Colours::transparentBlack, c.x + R, c.y, true);
    g.setGradientFill (vignette);
    g.fillEllipse (circle);

    g.setColour (gridHi);
    for (float f : { 0.33f, 0.66f })
        g.drawEllipse (circle.reduced (R * (1.0f - f)), 0.8f);
    g.setColour (silver.withAlpha (0.45f));
    g.drawEllipse (circle, 1.2f);

    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawLine (c.x, c.y - R, c.x, c.y + R, 1.0f);
    g.drawLine (c.x - R, c.y, c.x + R, c.y, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    const float d = R * 0.7071f;
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);
    g.drawLine (c.x + d, c.y - d, c.x - d, c.y + d, 1.0f);

    g.setColour (silver);
    g.setFont (medium (14.0f));
    g.drawText ("L", juce::Rectangle<float> (c.x - d - 20.0f, c.y - d - 20.0f, 16.0f, 16.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (c.x + d + 4.0f, c.y - d - 20.0f, 16.0f, 16.0f), juce::Justification::centred, false);
    g.setColour (dim);
    g.setFont (medium (11.0f));
    g.drawText ("M", juce::Rectangle<float> (c.x - 8.0f, c.y - R + 3.0f, 16.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("+S", juce::Rectangle<float> (c.x + R - 22.0f, c.y + 2.0f, 18.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("-S", juce::Rectangle<float> (c.x - R + 4.0f, c.y + 2.0f, 18.0f, 12.0f), juce::Justification::centred, false);

    // ---- points
    const auto& L = hub.getScopeL();
    const auto& Rr = hub.getScopeR();
    const int n = hub.getScopeCount();
    const float gain = hub.getScopeGain() * 0.7071f * R * 0.92f;
    const float dot = isLarge ? 1.6f : 1.35f;

    juce::RectangleList<float> older, newer;
    older.ensureStorageAllocated (n / 2 + 1);
    newer.ensureStorageAllocated (n / 2 + 1);
    for (int i = 0; i < n; ++i)
    {
        float x = (Rr[(size_t) i] - L[(size_t) i]) * gain;
        float y = (L[(size_t) i] + Rr[(size_t) i]) * gain;
        const float len2 = x * x + y * y;
        if (len2 > R * R)
        {
            const float s = R / std::sqrt (len2);
            x *= s; y *= s;
        }
        auto rect = juce::Rectangle<float> (c.x + x - dot * 0.5f, c.y - y - dot * 0.5f, dot, dot);
        (i < n / 2 ? older : newer).addWithoutMerging (rect);
    }
    g.setColour (goldLight.withAlpha (0.20f));
    g.fillRectList (older);
    g.setColour (goldLight.withAlpha (0.45f));
    g.fillRectList (newer);

    if (isLarge || bottom.isEmpty()) return;

    // ---- balance (top) + correlation (bottom)
    const float bal = hub.display.balance;
    auto row1 = bottom.removeFromTop (14.0f);
    drawSmallCaps (g, row1, tr ("Balance") + "  " + (rd.rmsDb[0].load() > -99.f ? formatSigned (bal) + " dB" : juce::String ("--")), silver, 11.0f);
    drawSmallCaps (g, row1, tr ("Width") + "  " + juce::String (juce::roundToInt (hub.display.width)) + " %",
                   silver, 11.0f, juce::Justification::centredRight);
    bottom.removeFromTop (4.0f);
    viewhelpers::drawBalanceBar (g, bottom.removeFromTop (12.0f), hub.balanceSmooth);
    bottom.removeFromTop (6.0f);

    const float corr = hub.display.corr;
    auto row = bottom.removeFromTop (16.0f);
    drawSmallCaps (g, row, "Correlation", dim, 11.0f);
    g.setColour (corr < alertThr ? alert : text);
    g.setFont (medium (13.5f));
    g.drawText (formatSigned (corr, 2), row, juce::Justification::centredRight, false);
    viewhelpers::drawCorrelationBar (g, bottom.removeFromTop (12.0f).reduced (2.0f, 1.0f), hub.corrSmooth, 1.0f /* no arrow */, alertThr);
}

void VectorscopeView::mouseMove (const juce::MouseEvent& e)
{
    const bool o = onClose != nullptr && closeArea().contains (e.position);
    setMouseCursor (o ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setOverClose (o);
}

void VectorscopeView::mouseUp (const juce::MouseEvent& e)
{
    if (onClose && closeArea().contains (e.position)) onClose();
}

//==============================================================================
//  VU METER (classic analog, like Process.Audio Decibel's)
//==============================================================================
void VuMeterView::drawMeter (juce::Graphics& g, juce::Rectangle<float> r, int c, const char* label)
{
    // classic VU proportions (wider than tall), centred in the space
    r = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), r.getWidth() * 0.86f));
    // bezel + warm backlit face
    g.setColour (juce::Colour (0xff0d0d0f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (gold.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    auto face = r.reduced (5.0f);
    juce::ColourGradient fg (juce::Colour (0xfff7e7b8), face.getCentreX(), face.getY() + face.getHeight() * 0.35f,
                             juce::Colour (0xffc9a45c), face.getCentreX(), face.getBottom() + face.getHeight() * 0.4f, true);
    g.setGradientFill (fg);
    g.fillRoundedRectangle (face, 4.0f);

    // geometry: needle pivot below the face, arc of +/- 47 degrees
    const float rArc = juce::jmin (face.getWidth() * 0.50f, (face.getHeight() - 30.0f) * 0.80f);
    const float R = rArc / 0.80f;
    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() - 8.0f);
    const float a0 = juce::degreesToRadians (-47.0f), a1 = juce::degreesToRadians (47.0f);
    auto angleOf = [&] (float vuDb)
    {
        const float defl = juce::Decibels::decibelsToGain (vuDb) / 1.4125f;      // +3 VU = full scale
        return a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, defl);
    };
    auto pt = [&] (float ang, float rad) { return juce::Point<float> (pivot.x + rad * std::sin (ang), pivot.y - rad * std::cos (ang)); };

    g.saveState();
    g.reduceClipRegion (face.toNearestInt());
    // black scale arc and red zone (0 .. +3)
    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, rArc, rArc, 0.0f, a0, angleOf (0.0f), true);
    g.setColour (juce::Colour (0xff1a1410));
    g.strokePath (arc, juce::PathStrokeType (1.6f));
    juce::Path red;
    red.addCentredArc (pivot.x, pivot.y, rArc + 2.5f, rArc + 2.5f, 0.0f, angleOf (0.0f), a1, true);
    g.setColour (juce::Colour (0xffc8231e));
    g.strokePath (red, juce::PathStrokeType (5.0f));

    // ticks + numbers
    const float marks[] = { -20.f, -10.f, -7.f, -5.f, -3.f, -2.f, -1.f, 0.f, 1.f, 2.f, 3.f };
    g.setFont (medium (juce::jlimit (8.5f, 12.0f, R * 0.085f)));
    for (float m : marks)
    {
        const float ang = angleOf (m);
        const bool redZone = m > 0.0f;
        g.setColour (redZone ? juce::Colour (0xffb51d18) : juce::Colour (0xff1a1410));
        g.drawLine (juce::Line<float> (pt (ang, rArc), pt (ang, rArc + (m == 0.0f || m == -20.f ? 9.0f : 6.0f))), m == 0.0f ? 2.0f : 1.3f);
        const auto tp = pt (ang, rArc + 16.0f);
        const juce::String t = m > 0.0f ? "+" + juce::String ((int) m) : juce::String ((int) std::abs (m));
        g.drawText (t, juce::Rectangle<float> (tp.x - 14.0f, tp.y - 7.0f, 28.0f, 14.0f), juce::Justification::centred, false);
    }
    // minor ticks
    g.setColour (juce::Colour (0xff1a1410).withAlpha (0.7f));
    for (float m : { -15.f, -8.f, -6.f, -4.f, -2.5f, -1.5f, -0.5f })
    {
        const float ang = angleOf (m);
        g.drawLine (juce::Line<float> (pt (ang, rArc), pt (ang, rArc + 3.5f)), 1.0f);
    }
    // percent arc (inner), like classic VU faces
    g.setFont (regular (juce::jlimit (7.0f, 9.0f, R * 0.06f)));
    g.setColour (juce::Colour (0xff1a1410).withAlpha (0.6f));
    for (int pc : { 0, 20, 40, 60, 80, 100 })
    {
        const float ang = a0 + (a1 - a0) * (float) pc / 100.0f * 0.708f;
        g.drawLine (juce::Line<float> (pt (ang, rArc - 6.0f), pt (ang, rArc - 2.0f)), 0.8f);
    }

    g.setColour (juce::Colour (0xff1a1410));
    g.setFont (medium (juce::jlimit (14.0f, 22.0f, R * 0.17f), 0.06f));
    g.drawText ("VU", juce::Rectangle<float> (pivot.x - 30.0f, pivot.y - rArc * 0.62f, 60.0f, rArc * 0.24f), juce::Justification::centred, false);
    g.setFont (medium (11.0f, 0.1f));
    g.setColour (juce::Colour (0xff3a2c1e));
    g.drawText (label, juce::Rectangle<float> (face.getX() + 7.0f, face.getY() + 5.0f, 20.0f, 14.0f), juce::Justification::centredLeft, false);

    // needle (with soft shadow), from the pivot
    const float ang = a0 + (a1 - a0) * juce::jlimit (-0.02f, 1.06f, hub.vuNeedle[c] / 1.4125f);
    const auto tip = pt (ang, rArc + 7.0f), base = pt (ang, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawLine (juce::Line<float> (base.translated (2.0f, 2.0f), tip.translated (2.0f, 2.0f)), 2.0f);
    g.setColour (juce::Colour (0xff111111));
    g.drawLine (juce::Line<float> (base, tip), 1.6f);
    g.setColour (juce::Colour (0xffd8231d));
    g.drawLine (juce::Line<float> (pt (ang, rArc - 6.0f), tip), 1.6f);
    g.setColour (juce::Colour (0xff1a1410));
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (pivot));
    g.restoreState();

    // glass reflection
    juce::ColourGradient glass (juce::Colours::white.withAlpha (0.16f), face.getX(), face.getY(),
                                juce::Colours::transparentWhite, face.getX(), face.getCentreY(), false);
    g.setGradientFill (glass);
    g.fillRoundedRectangle (face.withHeight (face.getHeight() * 0.5f), 4.0f);

    // peak LED (top right of the face)
    const bool pk = hub.vuPeakAge[c] < 1.0;
    auto led = juce::Rectangle<float> (face.getRight() - 15.0f, face.getY() + 6.0f, 9.0f, 9.0f);
    if (pk) { g.setColour (juce::Colour (0xffff2a20).withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
    g.setColour (pk ? juce::Colour (0xffff3b30) : juce::Colour (0xff5a1612));
    g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (pk ? 0.7f : 0.2f));
    g.fillEllipse (led.reduced (2.5f).translated (-1.0f, -1.0f));
    g.setColour (juce::Colour (0xff3a2c1e));
    g.setFont (medium (8.5f, 0.1f));
    g.drawText ("PEAK", juce::Rectangle<float> (led.getX() - 32.0f, led.getY() - 1.0f, 30.0f, 11.0f), juce::Justification::centredRight, false);
}

void VuMeterView::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (12.0f, 8.0f);
    drawPanelTitle (g, b.removeFromTop (28.0f), "VU Meter");
    auto foot = b.removeFromBottom (20.0f);
    const float gap = 8.0f;
    const float w = (b.getWidth() - gap) * 0.5f;
    drawMeter (g, b.withWidth (w), 0, "L");
    drawMeter (g, b.withTrimmedLeft (w + gap), 1, "R");

    const auto ref = hub.processor.vuReference.load();
    const auto txt = "0 VU = " + juce::String (ref, 0) + " dBFS";
    g.setFont (medium (11.5f, 0.05f));
    const float tw = theme::textWidth (medium (11.5f, 0.05f), txt) + 16.0f;
    calArea = juce::Rectangle<float> (tw, 16.0f).withCentre (foot.getCentre());
    g.setColour (gold.withAlpha (0.12f));
    g.fillRoundedRectangle (calArea, 4.0f);
    g.setColour (goldLight);
    g.drawText (txt, calArea, juce::Justification::centred, false);
}

void VuMeterView::mouseUp (const juce::MouseEvent& e)
{
    if (! calArea.contains (e.position)) return;
    // cycle the usual calibrations
    static const float refs[] = { -24.f, -22.f, -20.f, -18.f, -16.f, -14.f, -12.f };
    const float cur = hub.processor.vuReference.load();
    int i = 0;
    while (i < 7 && refs[i] <= cur + 0.01f) ++i;
    hub.processor.vuReference = refs[i % 7];
    repaint();
}

//==============================================================================
//  4-BAND CORRELATION
//==============================================================================
void BandCorrelationView::mouseUp (const juce::MouseEvent& e)
{
    if (onToggleScope && restoreArea().contains (e.position)) onToggleScope();
}

void BandCorrelationView::mouseMove (const juce::MouseEvent& e)
{
    const bool o = onToggleScope != nullptr && restoreArea().contains (e.position);
    setMouseCursor (o ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (o != overRestore) { overRestore = o; repaint(); }
}

void BandCorrelationView::paint (juce::Graphics& g)
{
    const viewhelpers::PixelGridScope pixelGridScope (*this);
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    drawPanelTitle (g, b.removeFromTop (26.0f), "4-Band Correlation", juce::Justification::centred);
    if (onToggleScope)
    {
        // small +/- in a thin rounded square: "+" = make this panel big (closes the vectorscope),
        // "-" = make it small again (brings the vectorscope back)
        const auto r = restoreArea();
        if (overRestore) { g.setColour (gold.withAlpha (0.12f)); g.fillRoundedRectangle (r, 4.0f); }
        g.setColour (overRestore ? gold : dim.withAlpha (0.85f));
        const auto c0 = r.getCentre();
        const auto sq = juce::Rectangle<float> (14.0f, 14.0f).withCentre (c0);
        g.drawRoundedRectangle (sq, 3.0f, 1.0f);
        g.drawLine (c0.x - 3.5f, c0.y, c0.x + 3.5f, c0.y, 1.2f);
        if (! expanded) g.drawLine (c0.x, c0.y - 3.5f, c0.x, c0.y + 3.5f, 1.2f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (b.getX(), b.getY() + 2.0f, b.getWidth(), 1.0f);
    b.removeFromTop (8.0f);

    auto& rd = hub.readings;
    const auto edges = bandEdges (hub.processor.getState());
    const float alertThr = param (ParamIDs::corrAlert);

    auto msRow = b.removeFromBottom (22.0f);
    auto axis = b.removeFromBottom (24.0f);

    const float rowH = b.getHeight() / 4.0f;
    const float nameW = juce::jmin (112.0f, b.getWidth() * 0.34f);
    const float valueW = 54.0f;
    float barX0 = 0, barX1 = 0;

    for (int i = 0; i < 4; ++i)
    {
        auto row = b.removeFromTop (rowH);
        auto name = row.removeFromLeft (nameW);
        auto val = row.removeFromRight (valueW);
        auto bar = row.reduced (6.0f, 0.0f).withSizeKeepingCentre (row.getWidth() - 12.0f, 20.0f);
        barX0 = bar.getX(); barX1 = bar.getRight();

        const float v = hub.display.band[i];
        const float vmin = rd.bandMinCorrelation[(size_t) i].load();
        const bool isAlert = v < alertThr;

        g.setColour (text);
        const auto nameText = viewhelpers::bandName (i);
        g.setFont (medium (theme::textWidth (medium (15.0f, 0.03f), nameText) > nameW - 2.0f ? 13.0f : 15.0f, 0.03f));
        g.drawText (nameText, name.withTrimmedBottom (name.getHeight() * 0.45f), juce::Justification::bottomLeft, false);
        g.setColour (silver);
        g.setFont (medium (13.5f, 0.02f));
        g.drawText (rangeText (edges[(size_t) i], edges[(size_t) i + 1]), name.withTrimmedTop (name.getHeight() * 0.55f), juce::Justification::topLeft, false);

        juce::ignoreUnused (vmin);
        viewhelpers::drawCorrelationBar (g, bar, hub.bandSmooth[i], 1.0f /* no arrows */, alertThr, false, 19.0f);

        g.setColour (isAlert ? alert : text);
        g.setFont (regular (21.0f));
        g.drawText (formatSigned (v, 2), val, juce::Justification::centredRight, false);
    }

    // axis
    g.setColour (faint);
    const auto barR = juce::Rectangle<float>::leftTopRightBottom (barX0, 0.0f, barX1, 1.0f);
    const float ax0 = viewhelpers::ledTrackX (barR, -1.0f), ax1 = viewhelpers::ledTrackX (barR, 1.0f);
    g.fillRect (ax0, axis.getY() + 6.0f, ax1 - ax0, 1.0f);
    g.setFont (regular (11.5f));
    for (float t : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
    {
        const float x = viewhelpers::ledTrackX (barR, t);   // same mapping as the LED marker
        g.setColour (faint);
        g.fillRect (x - 0.5f, axis.getY() + 3.0f, 1.0f, 7.0f);
        if (std::abs (std::abs (t) - 0.5f) < 0.01f) continue;
        g.setColour (dim);
        g.drawText (std::abs (t) < 0.01f ? juce::String ("0") : formatSigned (t, 1), juce::Rectangle<float> (x - 20.0f, axis.getY() + 10.0f, 40.0f, 13.0f), juce::Justification::centred, false);
    }

    // mid / side
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (msRow.getX(), msRow.getY(), msRow.getWidth(), 1.0f);
    auto half = msRow.withTrimmedTop (5.0f);
    auto leftHalf = half.removeFromLeft (half.getWidth() * 0.5f);
    drawSmallCaps (g, leftHalf, "Mid  " + formatLevel (hub.display.mid) + " dBFS", silver, 11.5f);
    drawSmallCaps (g, half, "Side  " + formatLevel (hub.display.side) + " dBFS", silver, 11.5f, juce::Justification::centredRight);
}

//==============================================================================
//  SPECTRUM
//==============================================================================
SpectrumView::SpectrumView (AnalysisHub& h, bool large) : HubView (h), isLarge (large)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

juce::Rectangle<float> SpectrumView::plotArea() const
{
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    b.removeFromTop (32.0f);
    b.removeFromBottom (22.0f);
    b.removeFromLeft (30.0f);
    return b;
}

float SpectrumView::freqToX (float f, juce::Rectangle<float> p) const
{
    return p.getX() + p.getWidth() * std::log (f / minHz) / std::log (maxHz / minHz);
}

float SpectrumView::xToFreq (float x, juce::Rectangle<float> p) const
{
    return minHz * std::pow (maxHz / minHz, (x - p.getX()) / p.getWidth());
}

float SpectrumView::dbToY (float db, juce::Rectangle<float> p) const
{
    return juce::jmap (db, topDb, bottomDb, p.getY(), p.getBottom());
}

void SpectrumView::buildCurve (const std::vector<float>& pwr, juce::Rectangle<float> p, std::vector<float>& out) const
{
    const int n = juce::jmax (16, (int) (p.getWidth() / 1.5f));
    out.resize ((size_t) n);
    static constexpr double fractions[] = { 0.0, 1.0 / 12.0, 1.0 / 6.0, 1.0 / 3.0 };
    const int sm = juce::jlimit (0, 3, (int) param (ParamIDs::specSmoothing));
    const double pixelOct = std::log2 (maxHz / minHz) / n;
    const double oct = juce::jmax (fractions[sm], pixelOct);
    const float slope = param (ParamIDs::specSlope);
    const double sr = hub.getSampleRate();

    for (int i = 0; i < n; ++i)
    {
        const float f = minHz * std::pow (maxHz / minHz, (float) i / (float) (n - 1));
        out[(size_t) i] = (f < sr * 0.5f) ? AnalysisHub::bandLevelDb (pwr, sr, f, oct) + slope * std::log2 (f / 1000.0f) : -200.0f;
    }
}

void SpectrumView::mouseMove (const juce::MouseEvent& e) { mousePos = e.position; }
void SpectrumView::mouseExit (const juce::MouseEvent&)   { mousePos = { -1.f, -1.f }; }

void SpectrumView::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto full = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    auto titleRow = full.removeFromTop (28.0f);
    const auto p = plotArea();

    // ---- title + legend
    {
        auto t = titleRow;
        juce::Path icon;
        const float ix = t.getX() + 1.0f, iy = t.getCentreY();
        icon.startNewSubPath (ix, iy + 3.0f);
        icon.lineTo (ix + 3.0f, iy - 4.0f);
        icon.lineTo (ix + 6.0f, iy + 5.0f);
        icon.lineTo (ix + 9.0f, iy - 1.0f);
        icon.lineTo (ix + 12.0f, iy + 1.0f);
        g.setColour (silver);
        g.strokePath (icon, juce::PathStrokeType (1.2f));
        drawPanelTitle (g, t.withTrimmedLeft (20.0f), "Spectrum Analyzer");
    }

    const int mode = juce::jlimit (0, 2, (int) param (ParamIDs::specMode));
    {
        auto lg = titleRow.removeFromRight (isLarge ? 260.0f : 190.0f);
        g.setFont (medium (13.5f));
        auto item = [&] (const juce::String& s, juce::Colour c)
        {
            auto r = lg.removeFromRight (theme::textWidth (medium (13.5f), tr (s)) + 24.0f);
            g.setColour (c);
            g.fillEllipse (r.getX() + 4.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
            g.setColour (silver);
            g.drawText (tr (s), r.withTrimmedLeft (17.0f), juce::Justification::centredLeft, false);
        };
        if (mode == 0)      { item ("R", juce::Colour (0xffdedfe3)); item ("L", gold); }
        else if (mode == 1) { item ("SIDE", gold); item ("MID", juce::Colour (0xffdedfe3)); }
        else                { item ("SUM", juce::Colour (0xffdedfe3)); }
        g.setColour (faint);
        g.setFont (regular (12.0f));
        g.drawText (juce::String (param (ParamIDs::specSlope), 1) + " dB/oct", lg, juce::Justification::centredRight, false);
    }

    // ---- grid
    drawWell (g, p.expanded (1.0f));
    static const float majors[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    static const float minors[] = { 30, 40, 60, 70, 80, 90, 300, 400, 600, 700, 800, 900, 3000, 4000, 6000, 7000, 8000, 9000 };
    g.setColour (grid);
    for (float f : minors) g.fillRect (freqToX (f, p) - 0.5f, p.getY(), 1.0f, p.getHeight());
    for (float db = topDb; db >= bottomDb; db -= 12.0f) g.fillRect (p.getX(), dbToY (db, p) - 0.5f, p.getWidth(), 1.0f);
    g.setColour (gridHi);
    for (float f : majors) g.fillRect (freqToX (f, p) - 0.5f, p.getY(), 1.0f, p.getHeight());

    g.setFont (regular (12.5f));
    g.setColour (dim);
    for (float f : majors)
    {
        const float x = freqToX (f, p);
        g.drawText (formatHz (f), juce::Rectangle<float> (x - 22.0f, p.getBottom() + 4.0f, 44.0f, 16.0f), juce::Justification::centred, false);
    }
    for (float db = topDb; db > bottomDb; db -= 12.0f)
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (p.getX() - 34.0f, dbToY (db, p) - 7.0f, 28.0f, 14.0f), juce::Justification::centredRight, false);

    // ---- curves
    const AnalysisHub::Curve ca = mode == 0 ? AnalysisHub::left : (mode == 1 ? AnalysisHub::side : AnalysisHub::sum);
    const AnalysisHub::Curve cb = mode == 0 ? AnalysisHub::right : (mode == 1 ? AnalysisHub::mid : AnalysisHub::sum);
    buildCurve (hub.getPower (cb), p, curveB);
    if (mode != 2) buildCurve (hub.getPower (ca), p, curveA);

    const int n = (int) curveB.size();
    if ((int) peakCurve.size() != n) peakCurve.assign ((size_t) n, -200.0f);
    for (int i = 0; i < n; ++i)
    {
        const float v = mode != 2 ? juce::jmax (curveA[(size_t) i], curveB[(size_t) i]) : curveB[(size_t) i];
        peakCurve[(size_t) i] = v >= peakCurve[(size_t) i] ? v : peakCurve[(size_t) i] - 0.25f;
    }

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (p.toNearestInt());

    auto makePath = [&] (const std::vector<float>& c, bool closed)
    {
        juce::Path path;
        for (int i = 0; i < n; ++i)
        {
            const float x = p.getX() + p.getWidth() * (float) i / (float) (n - 1);
            const float y = dbToY (juce::jlimit (bottomDb - 6.0f, topDb + 6.0f, c[(size_t) i]), p);
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        if (closed)
        {
            path.lineTo (p.getRight(), p.getBottom() + 2.0f);
            path.lineTo (p.getX(), p.getBottom() + 2.0f);
            path.closeSubPath();
        }
        return path;
    };

    // peak curve
    {
        auto pk = makePath (peakCurve, false);
        juce::Path dashed;
        const float dash[] = { 2.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, pk, dash, 2);
        g.setColour (silver.withAlpha (0.28f));
        g.fillPath (dashed);
    }

    const juce::Colour silverLine (0xffdedfe3);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), 0, p.getY(), juce::Colours::white.withAlpha (0.02f), 0, p.getBottom(), false));
    g.fillPath (makePath (curveB, true));
    g.setColour (silverLine.withAlpha (0.85f));
    g.strokePath (makePath (curveB, false), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved));

    if (mode != 2)
    {
        g.setGradientFill (juce::ColourGradient (gold.withAlpha (0.10f), 0, p.getY(), gold.withAlpha (0.0f), 0, p.getBottom(), false));
        g.fillPath (makePath (curveA, true));
        g.setColour (gold.withAlpha (0.95f));
        g.strokePath (makePath (curveA, false), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved));
    }

    // ---- hover readout
    if (p.contains (mousePos))
    {
        const float f = xToFreq (mousePos.x, p);
        const int idx = juce::jlimit (0, n - 1, juce::roundToInt ((mousePos.x - p.getX()) / p.getWidth() * (float) (n - 1)));
        const float lvl = mode != 2 ? juce::jmax (curveA[(size_t) idx], curveB[(size_t) idx]) : curveB[(size_t) idx];
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRect (mousePos.x - 0.5f, p.getY(), 1.0f, p.getHeight());

        const juce::String s = (f >= 1000.0f ? juce::String (f / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz")
                               + "   " + noteName (f) + "   " + juce::String (lvl, 1) + " dB";
        const float w = theme::textWidth (medium (13.0f), s) + 18.0f;
        auto box = juce::Rectangle<float> (mousePos.x + 10.0f, p.getY() + 8.0f, w, 22.0f);
        if (box.getRight() > p.getRight()) box.setX (mousePos.x - w - 10.0f);
        g.setColour (juce::Colour (0xee141416));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (borderHi);
        g.drawRoundedRectangle (box, 4.0f, 1.0f);
        g.setColour (text);
        g.setFont (medium (13.0f));
        g.drawText (s, box, juce::Justification::centred, false);
    }
}

//==============================================================================
//  TONAL BALANCE
//==============================================================================
TonalBalanceView::TonalBalanceView (AnalysisHub& h, bool large) : HubView (h), isLarge (large)
{
    genreBox.addItemList (hub.processor.getState().getParameter (ParamIDs::genre)->getAllValueStrings(), 1);
    genreBox.setTooltip ("Genre reference curve for the tonal balance");
    addAndMakeVisible (genreBox);
    genreAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (hub.processor.getState(), ParamIDs::genre, genreBox);
}

TonalBalanceView::~TonalBalanceView() = default;

void TonalBalanceView::resized()
{
    auto b = getLocalBounds().reduced (14, 10);
    genreBox.setVisible (isLarge || getWidth() >= 290);   // narrow slot: genre is chosen on the Tonal Balance page
    genreBox.setBounds (b.removeFromTop (28).removeFromRight (isLarge ? 190 : 140).reduced (0, 2));
}

juce::Rectangle<float> TonalBalanceView::plotArea() const
{
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    b.removeFromTop (36.0f);
    b.removeFromBottom (24.0f);
    b.removeFromLeft (28.0f);
    return b;
}

float TonalBalanceView::liveLevelAt (AnalysisHub& h, float f)
{
    return rawTonal (h, f) - tonalReference (h);
}

std::array<float, 4> TonalBalanceView::computeDeviation (AnalysisHub& h, bool& valid)
{
    std::array<float, 4> dev {};
    valid = h.hasLongTermData();
    if (! valid) return dev;
    const auto edges = bandEdges (h.processor.getState());
    const int genre = (int) h.processor.getState().getRawParameterValue (ParamIDs::genre)->load();
    const float ref = tonalReference (h);
    for (int bnd = 0; bnd < 4; ++bnd)
    {
        const float lo = juce::jmax (25.0f, edges[(size_t) bnd]), hi = juce::jmin (16000.0f, edges[(size_t) bnd + 1]);
        float sum = 0.0f;
        constexpr int n = 12;
        for (int i = 0; i < n; ++i)
        {
            const float f = lo * std::pow (hi / lo, ((float) i + 0.5f) / (float) n);
            sum += (rawTonal (h, f) - ref) - viewhelpers::tonalTargetAt (genre, f);
        }
        dev[(size_t) bnd] = sum / (float) n;
    }
    return dev;
}

void TonalBalanceView::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    drawPanelTitle (g, b.removeFromTop (28.0f), "Tonal Balance");
    const auto p = plotArea();
    const int genre = (int) param (ParamIDs::genre);
    const auto edges = bandEdges (hub.processor.getState());

    auto xOf = [&] (float f) { return p.getX() + p.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
    auto yOf = [&] (float db) { return juce::jmap (juce::jlimit (-rangeDb, rangeDb, db), rangeDb, -rangeDb, p.getY(), p.getBottom()); };

    drawWell (g, p.expanded (1.0f));

    // grid
    g.setFont (regular (12.0f));
    for (float db : { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f })
    {
        g.setColour (std::abs (db) < 0.01f ? gridHi.brighter (0.2f) : grid);
        g.fillRect (p.getX(), yOf (db) - 0.5f, p.getWidth(), 1.0f);
        g.setColour (dim);
        g.drawText (std::abs (db) < 0.01f ? juce::String ("0") : formatSigned (db, 0), juce::Rectangle<float> (p.getX() - 32.0f, yOf (db) - 7.0f, 27.0f, 14.0f),
                    juce::Justification::centredRight, false);
    }

    // target range
    const int n = juce::jmax (32, (int) (p.getWidth() / 3.0f));
    juce::Path upper, lower, band;
    std::vector<float> lo ((size_t) n), hi ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (float) (n - 1));
        float tol = 3.0f;
        const float t = viewhelpers::tonalTargetAt (genre, f, &tol);
        hi[(size_t) i] = t + tol;
        lo[(size_t) i] = t - tol;
        const float x = xOf (f);
        if (i == 0) { upper.startNewSubPath (x, yOf (hi[0])); lower.startNewSubPath (x, yOf (lo[0])); band.startNewSubPath (x, yOf (hi[0])); }
        else { upper.lineTo (x, yOf (hi[(size_t) i])); lower.lineTo (x, yOf (lo[(size_t) i])); band.lineTo (x, yOf (hi[(size_t) i])); }
    }
    for (int i = n - 1; i >= 0; --i)
        band.lineTo (xOf (20.0f * std::pow (1000.0f, (float) i / (float) (n - 1))), yOf (lo[(size_t) i]));
    band.closeSubPath();

    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f), 0, p.getY(), juce::Colours::white.withAlpha (0.06f), 0, p.getBottom(), false));
    g.fillPath (band);
    g.setColour (silver.withAlpha (0.30f));
    g.strokePath (upper, juce::PathStrokeType (1.0f));
    g.strokePath (lower, juce::PathStrokeType (1.0f));

    // band separators + labels
    static const char* labels[] = { "BASS", "LOW MID", "HIGH MID", "HIGH" };
    static const char* shortLabels[] = { "BASS", "LO-MID", "HI-MID", "HIGH" };
    bool devValid = false;
    const auto dev = computeDeviation (hub, devValid);
    for (int bnd = 0; bnd < 4; ++bnd)
    {
        if (bnd > 0) drawDashedVLine (g, xOf (edges[(size_t) bnd]), p.getY(), p.getBottom(), juce::Colours::white.withAlpha (0.18f));
        const float xa = xOf (juce::jmax (20.0f, edges[(size_t) bnd])), xb = xOf (juce::jmin (20000.0f, edges[(size_t) bnd + 1]));
        auto lab = juce::Rectangle<float> (xa, p.getBottom() + 5.0f, xb - xa, 16.0f);
        const bool flagged = devValid && std::abs (dev[(size_t) bnd]) > 2.0f;
        const juce::String arrow = flagged ? (dev[(size_t) bnd] > 0 ? juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xb2"))
                                                                    : juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbc")))
                                           : juce::String();
        const auto f = medium (12.5f, 0.05f);
        juce::String s = tr (labels[bnd]) + arrow;
        if (theme::textWidth (f, s) > lab.getWidth() - 4.0f) s = tr (shortLabels[bnd]) + arrow;
        if (theme::textWidth (f, s) > lab.getWidth() - 4.0f) s = tr (shortLabels[bnd]);
        g.setColour (flagged ? goldLight : silver);
        g.setFont (f);
        g.drawText (s, lab, juce::Justification::centred, false);
    }

    // live curve
    if (! hub.hasLongTermData())
    {
        g.setColour (dim);
        g.setFont (regular (14.0f));
        g.drawText (tr ("Waiting for audio..."), p, juce::Justification::centred, false);
        return;
    }

    const float ref = tonalReference (hub);
    juce::Path live;
    std::vector<juce::Point<float>> pts ((size_t) n);
    std::vector<bool> outside ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (float) (n - 1));
        const float v = (f < hub.getSampleRate() * 0.5f) ? rawTonal (hub, f) - ref : -rangeDb;
        pts[(size_t) i] = { xOf (f), yOf (v) };
        outside[(size_t) i] = v > hi[(size_t) i] || v < lo[(size_t) i];
        if (i == 0) live.startNewSubPath (pts[0]); else live.lineTo (pts[(size_t) i]);
    }

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (p.toNearestInt());
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.strokePath (live, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xfff3f3f5));
    g.strokePath (live, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // highlight out-of-range segments in gold
    juce::Path out;
    for (int i = 1; i < n; ++i)
        if (outside[(size_t) i] && outside[(size_t) i - 1])
        {
            out.startNewSubPath (pts[(size_t) i - 1]);
            out.lineTo (pts[(size_t) i]);
        }
    g.setColour (gold);
    g.strokePath (out, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
//  CORRELATION HISTORY
//==============================================================================
void CorrelationHistoryView::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    auto title = b.removeFromTop (28.0f);
    drawPanelTitle (g, title, "Correlation & Width History");
    {
        auto lg = title.removeFromRight (230.0f);
        g.setFont (medium (13.0f));
        auto item = [&] (const juce::String& s, juce::Colour c)
        {
            auto r = lg.removeFromRight (theme::textWidth (medium (13.0f), tr (s)) + 30.0f);
            g.setColour (c);
            g.fillRect (r.getX() + 4.0f, r.getCentreY() - 1.0f, 14.0f, 2.0f);
            g.setColour (silver);
            g.drawText (tr (s), r.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false);
        };
        item ("WIDTH", gold.withAlpha (0.8f));
        item ("CORRELATION", juce::Colour (0xffe5e5e8));
    }

    auto p = b.withTrimmedLeft (34.0f).withTrimmedRight (42.0f).withTrimmedBottom (20.0f).withTrimmedTop (4.0f);
    drawWell (g, p.expanded (1.0f));
    const float alertThr = param (ParamIDs::corrAlert);
    auto yC = [&] (float v) { return juce::jmap (v, 1.0f, -1.0f, p.getY(), p.getBottom()); };
    auto yW = [&] (float w) { return juce::jmap (juce::jlimit (0.0f, 200.0f, w), 200.0f, 0.0f, p.getY(), p.getBottom()); };

    // negative zone
    g.setColour (alert.withAlpha (0.05f));
    g.fillRect (p.withTop (yC (juce::jmin (0.0f, alertThr))));

    g.setFont (regular (12.0f));
    for (float v : { 1.0f, 0.5f, 0.0f, -0.5f, -1.0f })
    {
        g.setColour (std::abs (v) < 0.01f ? gridHi.brighter (0.2f) : grid);
        g.fillRect (p.getX(), yC (v) - 0.5f, p.getWidth(), 1.0f);
        g.setColour (dim);
        g.drawText (std::abs (v) < 0.01f ? juce::String ("0") : formatSigned (v, 1), juce::Rectangle<float> (p.getX() - 38.0f, yC (v) - 7.0f, 32.0f, 14.0f), juce::Justification::centredRight, false);
        g.setColour (goldDark.brighter (0.3f));
        g.drawText (juce::String (juce::roundToInt ((v + 1.0f) * 100.0f)) + "%", juce::Rectangle<float> (p.getRight() + 5.0f, yC (v) - 7.0f, 38.0f, 14.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (dim);
    for (int s = 0; s <= 20; s += 5)
    {
        const float x = p.getRight() - p.getWidth() * (float) s / 20.0f;
        g.setColour (grid);
        g.fillRect (x - 0.5f, p.getY(), 1.0f, p.getHeight());
        g.setColour (dim);
        g.drawText (s == 0 ? tr ("now") : "-" + juce::String (s) + "s", juce::Rectangle<float> (x - 24.0f, p.getBottom() + 4.0f, 48.0f, 14.0f), juce::Justification::centred, false);
    }

    const int N = AnalysisHub::historyLength;
    juce::Path pc, pw;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (hub.historyPos + 1 + i) % N;
        const float x = p.getX() + p.getWidth() * (float) i / (float) (N - 1);
        const float yc = yC (hub.correlationHistory[idx]), yw = yW (hub.widthHistory[idx]);
        if (i == 0) { pc.startNewSubPath (x, yc); pw.startNewSubPath (x, yw); }
        else { pc.lineTo (x, yc); pw.lineTo (x, yw); }
    }
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (p.toNearestInt());
    g.setColour (gold.withAlpha (0.75f));
    g.strokePath (pw, juce::PathStrokeType (1.3f));
    g.setColour (juce::Colour (0xffe5e5e8));
    g.strokePath (pc, juce::PathStrokeType (1.6f));
}

//==============================================================================
//  STEREO STATS
//==============================================================================
void StereoStatsView::paint (juce::Graphics& g)
{
    const viewhelpers::PixelGridScope pixelGridScope (*this);
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (18.0f, 10.0f);
    drawPanelTitle (g, b.removeFromTop (28.0f), "Stereo Image");
    auto& rd = hub.readings;
    const float alertThr = param (ParamIDs::corrAlert);
    const float corr = hub.display.corr;

    b.removeFromTop (6.0f);
    auto big = b.removeFromTop (54.0f);
    drawSmallCaps (g, big.removeFromTop (14.0f), "Correlation", dim, 11.5f);
    g.setColour (corr < alertThr ? alert : text);
    g.setFont (regular (36.0f));
    g.drawText (formatSigned (corr, 2), big, juce::Justification::centredLeft, false);
    const float mn = rd.minCorrelation.load();
    drawSmallCaps (g, big, tr ("Min") + "  " + (mn < 0.999f ? formatSigned (mn, 2) : juce::String ("--")), mn < alertThr ? alert : silver,
                   12.0f, juce::Justification::centredRight);
    viewhelpers::drawCorrelationBar (g, b.removeFromTop (14.0f).reduced (1.0f, 1.0f), hub.corrSmooth, mn, alertThr);
    b.removeFromTop (16.0f);

    const float m = hub.display.mid, s = hub.display.side;
    const float bal = hub.display.balance;
    struct Row { juce::String name, value; };
    const Row rows[] = {
        { "Stereo Width", juce::String (juce::roundToInt (hub.display.width)) + " %" },
        { "Mid RMS", formatLevel (m) + " dBFS" },
        { "Side RMS", formatLevel (s) + " dBFS" },
        { "Side / Mid", (m > -99.f && s > -99.f) ? formatSigned (s - m) + " dB" : juce::String ("--") },
        { "Balance L / R", rd.rmsDb[0].load() > -99.f ? formatSigned (bal) + " dB" : juce::String ("--") },
    };
    const float rh = juce::jmin (34.0f, b.getHeight() / 5.0f);
    for (auto& row : rows)
    {
        auto r = b.removeFromTop (rh);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        drawSmallCaps (g, r, row.name, silver, 12.0f);
        g.setColour (text);
        g.setFont (medium (17.0f));
        g.drawText (row.value, r, juce::Justification::centredRight, false);
    }
}

//==============================================================================
//  INSIGHT PANEL
//==============================================================================
namespace
{
juce::String mmss (double s)
{
    const int t = (int) s;
    return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
}
}

void InsightPanel::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (14.0f, 10.0f);
    switch (mode)
    {
        case Mode::loudnessHistory:
            drawPanelTitle (g, b.removeFromTop (28.0f), "Loudness History");
            drawHistory (g, b);
            break;
        case Mode::punch:
            drawPanelTitle (g, b.removeFromTop (28.0f), "Punch & Dynamics");
            drawPunch (g, b);
            break;
        case Mode::peaksLog:
            drawPanelTitle (g, b.removeFromTop (28.0f), "Peaks & Clips");
            drawPeaksLog (g, b);
            break;
    }
}

void InsightPanel::drawHistory (juce::Graphics& g, juce::Rectangle<float> area)
{
    auto legend = area.removeFromTop (16.0f);
    auto p = area.withTrimmedLeft (26.0f).withTrimmedBottom (14.0f);
    drawWell (g, p.expanded (1.0f));

    constexpr float top = -6.0f, bottom = -30.0f;
    auto yOf = [&] (float db) { return juce::jmap (juce::jlimit (bottom, top, db), top, bottom, p.getY(), p.getBottom()); };

    g.setFont (regular (10.5f));
    for (int db = -6; db > -30; db -= 6)
    {
        const float y = yOf ((float) db);
        g.setColour (grid);
        g.fillRect (p.getX(), y, p.getWidth(), 1.0f);
        g.setColour (dim);
        g.drawText (juce::String (db), juce::Rectangle<float> (area.getX() - 2.0f, y - 6.0f, 24.0f, 12.0f), juce::Justification::centredRight, false);
    }

    // time axis: 30 s window while short, then up to 3 minutes
    const int n = hub.loudHistoryCount;
    const int window = juce::jlimit (300, AnalysisHub::loudHistoryLength, ((n + 299) / 300) * 300);
    for (int s = 0; s <= window / 10; s += window >= 1200 ? 60 : (window >= 600 ? 30 : 10))
    {
        const float x = p.getRight() - p.getWidth() * (float) s * 10.0f / (float) window;
        g.setColour (grid);
        g.fillRect (x, p.getY(), 1.0f, p.getHeight());
        g.setColour (dim);
        g.drawText (s == 0 ? tr ("now") : "-" + juce::String (s) + "s",
                    juce::Rectangle<float> (x - 20.0f, p.getBottom() + 1.0f, 40.0f, 13.0f), juce::Justification::centred, false);
    }

    // target line
    const float target = hub.processor.getTargetLufs();
    {
        const float y = yOf (target);
        juce::Path dash;
        dash.startNewSubPath (p.getX(), y);
        dash.lineTo (p.getRight(), y);
        const float pattern[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dash, dash, pattern, 2);
        g.setColour (gold.withAlpha (0.8f));
        g.fillPath (dash);
    }

    auto curve = [&] (const float* data, juce::Colour c, float width, bool fill)
    {
        if (n < 2) return;
        juce::Path path;
        bool started = false;
        for (int i = n - 1; i >= 0; --i)
        {
            const int idx = (hub.loudHistoryPos - i + AnalysisHub::loudHistoryLength) % AnalysisHub::loudHistoryLength;
            const float x = p.getRight() - p.getWidth() * (float) i / (float) window;
            const float y = yOf (data[idx]);
            if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
        }
        if (fill)
        {
            juce::Path f (path);
            f.lineTo (p.getRight(), p.getBottom());
            f.lineTo (p.getRight() - p.getWidth() * (float) (n - 1) / (float) window, p.getBottom());
            f.closeSubPath();
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.22f), 0, p.getY(), c.withAlpha (0.02f), 0, p.getBottom(), false));
            g.fillPath (f);
        }
        g.setColour (c);
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    g.saveState();
    g.reduceClipRegion (p.toNearestInt());
    curve (hub.momentaryHistory10, silver.withAlpha (0.45f), 1.0f, false);
    curve (hub.shortTermHistory, gold, 1.8f, true);
    g.restoreState();

    // legend (narrow panel: smaller text, no target label)
    const bool narrow = getWidth() < 260;
    const auto lf = medium (narrow ? 10.0f : 11.0f, narrow ? 0.03f : 0.06f);
    g.setFont (lf);
    legend.removeFromLeft (narrow ? 22.0f : 26.0f);
    auto item = [&] (const juce::String& s, juce::Colour c)
    {
        const auto label = lang::upper (tr (s));
        auto r = legend.removeFromLeft (theme::textWidth (lf, label) + 18.0f);
        g.setColour (c);
        g.fillRect (r.getX(), r.getCentreY() - 1.0f, 12.0f, 2.0f);
        g.drawText (label, r.withTrimmedLeft (16.0f), juce::Justification::centredLeft, false);
        legend.removeFromLeft (narrow ? 8.0f : 16.0f);
    };
    item ("Short-term", gold);
    item ("Momentary", silver);
    if (! narrow)
    {
        // target: dashed mark + value (e.g. "- - -14")
        const auto v = juce::String (target, 0);
        const float tw = theme::textWidth (medium (11.0f, 0.06f), v);
        g.setColour (gold);
        g.drawText (v, legend, juce::Justification::centredRight, false);
        const float x = legend.getRight() - tw - 22.0f, y = legend.getCentreY() - 0.75f;
        g.fillRect (x, y, 5.0f, 1.5f);
        g.fillRect (x + 8.0f, y, 5.0f, 1.5f);
    }
}

void InsightPanel::drawPunch (juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto& rd = hub.processor.getReadings();
    const float st = rd.shortTerm.load();
    const float tp = juce::jmax (hub.truePeak[0].level, hub.truePeak[1].level);
    const bool has = st > -70.f && tp > -100.f;
    const float psr = has ? tp - st : 0.0f;

    const float tpMax = juce::jmax (rd.truePeakMax[0].load(), rd.truePeakMax[1].load());
    const float integrated = rd.integrated.load();
    const bool hasPlr = integrated > -70.f && tpMax > 0.0f;
    const float plr = hasPlr ? juce::Decibels::gainToDecibels (tpMax) - integrated : 0.0f;

    const char* verdict = ! has ? "" : psr < 6.0f ? "Squashed" : psr < 8.0f ? "Loud" : psr < 12.0f ? "Punchy" : "Very dynamic";
    const juce::Colour vc = ! has ? dim : psr < 6.0f ? alert : psr < 8.0f ? goldLight : psr < 12.0f ? good : silver;

    const bool narrow = area.getWidth() < 260.0f;
    auto topRow = area.removeFromTop (58.0f);
    g.setColour (text);
    g.setFont (regular (narrow ? 34.0f : 40.0f));
    g.drawText (has ? juce::String (psr, 1) : juce::String ("--"), topRow.removeFromLeft (narrow ? 80.0f : 110.0f), juce::Justification::centredLeft, false);
    auto right = topRow;
    drawSmallCaps (g, right.removeFromTop (22.0f).withTrimmedTop (6.0f), narrow ? "PSR" : "PSR  (peak / short-term)", dim, 11.0f);
    g.setColour (vc);
    g.setFont (medium (17.0f, 0.06f));
    g.drawText (lang::upper (tr (verdict)), right, juce::Justification::centredLeft, false);

    // gauge 0 ... 20 dB with zones
    area.removeFromTop (8.0f);
    auto gauge = area.removeFromTop (16.0f);
    auto xOf = [&] (float db) { return juce::jmap (juce::jlimit (0.0f, 20.0f, db), 0.0f, 20.0f, gauge.getX(), gauge.getRight()); };
    struct Zone { float from, to; juce::Colour c; };
    const Zone zones[] = { { 0, 6, alert }, { 6, 8, gold }, { 8, 12, good }, { 12, 20, silver } };
    for (auto& z : zones)
    {
        g.setColour (z.c.withAlpha (0.28f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (z.from), gauge.getY(), xOf (z.to), gauge.getBottom()));
    }
    if (has)
    {
        const float x = xOf (psr);
        g.setColour (text);
        g.fillRoundedRectangle (x - 2.0f, gauge.getY() - 4.0f, 4.0f, gauge.getHeight() + 8.0f, 2.0f);
    }
    auto ticks = area.removeFromTop (16.0f);
    g.setColour (dim);
    g.setFont (regular (10.5f));
    for (int db : { 0, 6, 8, 12, 20 })
        g.drawText (juce::String (db), juce::Rectangle<float> (xOf ((float) db) - 12.0f, ticks.getY(), 24.0f, 14.0f), juce::Justification::centred, false);

    // details
    area.removeFromTop (10.0f);
    auto line = [&] (const juce::String& label, const juce::String& value)
    {
        auto r = area.removeFromTop (24.0f);
        drawSmallCaps (g, r, label, silver, 11.5f);
        g.setColour (text);
        g.setFont (medium (15.0f));
        g.drawText (value, r, juce::Justification::centredRight, false);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    };
    line ("PLR  (whole song)", hasPlr ? juce::String (plr, 1) + " LU" : juce::String ("--"));
    line ("Dynamic L / R", hub.dynActive[0] || hub.dynActive[1]
                               ? juce::String (hub.dynamic[0], 1) + "  |  " + juce::String (hub.dynamic[1], 1) + " dB"
                               : juce::String ("--"));
    line ("Loudness range", rd.loudnessRange.load() > 0.0f ? juce::String (rd.loudnessRange.load(), 1) + " LU" : juce::String ("--"));
}

void InsightPanel::drawPeaksLog (juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto& rd = hub.processor.getReadings();
    const float tpMax = juce::jmax (rd.truePeakMax[0].load(), rd.truePeakMax[1].load());
    const float limit = hub.processor.getTruePeakLimit();

    auto big = area.removeFromTop (70.0f);
    auto box = [&] (juce::Rectangle<float> r, int count, const juce::String& label)
    {
        r = r.reduced (4.0f, 2.0f);
        drawWell (g, r, 5.0f);
        g.setColour (count > 0 ? alert : good);
        g.setFont (regular (32.0f));
        g.drawText (juce::String (count), r.withTrimmedBottom (18.0f), juce::Justification::centred, false);
        g.setColour (silver);
        g.setFont (medium (10.5f, 0.12f));
        g.drawFittedText (lang::upper (tr (label)), r.removeFromBottom (20.0f).reduced (4.0f, 0.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.7f);
    };
    box (big.removeFromLeft (big.getWidth() * 0.5f), hub.truePeakOvers, "True peak overs");
    box (big, hub.digitalClips, "Digital clips");

    area.removeFromTop (10.0f);
    auto line = [&] (const juce::String& label, const juce::String& value, juce::Colour c)
    {
        auto r = area.removeFromTop (24.0f);
        drawSmallCaps (g, r, label, silver, 11.5f);
        g.setColour (c);
        g.setFont (medium (15.0f));
        g.drawText (value, r, juce::Justification::centredRight, false);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    };
    const float tpDb = tpMax > 0.0f ? juce::Decibels::gainToDecibels (tpMax) : -150.f;
    line ("Max true peak", tpDb > -100.f ? formatSigned (tpDb) + " dBTP" : juce::String ("--"), tpDb > limit ? alert : text);
    line ("Limit", formatSigned (limit) + " dBTP", text);
    line ("Last over at", hub.lastOverAt >= 0.0 ? mmss (hub.lastOverAt) : juce::String ("--"), hub.lastOverAt >= 0.0 ? goldLight : dim);
    line ("Time analysed", mmss (hub.analysedSeconds), text);
}
