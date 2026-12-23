// Peace Monitor - Peace Audio inc.
#pragma once

#include "PluginProcessor.h"
#include "gui/PeaceLookAndFeel.h"
#include "gui/Panels.h"
#include "gui/UpdateChecker.h"

class PeaceMonitorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PeaceMonitorEditor (PeaceMonitorProcessor&);
    ~PeaceMonitorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showPage (int index);

    /** Shows the guided tour from the given step. */
    void startTutorial (int firstStep = 0);
    int getTutorialSteps() const noexcept { return tutorial.getNumSteps(); }

    /** Shows one big meter (LevelMeterPanel::Kind as int) instead of the full view; -1 = full view. */
    void showSolo (int kind);
    bool isSolo() const noexcept { return solo.isVisible(); }

    /** Runs the analysis update once (used by the screenshot tool). */
    void tick (double dtSeconds);
   #if PEACE_SNAPSHOT
    /** Opens the "show in this panel" menu for slot 0 or 1, embedded as a child component
        (so it can be captured without a real OS window) (used by the screenshot tool). */
    void debugShowSlotMenu (int slot);
    bool debugClickMeterIcon (int kind) { return mainPage.debugClickMeterIcon (kind); }
    int debugSoloKind() const { return solo.isVisible() ? solo.getKind() : -1; }
   #endif

private:
    void timerCallback() override;
    void startUpdateCheck (bool userRequested);
    void applyUpdateInfo (const updates::Info& info, bool fromCache);
    void refreshLanguage();

    /** Fixed 1280x720 design surface, scaled to the window size. */
    struct Canvas final : public juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (theme::background); }
    };

    PeaceMonitorProcessor& proc;
    juce::SharedResourcePointer<theme::Fonts> fonts;   // must be created before (and destroyed after) the LookAndFeel
    PeaceLookAndFeel lnf;
    AnalysisHub hub;

    Canvas canvas;
    HeaderBar header;
    FooterBar footer;
    MainPage mainPage;
    SpectrumPage spectrumPage;
    TonalPage tonalPage;
    StereoPage stereoPage;
    SettingsPage settingsPage;
    AboutOverlay about;
    TutorialOverlay tutorial;
    SoloMeterView solo;
    std::array<Page*, 5> pages;
    int currentPage = 0;

    juce::TooltipWindow tooltips { this, 700 };
    juce::ComponentBoundsConstrainer constrainer;
    double lastTickMs = 0.0;
    int seenLanguageChange = -1;

    std::unique_ptr<juce::PropertiesFile> userSettings;
    updates::Checker updateChecker;   // last member: its thread stops first when the editor closes

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeaceMonitorEditor)
};
