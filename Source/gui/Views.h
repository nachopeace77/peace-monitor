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

    LevelMeterPanel (AnalysisHub& h, Kind k)
        : HubView (h), kind (k),
          // All meters are zoomed like bx_meter: 0 to -24 dB, a mark every 3 dB.
          scaleBottom (-24.0f), scaleStep (3) {}
    void paint (juce::Graphics&) override;

    const float scaleTop = 0.0f;

private:
    void drawBar (juce::Graphics&, juce::Rectangle<float> r, float level, float hold, float accentFrom, bool silverOnly, juce::Colour accent);
    void drawDynamic (juce::Graphics&, juce::Rectangle<float> r, float dynamicDb);
    /** Dynamic columns use their own scale: 0 to dynamicRangeDb over the upper part of the meter. */
    static constexpr float dynamicRangeDb = 12.0f, dynamicScaleFraction = 0.62f;
    static float dynamicY (juce::Rectangle<float> r, float dynamicDb);
    Kind kind;
    const float scaleBottom;
    const int scaleStep;
};

//==============================================================================
class VectorscopeView final : public HubView
{
public:
    explicit VectorscopeView (AnalysisHub& h, bool large = false) : HubView (h), isLarge (large) {}
    void paint (juce::Graphics&) override;

private:
    bool isLarge;
};

//==============================================================================
class BandCorrelationView final : public HubView
{
public:
    explicit BandCorrelationView (AnalysisHub& h) : HubView (h) {}
    void paint (juce::Graphics&) override;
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
    void drawCorrelationBar (juce::Graphics& g, juce::Rectangle<float> r, float value, float minValue, float alertThreshold);
    /** L/R balance bar, +/-12 dB (positive = left louder, drawn towards L). */
    void drawBalanceBar (juce::Graphics& g, juce::Rectangle<float> r, float balanceDb);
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
