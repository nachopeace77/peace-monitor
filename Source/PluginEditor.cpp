// Peace Monitor - Peace Audio inc.
#include "PluginEditor.h"

PeaceMonitorEditor::PeaceMonitorEditor (PeaceMonitorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), hub (p), footer (hub),
      mainPage (hub), spectrumPage (hub), tonalPage (hub), stereoPage (hub), settingsPage (p),
      solo (hub),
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
    canvas.addChildComponent (tutorial);
    tutorial.areaFor = [this] (int t) -> juce::Rectangle<float>
    {
        switch (t)
        {
            case TutorialOverlay::tabs:           return { 404.0f, 14.0f, 640.0f, 44.0f };
            case TutorialOverlay::settingsTab:    return { 912.0f, 14.0f, 132.0f, 44.0f };
            case TutorialOverlay::footerControls: return { (float) footer.getWidth() - 446.0f, (float) footer.getY() - 2.0f, 438.0f, 54.0f };
            default:
                return mainPage.tourArea (t).translated (0, mainPage.getY()).toFloat().expanded (4.0f);
        }
    };
    tutorial.setBounds (0, 0, theme::baseWidth, theme::baseHeight);

    addChildComponent (solo);
    solo.onBack = [this] { showSolo (-1); };
    mainPage.onShowSolo = [this] (int kind) { showSolo (kind); };

    header.onTabSelected = [this] (int i) { showPage (i); };
    footer.onInfo = [this] { about.setVisible (true); about.toFront (false); };

    showPage (juce::jlimit (0, 4, proc.lastPage.load()));

    // Free size: stretch it to any shape (e.g. a whole TV). Text and meters keep their proportions;
    // the extra room goes to the panels that can use it.
    constrainer.setSizeLimits (896, 504, 3840, 2160);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (juce::jlimit (896, 3840, proc.editorWidth.load()), juce::jlimit (504, 2160, proc.editorHeight.load()));
    if (proc.soloMeter.load() >= 0)
        showSolo (proc.soloMeter.load());   // the project was saved showing one big meter

    lastTickMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);

   #if PEACE_SNAPSHOT
    if (auto* l = std::getenv ("PEACE_LANG")) lang::set (juce::String (l) == "es" ? lang::spanish : lang::english);
    else lang::set (lang::english);
   #else
    userSettings = std::make_unique<juce::PropertiesFile> (updates::settingsOptions());

    // ---- Language (shared by every Peace Monitor window; first time = system language)
    if (! lang::isChosen())
    {
        const auto saved = userSettings->getValue ("language");
        lang::set (saved == "es" ? lang::spanish : saved == "en" ? lang::english : lang::systemLanguage());
    }
    settingsPage.onLanguageChanged = [this] (int l)
    {
        lang::set (l);
        userSettings->setValue ("language", l == lang::spanish ? "es" : "en");
        userSettings->saveIfNeeded();
        refreshLanguage();
    };

    // ---- Update notice
    settingsPage.onAutoCheckChanged = [this] (bool on)
    {
        userSettings->setValue ("checkUpdates", on);
        userSettings->saveIfNeeded();
        if (on) startUpdateCheck (true);
        else settingsPage.setUpdateState (false, "Automatic update check is off.");
    };
    settingsPage.onCheckNow = [this] { startUpdateCheck (true); };
    startUpdateCheck (false);

    // ---- First-run tutorial
    tutorial.onFinished = [this]
    {
        userSettings->setValue ("tutorialDone", true);
        userSettings->saveIfNeeded();
    };
    settingsPage.onShowTutorial = [this] { startTutorial (0); };
    if (! userSettings->getBoolValue ("tutorialDone", false))
        startTutorial (0);
   #endif
    refreshLanguage();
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

    if (! info.ok)          settingsPage.setUpdateState (autoOn, "Could not check for updates (offline?).");
    else if (info.newer)    settingsPage.setUpdateState (autoOn, "New version", info.latest);
    else                    settingsPage.setUpdateState (autoOn, "Up to date", JucePlugin_VersionString);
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

void PeaceMonitorEditor::showSolo (int kind)
{
    const bool on = kind >= 0;
    if (on)
    {
        solo.setKind (kind);
        about.setVisible (false);
    }
    proc.soloMeter = on ? solo.getKind() : -1;
    canvas.setVisible (! on);
    solo.setVisible (on);

    if (on)
    {
        const int grp = solo.getGroup();
        constrainer.setSizeLimits (180, 520, 1400, 2160);
        setSize (juce::jlimit (180, 1400, proc.soloW[grp].load()), juce::jlimit (520, 2160, proc.soloH[grp].load()));
    }
    else
    {
        constrainer.setSizeLimits (896, 504, 3840, 2160);
        setSize (juce::jlimit (896, 3840, proc.editorWidth.load()), juce::jlimit (504, 2160, proc.editorHeight.load()));
    }
    resized();
    repaint();
}

void PeaceMonitorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void PeaceMonitorEditor::resized()
{
    if (solo.isVisible())
    {
        // Single big meter: designed 232 wide (like bx_meter), scaled uniformly; taller windows
        // simply get a taller meter.
        const float s = juce::jmin ((float) getWidth() / (float) solo.getDesignWidth(), (float) getHeight() / 600.0f);
        solo.setBounds (0, 0, juce::roundToInt ((float) getWidth() / s), juce::roundToInt ((float) getHeight() / s));
        solo.setTransform (juce::AffineTransform::scale (s));
        proc.soloW[solo.getGroup()] = getWidth();
        proc.soloH[solo.getGroup()] = getHeight();
        return;
    }
    // Uniform scale (nothing gets distorted); the design canvas grows in the other direction.
    const float scale = juce::jmin ((float) getWidth() / (float) theme::baseWidth, (float) getHeight() / (float) theme::baseHeight);
    const int W = juce::jmax (theme::baseWidth, juce::roundToInt ((float) getWidth() / scale));
    const int H = juce::jmax (theme::baseHeight, juce::roundToInt ((float) getHeight() / scale));
    canvas.setBounds (0, 0, W, H);
    canvas.setTransform (juce::AffineTransform::scale (scale));
    header.setBounds (0, 0, W, 72);
    footer.setBounds (0, H - 52, W, 52);
    for (auto* pg : pages)
        pg->setBounds (0, 80, W, H - 140);
    about.setBounds (0, 0, W, H);
    tutorial.setBounds (0, 0, W, H);
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
}

void PeaceMonitorEditor::tick (double dt)
{
    hub.update (dt);
    if (solo.isVisible())
    {
        solo.animate();
        return;
    }
    pages[(size_t) currentPage]->animate();
    footer.syncTarget();
    footer.repaint();
}

#if PEACE_SNAPSHOT
void PeaceMonitorEditor::debugShowSlotMenu (int slot) { mainPage.debugShowSlotMenu (slot); }
#endif

void PeaceMonitorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = juce::jlimit (0.005, 0.25, (now - lastTickMs) * 0.001);
    lastTickMs = now;
    tick (dt);
    if (lang::changeCount().load() != seenLanguageChange)   // language changed (here or in another window)
        refreshLanguage();
}

void PeaceMonitorEditor::startTutorial (int firstStep)
{
    about.setVisible (false);
    showPage (0);
    tutorial.start (firstStep);
}

void PeaceMonitorEditor::refreshLanguage()
{
    seenLanguageChange = lang::changeCount().load();
    settingsPage.setLanguage (lang::isSpanish() ? 1 : 0);
    canvas.repaint();
    solo.repaint();
}
