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
    explicit MonitorControlPanel (AnalysisHub&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    AnalysisHub& hub;
    PeaceMonitorProcessor& proc;
    juce::ComboBox platformBox;
    juce::Slider lufsSlider, tpSlider, rmsSlider;
    ResetButton resetButton;
    std::unique_ptr<ComboAttachment> platformAtt;
    std::unique_ptr<SliderAttachment> lufsAtt, tpAtt, rmsAtt;
    juce::Rectangle<int> targetLabel, lufsLabel, tpLabel, rmsLabel, lufsRow, tpRow, rmsRow;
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
    juce::ToggleButton monoButton { "Mono" }, holdButton { "Peak Hold" }, targetButton { "TARGET" };
public:
    /** Keeps the Target switch in step with the meters' own Target boxes (on while any meter shows its line). */
    void syncTarget();
private:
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
/** Single big meter (like bx_meter's window): one LUFS or RMS meter filling the whole plugin
    window, with a button back to the full view. Designed at soloDesignWidth and scaled. */
class SoloMeterView final : public juce::Component
{
public:
    explicit SoloMeterView (AnalysisHub&);
    void setKind (int kind);              // LevelMeterPanel::Kind as int (any LUFS kind opens the LUFS window)
    int getKind() const noexcept { return currentKind; }
    /** 0 = LUFS window (three meters), 1 = RMS, 2 = True Peak. */
    static int groupOf (int kind) noexcept { return kind <= 2 ? 0 : (kind == 3 ? 1 : 2); }
    int getGroup() const noexcept { return groupOf (currentKind); }
    /** Width the window is designed at (it is scaled to the real window size). */
    int getDesignWidth() const noexcept { return getGroup() == 0 ? 340 : 232; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void animate() { if (meter != nullptr) meter->repaint(); }

    std::function<void()> onBack;

private:
    LevelMeterPanel::ExpandButton backIcon;   // same little window icon, top right in line with the logo

    struct CompactReset final : public juce::Button
    {
        CompactReset() : juce::Button ("Reset") { setTooltip ("Clears all loudness, peak, correlation and tonal measurements"); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } resetButton;

    AnalysisHub& hub;
    std::unique_ptr<LevelMeterPanel> meter;
    int currentKind = -1;
};

//==============================================================================
/** A main-page panel whose content the user chooses from its title (Tonal Balance, Monitor
    Control, Loudness History, Punch & Dynamics or Peaks & Clips). Saved with the project. */
class SwitchableSlot final : public juce::Component
{
public:
    enum View { tonalView = 0, controlView, historyView, punchView, peaksView, vuView, scopeView, numViews };
    static const char* viewTitle (int v);

    SwitchableSlot (AnalysisHub&, std::atomic<int>& choice);
    void resized() override;
    void animate();
    void setView (int v);
    int getView() const noexcept { return current; }
   #if PEACE_SNAPSHOT
    void debugShowMenu (juce::Component* embedIn) { showMenu (embedIn); }
   #endif

private:
    struct TitleButton final : public juce::Button
    {
        explicit TitleButton (SwitchableSlot& s) : juce::Button ("Choose panel"), owner (s)
        {
            setTooltip ("Click to choose what this panel shows");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        SwitchableSlot& owner;
    };
    void showMenu (juce::Component* embedIn = nullptr);

    std::atomic<int>& choice;
    TonalBalanceView tonal;
    MonitorControlPanel control;
    InsightPanel insight;
    VuMeterView vu;
    VectorscopeView scope;
    TitleButton titleButton { *this };
    int current = -1;
};

//==============================================================================
/** First-run guided tour: dims the plugin, highlights one area at a time and explains it. */
class TutorialOverlay final : public juce::Component
{
public:
    TutorialOverlay();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override {}
    bool keyPressed (const juce::KeyPress&) override;

    void start (int firstStep = 0);
    int getNumSteps() const noexcept;

    /** Parts of the plugin the tour highlights; the editor gives their current position. */
    enum Target { none = 0, tabs, lufsMeters, rmsMeter, truePeakMeter, scope, bands, spectrum,
                  slotA, slotB, bothSlots, footerControls, settingsTab };
    std::function<juce::Rectangle<float> (int)> areaFor;
    std::function<void()> onFinished;   // called when the tour ends (finished or skipped)

private:
    void goTo (int step);
    void finish();
    juce::Rectangle<float> cardBounds() const;
    juce::Rectangle<float> areaOf (int target) const;
    int step = 0;
    juce::TextButton back { "Back" }, next { "Next" }, skip { "Skip tour" };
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
    /** Position of a part of the page for the tutorial (TutorialOverlay::Target). */
    juce::Rectangle<int> tourArea (int target) const;
    /** Called with a LevelMeterPanel::Kind when a meter's "show only this meter" button is clicked. */
    std::function<void (int)> onShowSolo;
   #if PEACE_SNAPSHOT
    void debugShowSlotMenu (int slot) { (slot == 0 ? slotA : slotB).debugShowMenu (this); }
    bool debugClickMeterIcon (int kind)
    {
        LevelMeterPanel* m[] = { &integrated, &shortTerm, &momentary, &rms, &truePeak };
        return m[juce::jlimit (0, 4, kind)]->debugClickExpand();
    }
   #endif

private:
    LevelMeterPanel integrated, shortTerm, momentary, rms, truePeak;
    VectorscopeView scope;
    BandCorrelationView bands;
    SpectrumView spectrum;
    SwitchableSlot slotA, slotB;
    void setScopeHidden (bool hidden);
    std::atomic<bool>* scopeHiddenFlag = nullptr;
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
    void animate() override;

private:
    PeaceMonitorProcessor& proc;
    juce::ToggleButton guideLines { "Gold target / limit lines" };   // all meters at once
    ControlsPanel crossovers { "4-Band Correlation Crossovers" }, loudness { "Loudness Targets" },
                  spectrum { "Spectrum & Tonal Balance" }, stereo { "Stereo & Monitoring" };
    juce::Slider x1, x2, x3, customLufs, customTp, slope, corrAlert;
    juce::TextButton defaultsButton { "Restore Default Crossovers" };
    juce::ComboBox platform, genre, mode, speed, smoothing, rmsMode, numRefresh, corrMode, rmsScale;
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
        juce::TextButton tutorial { "View Tutorial" };
        juce::ComboBox language;
        juce::String statusKey, statusArg;   // English key (translated when drawn) + version number
    } about;

public:
    /** Update controls in the About panel (wired by the editor). */
    std::function<void (bool)> onAutoCheckChanged;
    std::function<void()> onCheckNow;
    std::function<void (int)> onLanguageChanged;   // 0 = English, 1 = Spanish
    std::function<void()> onShowTutorial;
    /** status: an English key ("Up to date", "New version", ...); arg: version number where needed. */
    void setUpdateState (bool autoCheckOn, const juce::String& status, const juce::String& arg = {});
    void setLanguage (int language);
};
