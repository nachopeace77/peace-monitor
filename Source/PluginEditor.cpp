// Peace Monitor - Peace Audio inc.
#include "PluginEditor.h"

PeaceMonitorEditor::PeaceMonitorEditor (PeaceMonitorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), hub (p), footer (hub),
      mainPage (hub), spectrumPage (hub), tonalPage (hub), stereoPage (hub), settingsPage (p),
      pages { &mainPage, &spectrumPage, &tonalPage, &stereoPage, &settingsPage }
{
    setLookAndFeel (&lnf);
    setOpaque (true);

    addAndMakeVisible (canvas);
    canvas.setBounds (0, 0, theme::baseWidth, theme::baseHeight);
    canvas.addAndMakeVisible (header);
    canvas.addAndMakeVisible (footer);
    header.setBounds (0, 0, theme::baseWidth, 72);
    footer.setBounds (0, theme::baseHeight - 52, theme::baseWidth, 52);

    for (auto* pg : pages)
    {
        canvas.addChildComponent (pg);
        pg->setBounds (0, 80, theme::baseWidth, 580);
    }
    canvas.addChildComponent (about);
    about.setBounds (0, 0, theme::baseWidth, theme::baseHeight);

    header.onTabSelected = [this] (int i) { showPage (i); };
    footer.onInfo = [this] { about.setVisible (true); about.toFront (false); };

    showPage (juce::jlimit (0, 4, proc.lastPage.load()));

    constrainer.setFixedAspectRatio ((double) theme::baseWidth / (double) theme::baseHeight);
    constrainer.setSizeLimits (896, 504, 2560, 1440);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (juce::jlimit (896, 2560, proc.editorWidth.load()), juce::jlimit (504, 1440, proc.editorHeight.load()));

    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);

   #if ! PEACE_SNAPSHOT
    // ---- Update notice
    userSettings = std::make_unique<juce::PropertiesFile> (updates::settingsOptions());
    settingsPage.onAutoCheckChanged = [this] (bool on)
    {
        userSettings->setValue ("checkUpdates", on);
        userSettings->saveIfNeeded();
        if (on) startUpdateCheck (true);
        else settingsPage.setUpdateState (false, "Automatic update check is off.");
    };
    settingsPage.onCheckNow = [this] { startUpdateCheck (true); };
    startUpdateCheck (false);
   #endif
}

void PeaceMonitorEditor::startUpdateCheck (bool userRequested)
{
    if (userSettings == nullptr) return;
    const bool autoOn = userSettings->getBoolValue ("checkUpdates", true);

    if (! userRequested)
    {
        if (! autoOn)
        {
            settingsPage.setUpdateState (false, "Automatic update check is off.");
            return;
        }
        // At most one online check every 12 hours; otherwise use the last answer.
        const auto last = userSettings->getValue ("lastCheckMs").getLargeIntValue();
        const auto now = juce::Time::currentTimeMillis();
        const auto cached = userSettings->getValue ("latestVersion");
        if (cached.isNotEmpty() && now - last < (juce::int64) 12 * 3600 * 1000)
        {
            updates::Info info;
            info.ok = true;
            info.latest = cached;
            info.url = userSettings->getValue ("latestUrl", updates::releasesPage);
            info.newer = updates::compareVersions (cached, JucePlugin_VersionString) > 0;
            applyUpdateInfo (info, true);
            return;
        }
    }

    settingsPage.setUpdateState (autoOn, "Checking for updates...");
    juce::Component::SafePointer<PeaceMonitorEditor> safe (this);
    updateChecker.check ([safe] (updates::Info info)
    {
        if (safe != nullptr)
            safe->applyUpdateInfo (info, false);
    });
}

void PeaceMonitorEditor::applyUpdateInfo (const updates::Info& info, bool fromCache)
{
    const bool autoOn = userSettings != nullptr && userSettings->getBoolValue ("checkUpdates", true);
    if (info.ok && ! fromCache && userSettings != nullptr)
    {
        userSettings->setValue ("latestVersion", info.latest);
        userSettings->setValue ("latestUrl", info.url);
        userSettings->setValue ("lastCheckMs", juce::String (juce::Time::currentTimeMillis()));
        userSettings->saveIfNeeded();
    }

    juce::String status;
    if (! info.ok)          status = "Could not check for updates (offline?).";
    else if (info.newer)    status = "New version " + info.latest + " available.";
    else                    status = juce::String ("Up to date (version ") + JucePlugin_VersionString + ").";

    settingsPage.setUpdateState (autoOn, status);
    footer.setUpdate (info.ok && info.newer ? info.latest : juce::String(), info.url);
}

PeaceMonitorEditor::~PeaceMonitorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PeaceMonitorEditor::showPage (int index)
{
    currentPage = juce::jlimit (0, 4, index);
    proc.lastPage = currentPage;
    for (int i = 0; i < 5; ++i) pages[(size_t) i]->setVisible (i == currentPage);
    header.setCurrentTab (currentPage);
}

void PeaceMonitorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void PeaceMonitorEditor::resized()
{
    const float scale = (float) getWidth() / (float) theme::baseWidth;
    canvas.setTransform (juce::AffineTransform::scale (scale));
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
}

void PeaceMonitorEditor::tick (double dt)
{
    hub.update (dt);
    pages[(size_t) currentPage]->animate();
    footer.repaint();
}

void PeaceMonitorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = juce::jlimit (0.005, 0.25, (now - lastTickMs) * 0.001);
    lastTickMs = now;
    tick (dt);
}
