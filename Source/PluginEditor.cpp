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
