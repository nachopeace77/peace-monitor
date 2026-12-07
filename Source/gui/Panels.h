// Peace Monitor - Peace Audio inc.
// Header, footer, control panels and pages.
#pragma once

#include "Views.h"

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

//==============================================================================
class ResetButton final : public juce::Button
{
public:
    ResetButton() : juce::Button ("Reset Analysis") { setTooltip ("Clears all loudness, peak, correlation and tonal measurements"); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

//==============================================================================
/** A titled panel holding labelled controls in rows. */
class ControlsPanel : public juce::Component
{
public:
    explicit ControlsPanel (juce::String title) : panelTitle (std::move (title)) { setOpaque (true); }

    void addRow (const juce::String& label, juce::Component& c, int height = 34, bool fullWidth = false);
    void addNote (const juce::String& note) { notes.add (note); }
    void paint (juce::Graphics&) override;
    void resized() override;

    static void styleSlider (juce::Slider& s, const juce::String& suffix = {});

protected:
    struct Row { juce::String label; juce::Component* comp; int height; bool full; juce::Rectangle<int> labelArea; };
    juce::String panelTitle;
    std::vector<Row> rows;
    juce::StringArray notes;
    juce::Rectangle<int> notesArea;
};

//==============================================================================
class MonitorControlPanel final : public juce::Component
{
public:
    explicit MonitorControlPanel (PeaceMonitorProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    PeaceMonitorProcessor& proc;
    juce::ComboBox platformBox;
    juce::Slider lufsSlider, tpSlider;
    ResetButton resetButton;
    std::unique_ptr<ComboAttachment> platformAtt;
    std::unique_ptr<SliderAttachment> lufsAtt, tpAtt;
    juce::Rectangle<int> lufsRow, tpRow;
    bool lastCustom = false;
};

//==============================================================================
class HeaderBar final : public juce::Component
{
public:
    HeaderBar();
    void paint (juce::Graphics&) override;
    void resized() override;
    void setCurrentTab (int t);
    std::function<void (int)> onTabSelected;

private:
    struct Tab final : public juce::Button
    {
        Tab (const juce::String& n, int i) : juce::Button (n), index (i) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
        int index;
        bool active = false;
    };
    juce::OwnedArray<Tab> tabs;
    juce::Image customSignature;
    int current = 0;
};

//==============================================================================
class FooterBar final : public juce::Component
{
public:
    FooterBar (AnalysisHub&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    std::function<void()> onInfo;

    /** Shows the "new version available" notice (empty version hides it). */
    void setUpdate (const juce::String& version, const juce::String& url);

private:
    AnalysisHub& hub;
    juce::String updateVersion, updateUrl;
    juce::Rectangle<float> updateArea;
    double phaseAlertSince = -1.0, phaseAlertUntil = -1.0;
    juce::String lastPhaseAlert;
    juce::ToggleButton monoButton { "Mono" }, holdButton { "Peak Hold" };
    std::unique_ptr<ButtonAttachment> monoAtt, holdAtt;
    struct InfoButton final : public juce::Button
    {
        InfoButton() : juce::Button ("About") {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } infoButton;
};

//==============================================================================
class AboutOverlay final : public juce::Component
{
public:
    AboutOverlay() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};

//==============================================================================
class Page : public juce::Component
{
public:
    virtual void animate() { repaint(); }
};

class MainPage final : public Page
{
public:
    explicit MainPage (AnalysisHub&);
    void resized() override;
    void animate() override;

private:
    LevelMeterPanel integrated, shortTerm, momentary, rms, truePeak;
    VectorscopeView scope;
    BandCorrelationView bands;
    SpectrumView spectrum;
    TonalBalanceView tonal;
    MonitorControlPanel control;
};

class SpectrumPage final : public Page
{
public:
    explicit SpectrumPage (AnalysisHub&);
    void resized() override;
    void animate() override { spectrum.repaint(); }

private:
    SpectrumView spectrum;
    ControlsPanel side { "Display" };
    juce::ComboBox mode, speed, smoothing;
    juce::Slider slope;
    std::unique_ptr<ComboAttachment> modeAtt, speedAtt, smoothAtt;
    std::unique_ptr<SliderAttachment> slopeAtt;
};

class TonalPage final : public Page
{
public:
    explicit TonalPage (AnalysisHub&);
    void resized() override;
    void animate() override { tonal.repaint(); summary.repaint(); }

private:
    struct Summary final : public HubView
    {
        using HubView::HubView;
        void paint (juce::Graphics&) override;
    };
    TonalBalanceView tonal;
    Summary summary;
};

class StereoPage final : public Page
{
public:
    explicit StereoPage (AnalysisHub&);
    void resized() override;
    void animate() override;

private:
    VectorscopeView scope;
    BandCorrelationView bands;
    StereoStatsView stats;
    CorrelationHistoryView history;
};

class SettingsPage final : public Page
{
public:
    explicit SettingsPage (PeaceMonitorProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme::background); }
    void animate() override {}

private:
    PeaceMonitorProcessor& proc;
    ControlsPanel crossovers { "4-Band Correlation Crossovers" }, loudness { "Loudness Targets" },
                  spectrum { "Spectrum & Tonal Balance" }, stereo { "Stereo & Monitoring" };
    juce::Slider x1, x2, x3, customLufs, customTp, slope, corrAlert;
    juce::TextButton defaultsButton { "Restore Default Crossovers" };
    juce::ComboBox platform, genre, mode, speed, smoothing, rmsMode, numRefresh, corrMode;
    juce::ToggleButton autoReset { "Reset on playback start" }, autoGain { "Vectorscope auto gain" },
                       peakHold { "Peak hold" }, mono { "Mono monitoring" };
    juce::OwnedArray<SliderAttachment> sliderAtts;
    juce::OwnedArray<ComboAttachment> comboAtts;
    juce::OwnedArray<ButtonAttachment> buttonAtts;

    struct About final : public juce::Component
    {
        About();
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::ToggleButton autoCheck { "Check for updates" };
        juce::TextButton checkNow { "Check Now" };
        juce::String updateStatus;
    } about;

public:
    /** Update controls in the About panel (wired by the editor). */
    std::function<void (bool)> onAutoCheckChanged;
    std::function<void()> onCheckNow;
    void setUpdateState (bool autoCheckOn, const juce::String& status);
};
