// Peace Monitor - Peace Audio inc.
// Measurement views. Every view is opaque and paints its own panel.
#pragma once

#include "AnalysisHub.h"
#include "Theme.h"

/** Base for all live views. */
class HubView : public juce::Component
{
public:
    explicit HubView (AnalysisHub& h) : hub (h) { setOpaque (true); }

protected:
    void paintBackground (juce::Graphics& g)
    {
        g.fillAll (theme::background);
        theme::drawPanel (g, getLocalBounds().toFloat().reduced (0.5f));
    }

    float param (const char* id) const { return hub.processor.getState().getRawParameterValue (id)->load(); }

    AnalysisHub& hub;
};

//==============================================================================
class LevelMeterPanel final : public HubView
{
public:
    enum class Kind { integrated, shortTerm, momentary, rms, truePeak };

    LevelMeterPanel (AnalysisHub& h, Kind k);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    Kind getKind() const noexcept { return kind; }

    /** Large mode: the single-meter window (bx_meter style). A LUFS kind shows all three LUFS meters. */
    void setLarge (bool shouldBeLarge);

    /** Called when the small button at the top right is clicked ("show only this meter"). */
    void setOnExpand (std::function<void (Kind)> f) { onExpand = std::move (f); updateExpandButton(); }
   #if PEACE_SNAPSHOT
    /** Screenshot tool: presses the little window icon exactly like a mouse click would. */
    bool debugClickExpand() { if (! expandButton.isVisible() || ! expandButton.onClick) return false; expandButton.onClick(); return true; }
   #endif

    const float scaleTop = 0.0f;

    /** The little window icon (pop out / back to the full view). */
    struct ExpandButton final : public juce::Button
    {
        ExpandButton() : juce::Button ("Show only this meter")
        {
            setTooltip ("Show only this meter (large)");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    /** Small check box + label (Float, Target, Limit, Hold), drawn centred as one block. */
    struct CheckButton final : public juce::Button
    {
        CheckButton (const juce::String& label, const juce::String& tip, float fontSize = 12.0f)
            : juce::Button (label), size (fontSize)
        {
            setTooltip (tip);
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        std::function<bool()> isOn;
        float size;
    };

    /** "-24" / "-48" scale buttons of the big windows. */
    struct ScaleButton final : public juce::Button
    {
        ScaleButton (LevelMeterPanel& p, bool isDeep) : juce::Button (isDeep ? "-48" : "-24"), owner (p), deep (isDeep)
        {
            setTooltip ("Meter scale: 0 to -24 dB or 0 to -48 dB");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        LevelMeterPanel& owner;
        const bool deep;
    };

private:
    bool isLufs() const noexcept { return kind == Kind::integrated || kind == Kind::shortTerm || kind == Kind::momentary; }

    // ---- settings of each family of meters (LUFS / RMS / True Peak)
    bool scaleIs48() const;
    void setScale48 (bool deep);
    bool showGuideLine() const;     // RMS & LUFS: target line, True Peak: limit line
    void toggleGuideLine();
    void updateScale();

    void paintLargeRms (juce::Graphics&);
    void paintLargeLufs (juce::Graphics&);
    void paintLargeTruePeak (juce::Graphics&);
    void drawScale (juce::Graphics&, juce::Rectangle<float> scaleL, juce::Rectangle<float> scaleR, juce::Rectangle<float> bars, bool redMarks);
    void drawValueBox (juce::Graphics&, juce::Rectangle<float> r, const juce::String& v, juce::Colour c, float fontSize = 13.0f);
    void drawGuideLine (juce::Graphics&, float db, juce::Rectangle<float> from, juce::Rectangle<float> to);
    float dynamicTop (int channel) const;
    float dynamicScaleTop (int channel) const;
    void updateExpandButton() { expandButton.setVisible (onExpand != nullptr && ! large); }

    ExpandButton expandButton;
    CheckButton floatButton { "Float", "Float: the dynamic band floats between peak and RMS. Off: it hangs from 0 dB", 12.5f };
    CheckButton guideButton { "Target", "Target: shows or hides the gold target line inside the meter", 11.5f };
    CheckButton holdButton { "Hold", "Hold: peak markers hold the maximum until Reset. Off: they fall back after 2 s", 12.5f };
    ScaleButton scale24Button { *this, false }, scale48Button { *this, true };
    std::function<void (Kind)> onExpand;
    bool large = false;
    juce::Rectangle<float> resetArea;   // big windows: clicking the number boxes resets the analysis

    void drawBar (juce::Graphics&, juce::Rectangle<float> r, float level, float hold, float accentFrom, bool silverOnly, juce::Colour accent);
    void drawDynamic (juce::Graphics&, juce::Rectangle<float> r, float anchorDb, float dynamicDb, bool show);
    void drawDynamicLabels (juce::Graphics&, juce::Rectangle<float> lab, juce::Rectangle<float> col, float anchorDb, bool rightAligned);
    /** bx_meter style RMS channel: RMS bar with a red recent-max mark, plus a thin peak strip on
        its outer side (white, orange from -6 dB, red from -1 dB) with the peak line on top. */
    void drawInnerDots (juce::Graphics&, juce::Rectangle<float> lBar, juce::Rectangle<float> rBar);
    void drawRmsChannel (juce::Graphics&, juce::Rectangle<float> bar, int channel, bool stripOnLeft);
    void drawPeakStrip (juce::Graphics&, juce::Rectangle<float> r, float level, float hold);
    /** Dynamic scale, zoomed like bx_meter's: 0.44 x the meter's dB spacing, hanging from the anchor. */
    static constexpr float kDynamicZoom = 0.545f;   // bx: Dynamic dB spacing = 1.09 x the 0..-48 scale
    float dynamicY (juce::Rectangle<float> r, float anchorDb, float dbBelowAnchor) const;
    Kind kind;
    float scaleBottom = -24.0f;   // follows the family's scale setting (-24 or -48)
    int scaleStep = 3;
};

//==============================================================================
class VectorscopeView final : public HubView
{
public:
    explicit VectorscopeView (AnalysisHub& h, bool large = false) : HubView (h), isLarge (large) {}
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { setOverClose (false); }
    /** Shows a small X (top right) that calls this. */
    std::function<void()> onClose;
    /** Title on the left (inside a switchable panel, where the menu arrow follows the title). */
    bool titleLeft = false;

private:
    juce::Rectangle<float> closeArea() const { return { (float) getWidth() - 30.0f, 8.0f, 22.0f, 22.0f }; }
    void setOverClose (bool o) { if (o != overClose) { overClose = o; repaint(); } }
    bool isLarge, overClose = false;
};

//==============================================================================
/** Classic analog VU meters (L / R), IEC 60268-17 ballistics, calibratable 0 VU. */
class VuMeterView final : public HubView
{
public:
    explicit VuMeterView (AnalysisHub& h) : HubView (h) {}
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void drawMeter (juce::Graphics&, juce::Rectangle<float>, int channel, const char* label);
    juce::Rectangle<float> calArea;
};

//==============================================================================
class BandCorrelationView final : public HubView
{
public:
    explicit BandCorrelationView (AnalysisHub& h) : HubView (h) {}
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    /** When set, a small +/- (top right) enlarges this panel (closing the vectorscope) or shrinks it back. */
    std::function<void()> onToggleScope;
    bool expanded = false;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { if (overRestore) { overRestore = false; repaint(); } }

private:
    juce::Rectangle<float> restoreArea() const { return { (float) getWidth() - 36.0f, 11.0f, 22.0f, 22.0f }; }
    bool overRestore = false;
};

//==============================================================================
class SpectrumView final : public HubView
{
public:
    explicit SpectrumView (AnalysisHub& h, bool large = false);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { std::fill (peakCurve.begin(), peakCurve.end(), -200.f); }

    static constexpr float minHz = 20.0f, maxHz = 20000.0f, topDb = 0.0f, bottomDb = -84.0f;

private:
    juce::Rectangle<float> plotArea() const;
    float freqToX (float f, juce::Rectangle<float> p) const;
    float xToFreq (float x, juce::Rectangle<float> p) const;
    float dbToY (float db, juce::Rectangle<float> p) const;
    void buildCurve (const std::vector<float>& pwr, juce::Rectangle<float> p, std::vector<float>& out) const;

    bool isLarge;
    std::vector<float> curveA, curveB, peakCurve;
    juce::Point<float> mousePos { -1.f, -1.f };
};

//==============================================================================
class TonalBalanceView final : public HubView
{
public:
    explicit TonalBalanceView (AnalysisHub& h, bool large = false);
    ~TonalBalanceView() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    /** Average deviation of the live curve from the genre target, per band (dB). */
    static std::array<float, 4> computeDeviation (AnalysisHub& hub, bool& valid);
    static float liveLevelAt (AnalysisHub& hub, float f);

    static constexpr float rangeDb = 15.0f;

private:
    juce::Rectangle<float> plotArea() const;
    bool isLarge;
    juce::ComboBox genreBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttachment;
};

//==============================================================================
class CorrelationHistoryView final : public HubView
{
public:
    explicit CorrelationHistoryView (AnalysisHub& h) : HubView (h) {}
    void paint (juce::Graphics&) override;
};

//==============================================================================
class StereoStatsView final : public HubView
{
public:
    explicit StereoStatsView (AnalysisHub& h) : HubView (h) {}
    void paint (juce::Graphics&) override;
};

// Shared helpers
namespace viewhelpers
{
    float tonalTargetAt (int genre, float f, float* toleranceOut = nullptr);
    juce::String bandName (int b);
    void drawCorrelationBar (juce::Graphics& g, juce::Rectangle<float> r, float value, float minValue, float alertThreshold, bool goldFill = false, float trackHeight = 15.0f);
    /** x of value t (-1..+1) on an LED track drawn in r (matches the marker). */
    float ledTrackX (juce::Rectangle<float> r, float t);
    extern int centreStyle;   // look of the filled centre slot of the correlation bars
    /** L/R balance bar, +/-12 dB (positive = left louder, drawn towards L). */
    void drawBalanceBar (juce::Graphics& g, juce::Rectangle<float> r, float balanceDb, bool endLetters = true);

    /** While alive, the LED bars snap to the physical pixels of this component (scaled windows too). */
    struct PixelGridScope
    {
        explicit PixelGridScope (const juce::Component& c);
        ~PixelGridScope();
    };
}

//==============================================================================
/** Main-page panel with mastering insights (preview of several modes). */
class InsightPanel final : public HubView
{
public:
    enum class Mode { loudnessHistory, punch, peaksLog };
    InsightPanel (AnalysisHub& h, Mode m = Mode::loudnessHistory) : HubView (h), mode (m) {}
    void setMode (Mode m) { mode = m; repaint(); }
    void paint (juce::Graphics&) override;

private:
    void drawHistory (juce::Graphics&, juce::Rectangle<float> area);
    void drawPunch (juce::Graphics&, juce::Rectangle<float> area);
    void drawPeaksLog (juce::Graphics&, juce::Rectangle<float> area);
    Mode mode;
};
