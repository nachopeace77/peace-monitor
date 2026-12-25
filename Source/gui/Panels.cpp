// Peace Monitor - Peace Audio inc.
#include "Panels.h"
#include "../References.h"

using namespace theme;

namespace
{
    void drawTargetIcon (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        g.setColour (col);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.4f);
        g.drawEllipse (c.x - r * 0.45f, c.y - r * 0.45f, r * 0.9f, r * 0.9f, 1.2f);
        g.drawLine (c.x - r - 3.0f, c.y, c.x - r + 3.0f, c.y, 1.2f);
        g.drawLine (c.x + r - 3.0f, c.y, c.x + r + 3.0f, c.y, 1.2f);
        g.drawLine (c.x, c.y - r - 3.0f, c.x, c.y - r + 3.0f, 1.2f);
        g.drawLine (c.x, c.y + r - 3.0f, c.x, c.y + r + 3.0f, 1.2f);
    }

    void drawShieldIcon (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        juce::Path p;
        p.startNewSubPath (c.x, c.y - r);
        p.lineTo (c.x + r * 0.85f, c.y - r * 0.6f);
        p.quadraticTo (c.x + r * 0.85f, c.y + r * 0.55f, c.x, c.y + r);
        p.quadraticTo (c.x - r * 0.85f, c.y + r * 0.55f, c.x - r * 0.85f, c.y - r * 0.6f);
        p.closeSubPath();
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (1.4f));
        g.drawLine (c.x - r * 0.35f, c.y, c.x + r * 0.35f, c.y, 1.3f);
        g.drawLine (c.x, c.y - r * 0.35f, c.x, c.y + r * 0.35f, 1.3f);
    }

    void drawResetIcon (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        juce::Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, 0.35f, juce::MathConstants<float>::twoPi - 0.6f, true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto tip = p.getCurrentPosition();
        juce::Path head;
        head.addTriangle (tip.x - 4.0f, tip.y - 3.5f, tip.x + 3.5f, tip.y - 3.5f, tip.x, tip.y + 2.5f);
        g.fillPath (head.createPathWithRoundedCorners (0.5f));
    }

    void drawSignature (juce::Graphics& g, juce::Rectangle<float> area, const juce::Image& custom)
    {
        auto top = area.removeFromTop (14.0f);
        g.setColour (dim);
        g.setFont (medium (9.5f, 0.38f));
        g.drawText (tr ("DESIGNED BY"), top, juce::Justification::centredRight, false);

        if (custom.isValid())
        {
            g.setOpacity (0.92f);
            g.drawImage (custom, area, juce::RectanglePlacement::xRight | juce::RectanglePlacement::yMid | juce::RectanglePlacement::onlyReduceInSize);
            g.setOpacity (1.0f);
            return;
        }

        const juce::String name ("Nacho Peace");
        auto f = script (34.0f);
        const float w = theme::textWidth (f, name);
        auto textArea = area.withTrimmedBottom (4.0f);
        // Gold signature, metallic like the logo
        juce::ColourGradient sig (goldLight, textArea.getRight() - w, textArea.getY(),
                                  goldDark, textArea.getRight(), textArea.getBottom(), false);
        sig.addColour (0.45, juce::Colour (0xfff6dc9a));
        sig.addColour (0.7, gold);
        g.setGradientFill (sig);
        g.setFont (f);
        g.drawText (name, textArea, juce::Justification::centredRight, false);

        // fine gold flourish under the signature
        const float x0 = textArea.getRight() - w * 0.92f, x1 = textArea.getRight() + 2.0f;
        const float y = area.getBottom() - 6.0f;
        juce::Path swash;
        swash.startNewSubPath (x0, y + 1.0f);
        swash.cubicTo (x0 + w * 0.35f, y - 2.5f, x0 + w * 0.7f, y + 2.0f, x1, y - 3.0f);
        g.setGradientFill (juce::ColourGradient (silver.withAlpha (0.0f), x0, y, silver.withAlpha (0.7f), x1, y, false));
        g.strokePath (swash, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
void ResetButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25252a), 0, r.getY(), juce::Colour (0xff141416), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (down ? gold : (over ? silver.withAlpha (0.7f) : borderHi));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (r.getX() + 6.0f, r.getY() + 1.0f, r.getWidth() - 12.0f, 1.0f);

    const auto f = medium (14.5f, 0.08f);
    const juce::String s (tr ("RESET ANALYSIS"));
    const float tw = theme::textWidth (f, s);
    const float total = tw + 30.0f;
    const float x = r.getCentreX() - total * 0.5f;
    drawResetIcon (g, { x + 9.0f, r.getCentreY() }, 7.0f, down ? goldLight : gold);
    g.setColour (over ? theme::text : theme::text.withAlpha (0.9f));
    g.setFont (f);
    g.drawText (s, juce::Rectangle<float> (x + 30.0f, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
}

//==============================================================================
void ControlsPanel::styleSlider (juce::Slider& s, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 86, 24);
    if (suffix.isNotEmpty()) s.setTextValueSuffix (suffix);
    s.setMouseDragSensitivity (300);
    s.setVelocityBasedMode (false);
}

void ControlsPanel::addRow (const juce::String& label, juce::Component& c, int height, bool fullWidth)
{
    rows.push_back ({ label, &c, height, fullWidth, {} });
    addAndMakeVisible (c);
}

void ControlsPanel::resized()
{
    auto b = getLocalBounds().reduced (18, 12);
    b.removeFromTop (38);
    for (auto& r : rows)
    {
        auto row = b.removeFromTop (r.height);
        b.removeFromTop (8);
        if (r.full || r.label.isEmpty())
        {
            r.labelArea = {};
            r.comp->setBounds (row);
        }
        else
        {
            r.labelArea = row.removeFromLeft (juce::roundToInt (row.getWidth() * 0.42f));
            r.comp->setBounds (row);
        }
    }
    notesArea = b;
}

void ControlsPanel::paint (juce::Graphics& g)
{
    g.fillAll (background);
    drawPanel (g, getLocalBounds().toFloat().reduced (0.5f));
    auto b = getLocalBounds().toFloat().reduced (18.0f, 12.0f);
    auto title = b.removeFromTop (26.0f);
    drawPanelTitle (g, title, panelTitle);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (title.getX(), title.getBottom() + 4.0f, title.getWidth(), 1.0f);
    g.setColour (gold);
    g.fillRect (title.getX(), title.getBottom() + 4.0f, 26.0f, 1.0f);

    for (auto& r : rows)
        if (! r.labelArea.isEmpty())
            drawSmallCaps (g, r.labelArea.toFloat(), r.label, silver, 12.0f);   // translated inside

    if (! notes.isEmpty())
    {
        g.setColour (dim);
        g.setFont (regular (13.0f));
        juce::StringArray translated;
        for (auto& n : notes) translated.add (tr (n));
        g.drawFittedText (translated.joinIntoString ("\n"), notesArea.reduced (0, 4), juce::Justification::topLeft, 8);
    }
}

//==============================================================================
MonitorControlPanel::MonitorControlPanel (AnalysisHub& h) : hub (h), proc (h.processor)
{
    setOpaque (true);
    auto& st = proc.getState();
    platformBox.addItemList (st.getParameter (ParamIDs::platform)->getAllValueStrings(), 1);
    platformBox.setTooltip ("Loudness target and true-peak ceiling of the delivery platform");
    addAndMakeVisible (platformBox);
    platformAtt = std::make_unique<ComboAttachment> (st, ParamIDs::platform, platformBox);

    for (auto* s : { &lufsSlider, &tpSlider })
    {
        ControlsPanel::styleSlider (*s);
        s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 96, 24);
        addChildComponent (*s);
    }
    lufsAtt = std::make_unique<SliderAttachment> (st, ParamIDs::customLufs, lufsSlider);
    tpAtt = std::make_unique<SliderAttachment> (st, ParamIDs::customTp, tpSlider);
    lufsSlider.setTextValueSuffix (" LUFS");
    tpSlider.setTextValueSuffix (" dBTP");

    ControlsPanel::styleSlider (rmsSlider);
    rmsSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 74, 24);
    rmsSlider.setTextValueSuffix (" dB");
    rmsSlider.setTooltip ("RMS target, same calibration as the RMS meter (gold line on the meter)");
    addAndMakeVisible (rmsSlider);
    rmsAtt = std::make_unique<SliderAttachment> (st, ParamIDs::rmsTarget, rmsSlider);

    resetButton.onClick = [this] { proc.requestReset(); };
    addAndMakeVisible (resetButton);
    refresh();
}

void MonitorControlPanel::refresh()
{
    const bool custom = (int) proc.getState().getRawParameterValue (ParamIDs::platform)->load() == pm::kCustomPlatformIndex;
    if (custom != lastCustom || lufsSlider.isVisible() != custom)
    {
        lastCustom = custom;
        lufsSlider.setVisible (custom);
        tpSlider.setVisible (custom);
        repaint();
    }
}

void MonitorControlPanel::resized()
{
    auto b = getLocalBounds().reduced (16, 10);
    b.removeFromTop (26);           // title
    resetButton.setBounds (b.removeFromBottom (32));
    targetLabel = b.removeFromTop (14);
    platformBox.setBounds (b.removeFromTop (26));
    b.removeFromTop (6);
    lufsLabel = b.removeFromTop (14);
    lufsRow = b.removeFromTop (24);
    b.removeFromTop (4);
    tpLabel = b.removeFromTop (14);
    tpRow = b.removeFromTop (24);
    b.removeFromTop (4);
    rmsLabel = b.removeFromTop (14);
    rmsRow = b.removeFromTop (24);
    lufsSlider.setBounds (lufsRow.withTrimmedRight (30));
    tpSlider.setBounds (tpRow.withTrimmedRight (30));
    rmsSlider.setBounds (rmsRow.withTrimmedRight (42));
}

void MonitorControlPanel::paint (juce::Graphics& g)
{
    g.fillAll (background);
    drawPanel (g, getLocalBounds().toFloat().reduced (0.5f));
    auto b = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    drawPanelTitle (g, b.removeFromTop (26.0f), "Monitor Control");
    drawSmallCaps (g, targetLabel.toFloat(), "Target", silver, 11.0f);

    const bool custom = lastCustom;
    drawSmallCaps (g, lufsLabel.toFloat(), "Loudness Target", silver, 11.0f);
    drawSmallCaps (g, tpLabel.toFloat(), "True Peak Limit", silver, 11.0f);
    drawSmallCaps (g, rmsLabel.toFloat(), "RMS Target", silver, 11.0f);

    // RMS this mix needs to reach the loudness target (same RMS algorithm as the meter)
    {
        const float target = proc.getTargetLufs();
        const float eq = hub.rmsEquivalentDb (target);
        const juce::String s = juce::String (target, 0) + " LUFS " + juce::String (juce::CharPointer_UTF8 ("\xe2\x89\x88 "))
                               + (eq > -99.f ? formatSigned (eq) : juce::String ("--")) + " RMS";
        g.setColour (goldLight);
        g.setFont (medium (11.0f, 0.06f));
        g.drawText (s, rmsLabel.toFloat(), juce::Justification::centredRight, false);
    }

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (auto* row : { &lufsRow, &tpRow, &rmsRow })
        g.fillRect ((float) row->getX(), (float) row->getBottom() + 2.0f, (float) row->getWidth(), 1.0f);

    // Distance from the RMS target (current RMS - target)
    {
        const float now = hub.display.rmsStereo;
        const float d = now - proc.getRmsTarget();
        g.setColour (now > -99.f ? (std::abs (d) <= 1.0f ? text : goldLight) : dim);
        g.setFont (medium (14.0f));
        g.drawText (now > -99.f ? formatSigned (d) : juce::String ("--"), rmsRow.toFloat().removeFromRight (40.0f),
                    juce::Justification::centredRight, false);
    }

    if (! custom)
    {
        g.setColour (text);
        g.setFont (regular (19.0f));
        g.drawText (juce::String (proc.getTargetLufs(), 1) + " LUFS", lufsRow.toFloat(), juce::Justification::centredLeft, false);
        g.drawText (juce::String (proc.getTruePeakLimit(), 1) + " dBTP", tpRow.toFloat(), juce::Justification::centredLeft, false);
    }

    drawTargetIcon (g, { (float) lufsRow.getRight() - 11.0f, (float) lufsRow.getCentreY() }, 8.0f, gold);
    drawShieldIcon (g, { (float) tpRow.getRight() - 11.0f, (float) tpRow.getCentreY() }, 9.0f, gold);
}

//==============================================================================
HeaderBar::HeaderBar()
{
    setOpaque (true);
    const char* names[] = { "MAIN", "SPECTRUM", "TONAL BALANCE", "STEREO", "SETTINGS" };
    for (int i = 0; i < 5; ++i)
    {
        auto* t = tabs.add (new Tab (names[i], i));
        t->onClick = [this, i] { setCurrentTab (i); if (onTabSelected) onTabSelected (i); };
        addAndMakeVisible (t);
    }
    tabs[0]->active = true;

   #if PEACE_CUSTOM_SIGNATURE
    customSignature = juce::ImageCache::getFromMemory (BinaryData::signature_png, BinaryData::signature_pngSize);
   #endif
}

void HeaderBar::setCurrentTab (int t)
{
    current = t;
    for (auto* tab : tabs) { tab->active = tab->index == t; tab->repaint(); }
    repaint();
}

void HeaderBar::resized()
{
    int x = 404;
    for (auto* t : tabs)
    {
        const int w = t->index == 2 ? 150 : (t->index == 0 ? 112 : 128);
        t->setBounds (x, 16, w, 40);
        x += w - 2;
    }
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff151517), 0, 0, juce::Colour (0xff0b0b0c), 0, r.getBottom(), false));
    g.fillRect (r);

    // brushed texture lines
    g.setColour (juce::Colours::white.withAlpha (0.012f));
    for (float y = 2.0f; y < r.getBottom(); y += 3.0f) g.fillRect (0.0f, y, r.getWidth(), 1.0f);

    // bottom edge with a gold glint under the active tab
    g.setColour (juce::Colours::black);
    g.fillRect (0.0f, r.getBottom() - 2.0f, r.getWidth(), 2.0f);
    g.setColour (border);
    g.fillRect (0.0f, r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    if (auto* t = tabs[current])
    {
        const float cx = (float) t->getBounds().getCentreX();
        juce::ColourGradient glint (gold.withAlpha (0.0f), cx - 260.0f, 0, gold.withAlpha (0.0f), cx + 260.0f, 0, false);
        glint.addColour (0.5, gold.withAlpha (0.75f));
        g.setGradientFill (glint);
        g.fillRect (cx - 260.0f, r.getBottom() - 1.0f, 520.0f, 1.0f);
    }

    drawLogo (g, { 22.0f, 11.0f, 72.0f, 50.0f });
    g.setColour (borderHi);
    g.fillRect (100.0f, 18.0f, 1.0f, 36.0f);

    g.setColour (text);
    g.setFont (light (31.0f, 0.14f));
    g.drawText ("PEACE MONITOR", juce::Rectangle<float> (116.0f, 10.0f, 290.0f, 34.0f), juce::Justification::centredLeft, false);
    {
        // Gold subtitle, same metallic gradient family as the logo and signature
        const auto area = juce::Rectangle<float> (117.0f, 43.0f, 290.0f, 16.0f);
        const auto f = medium (11.5f, 0.17f);
        const juce::String subtitle = tr ("PROFESSIONAL MASTERING ANALYZER");
        const float tw = theme::textWidth (f, subtitle);
        juce::ColourGradient sub (goldLight, area.getX(), area.getY(), gold, area.getX() + tw, area.getBottom(), false);
        sub.addColour (0.5, juce::Colour (0xfff6dc9a));
        g.setGradientFill (sub);
        g.setFont (f);
        g.drawText (subtitle, area, juce::Justification::centredLeft, false);
    }

    drawSignature (g, { (float) getWidth() - 202.0f, 9.0f, 186.0f, 56.0f }, customSignature);
}

void HeaderBar::Tab::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f, 1.0f);
    const float sk = 11.0f;
    juce::Path shape;
    shape.startNewSubPath (r.getX() + sk, r.getY());
    shape.lineTo (r.getRight(), r.getY());
    shape.lineTo (r.getRight() - sk, r.getBottom());
    shape.lineTo (r.getX(), r.getBottom());
    shape.closeSubPath();

    if (active)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2519), 0, r.getY(), juce::Colour (0xff15130f), 0, r.getBottom(), false));
        g.fillPath (shape);
        g.setColour (gold.withAlpha (0.9f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1b1e), 0, r.getY(), juce::Colour (0xff111113), 0, r.getBottom(), false));
        g.fillPath (shape);
        g.setColour (over ? borderHi.brighter (0.3f) : border);
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }

    const juce::Colour ink = active ? goldLight : (over ? theme::text : silver);
    const auto f = medium (14.0f, 0.05f);
    const juce::String label = tr (getName());
    const float tw = theme::textWidth (f, label);
    const float total = tw + 26.0f;
    const float x0 = r.getCentreX() - total * 0.5f;
    const float cy = r.getCentreY();

    // icon
    g.setColour (ink);
    juce::Path ic;
    switch (index)
    {
        case 0: for (int i = 0; i < 4; ++i) { const float h = 6.0f + (float) ((i * 5) % 9); ic.addRectangle (x0 + (float) i * 4.0f, cy + 7.0f - h, 2.6f, h); } break;
        case 1: { const float hs[] = { 5, 11, 14, 9, 6 }; for (int i = 0; i < 5; ++i) ic.addRectangle (x0 + (float) i * 3.4f, cy + 7.0f - hs[i], 2.0f, hs[i]); } break;
        case 2:
        {
            juce::Path c;
            c.startNewSubPath (x0, cy + 5.0f);
            c.cubicTo (x0 + 5.0f, cy - 9.0f, x0 + 10.0f, cy + 9.0f, x0 + 16.0f, cy - 6.0f);
            g.strokePath (c, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            break;
        }
        case 3:
            g.drawEllipse (x0, cy - 6.0f, 12.0f, 12.0f, 1.4f);
            g.drawEllipse (x0 + 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.4f);
            break;
        case 4:
        {
            const juce::Point<float> c (x0 + 8.0f, cy);
            for (int i = 0; i < 8; ++i)
            {
                juce::Path tooth;
                tooth.addRectangle (-1.6f, -8.0f, 3.2f, 3.5f);
                ic.addPath (tooth, juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::pi / 4.0f).translated (c));
            }
            g.drawEllipse (c.x - 5.2f, c.y - 5.2f, 10.4f, 10.4f, 1.8f);
            g.drawEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f, 1.2f);
            break;
        }
        default: break;
    }
    g.fillPath (ic);

    g.setFont (f);
    g.drawText (label, juce::Rectangle<float> (x0 + 26.0f, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
}

//==============================================================================
FooterBar::FooterBar (AnalysisHub& h) : hub (h)
{
    setOpaque (true);
    auto& st = hub.processor.getState();
    monoButton.setTooltip ("Sums the output to mono to check mono compatibility (metering is unaffected)");
    holdButton.setTooltip ("On: peak markers hold the maximum until Reset. Off: markers fall back after 2 s");
    addAndMakeVisible (monoButton);
    addAndMakeVisible (holdButton);
    monoAtt = std::make_unique<ButtonAttachment> (st, ParamIDs::mono, monoButton);
    // one switch for the gold target / limit line of every meter; each meter keeps its own Target box
    targetButton.setTooltip ("Shows or hides the gold target / limit line of every meter (LUFS, RMS and True Peak)");
    targetButton.onClick = [this]
    {
        const bool on = targetButton.getToggleState();
        auto& p = hub.processor;
        p.lufsTargetLine = on; p.rmsTargetLine = on; p.tpLimitLine = on;
    };
    addAndMakeVisible (targetButton);
    syncTarget();
    holdAtt = std::make_unique<ButtonAttachment> (st, ParamIDs::peakHold, holdButton);
    infoButton.onClick = [this] { if (onInfo) onInfo(); };
    infoButton.setTooltip ("About Peace Monitor");
    addAndMakeVisible (infoButton);
}

void FooterBar::resized()
{
    const int w = getWidth();   // anchored to the right edge (the window can be any width)
    // compact group on the right: TARGET  MONO  PEAK HOLD  (i)
    holdButton.setBounds (w - 196, 14, 136, 26);
    monoButton.setBounds (w - 312, 14, 108, 26);
    targetButton.setBounds (w - 438, 14, 118, 26);
    infoButton.setBounds (w - 52, 12, 30, 30);
}

void FooterBar::syncTarget()
{
    auto& p = hub.processor;
    const bool any = p.lufsTargetLine.load() || p.rmsTargetLine.load() || p.tpLimitLine.load();
    if (targetButton.getToggleState() != any) targetButton.setToggleState (any, juce::dontSendNotification);
}

void FooterBar::setUpdate (const juce::String& version, const juce::String& url)
{
    updateVersion = version;
    updateUrl = url;
    repaint();
}

void FooterBar::mouseUp (const juce::MouseEvent& e)
{
    if (updateUrl.isNotEmpty() && updateArea.contains (e.position))
        juce::URL (updateUrl).launchInDefaultBrowser();
}

void FooterBar::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (updateArea.contains (e.position) ? juce::MouseCursor::PointingHandCursor
                                                     : juce::MouseCursor::NormalCursor);
}

void FooterBar::InfoButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (over ? theme::text : silver);
    g.drawEllipse (r, 1.3f);
    g.setFont (semibold (15.0f));
    g.drawText ("i", r, juce::Justification::centred, false);
}

void FooterBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0f0f11), 0, 0, juce::Colour (0xff161618), 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (juce::Colours::black);
    g.fillRect (0.0f, 0.0f, r.getWidth(), 1.0f);
    g.setColour (border);
    g.fillRect (0.0f, 1.0f, r.getWidth(), 1.0f);

    g.setColour (silver);
    g.setFont (medium (15.0f, 0.1f));
    g.drawText ("PEACE AUDIO LABS", juce::Rectangle<float> (24.0f, 9.0f, 176.0f, 20.0f), juce::Justification::centredLeft, false);
    g.setColour (dim);
    g.setFont (regular (11.5f, 0.06f));
    g.drawText ("v" + juce::String (JucePlugin_VersionString),
                juce::Rectangle<float> (24.0f, 28.0f, 176.0f, 14.0f), juce::Justification::centredLeft, false);
    g.setColour (borderHi);
    g.fillRect (206.0f, 12.0f, 1.0f, 28.0f);

    // momentary loudness sparkline (last 20 s)
    {
        auto sp = juce::Rectangle<float> (220.0f, 12.0f, 140.0f, 28.0f);
        juce::Path p;
        const int N = AnalysisHub::historyLength;
        for (int i = 0; i < N; ++i)
        {
            const int idx = (hub.historyPos + 1 + i) % N;
            const float v = juce::jlimit (-48.0f, 0.0f, hub.momentaryHistory[idx]);
            const float x = sp.getX() + sp.getWidth() * (float) i / (float) (N - 1);
            const float y = juce::jmap (v, 0.0f, -48.0f, sp.getY(), sp.getBottom());
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (silver.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        const float ty = juce::jmap (juce::jlimit (-48.0f, 0.0f, hub.processor.getTargetLufs()), 0.0f, -48.0f, sp.getY(), sp.getBottom());
        g.setColour (gold.withAlpha (0.5f));
        g.fillRect (sp.getX(), ty, sp.getWidth(), 1.0f);
    }

    // status / alerts
    auto& rd = hub.readings;
    const float thr = hub.processor.getState().getRawParameterValue (ParamIDs::corrAlert)->load();
    const float tpMax = juce::jmax (pm::gainToDb (rd.truePeakMax[0].load()), pm::gainToDb (rd.truePeakMax[1].load()));
    const bool audible = rd.momentary.load() > -70.0f;

    juce::StringArray alerts;
    if (tpMax > hub.processor.getTruePeakLimit())
        alerts.add (tr ("TRUE PEAK OVER LIMIT") + "  " + formatSigned (tpMax) + " dBTP");

    // Phase alerts must persist for 0.5 s to show, and stay visible for 1.5 s (no flicker).
    juce::String phase;
    const juce::String dot (juce::CharPointer_UTF8 ("\xc2\xb7"));
    if (audible && rd.correlation.load() < thr)
        phase = tr ("PHASE ALERT") + "  " + dot + "  " + tr ("NEGATIVE CORRELATION");
    else if (audible)
        for (int b = 0; b < 4; ++b)
            if (rd.bandCorrelation[(size_t) b].load() < thr)
            {
                phase = tr ("PHASE ALERT") + "  " + dot + "  " + (lang::isSpanish() ? "BANDA " + viewhelpers::bandName (b) : viewhelpers::bandName (b) + " BAND");
                break;
            }
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (phase.isNotEmpty())
    {
        if (phaseAlertSince < 0.0) phaseAlertSince = now;
        if (now - phaseAlertSince >= 0.5) { lastPhaseAlert = phase; phaseAlertUntil = now + 1.5; }
    }
    else
        phaseAlertSince = -1.0;
    if (now < phaseAlertUntil && lastPhaseAlert.isNotEmpty())
        alerts.add (lastPhaseAlert);
    if (rd.peakMax[0].load() >= 1.0f || rd.peakMax[1].load() >= 1.0f)
        alerts.add (tr ("DIGITAL CLIP"));

    // reference text in the true middle of the plug-in; alerts may use the whole gap
    // between the sparkline and the switches
    const float gapL = 372.0f, gapR = r.getWidth() - 446.0f;
    auto centre = juce::Rectangle<float> (gapL, 0.0f, gapR - gapL, r.getHeight());
    updateArea = {};
    if (alerts.isEmpty() && updateVersion.isNotEmpty())
    {
        // New version notice (gold pill, click to download the installer)
        const juce::String s = tr ("NEW VERSION") + " " + updateVersion + " " + tr ("AVAILABLE") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + tr ("DOWNLOAD");
        const auto f = medium (12.5f, 0.12f);
        const float tw = theme::textWidth (f, s);
        updateArea = juce::Rectangle<float> (tw + 44.0f, 28.0f).withCentre (centre.getCentre());
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2519), 0, updateArea.getY(), juce::Colour (0xff15130f), 0, updateArea.getBottom(), false));
        g.fillRoundedRectangle (updateArea, 14.0f);
        g.setColour (gold.withAlpha (0.9f));
        g.drawRoundedRectangle (updateArea.reduced (0.5f), 14.0f, 1.0f);
        g.setColour (goldLight);
        g.fillEllipse (updateArea.getX() + 14.0f, updateArea.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setFont (f);
        g.drawText (s, updateArea.withTrimmedLeft (28.0f).withTrimmedRight (14.0f), juce::Justification::centred, false);
    }
    else if (alerts.isEmpty())
    {
        g.setColour (dim);
        g.setFont (regular (11.5f, 0.16f));
        const float half = juce::jmin (r.getCentreX() - gapL, gapR - r.getCentreX());
        centre = juce::Rectangle<float> (r.getCentreX() - half, 0.0f, half * 2.0f, r.getHeight());
        g.drawText (tr ("MASTERING REFERENCE") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  ITU-R BS.1770-4  "
                        + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  EBU R128",
                    centre, juce::Justification::centred, false);
    }
    else
    {
        const auto s = alerts.joinIntoString ("     ");
        float fh = 13.0f;   // smaller text when several alerts do not fit between the sparkline and the switches
        while (fh > 9.5f && theme::textWidth (medium (fh, 0.12f), s) + 18.0f > centre.getWidth()) fh -= 0.5f;
        const auto f = medium (fh, 0.12f);
        const float tw = theme::textWidth (f, s);
        const float x = centre.getCentreX() - (tw + 18.0f) * 0.5f;
        const bool blink = (juce::Time::getMillisecondCounter() / 500) % 2 == 0;
        g.setColour (alert.withAlpha (blink ? 1.0f : 0.35f));
        g.fillEllipse (x, centre.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (alert.brighter (0.15f));
        g.setFont (f);
        g.drawText (s, juce::Rectangle<float> (x + 18.0f, centre.getY(), tw + 4.0f, centre.getHeight()), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
void AboutOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto card = juce::Rectangle<float> (560.0f, 360.0f).withCentre (getLocalBounds().toFloat().getCentre());
    drawPanel (g, card, 10.0f);
    auto b = card.reduced (36.0f, 28.0f);

    drawLogo (g, b.removeFromTop (70.0f).withSizeKeepingCentre (90.0f, 66.0f));
    b.removeFromTop (8.0f);
    g.setColour (text);
    g.setFont (light (30.0f, 0.14f));
    g.drawText ("PEACE MONITOR", b.removeFromTop (36.0f), juce::Justification::centred, false);
    g.setColour (silver);
    g.setFont (regular (13.0f, 0.15f));
    g.drawText (tr ("PROFESSIONAL MASTERING ANALYZER") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  v" + JucePlugin_VersionString,
                b.removeFromTop (20.0f), juce::Justification::centred, false);
    b.removeFromTop (14.0f);
    g.setColour (dim);
    g.setFont (regular (14.0f));
    g.drawFittedText (tr ("Loudness per ITU-R BS.1770-4 and EBU R128 (Tech 3341 / 3342).\n"
                          "True peak with 4x oversampling (2x at 88.2/96 kHz).\n"
                          "Transparent analysis: the audio is never modified unless Mono is on."),
                      b.removeFromTop (60.0f).toNearestInt(), juce::Justification::centred, 3);
    b.removeFromTop (8.0f);
    g.setColour (gold);
    g.setFont (medium (13.0f, 0.2f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9 ")) + "PEACE AUDIO LABS", b.removeFromTop (18.0f), juce::Justification::centred, false);
    g.setColour (faint);
    g.setFont (regular (12.0f));
    g.drawText (tr ("Click anywhere to close"), b.removeFromBottom (16.0f), juce::Justification::centred, false);
}

//==============================================================================
MainPage::MainPage (AnalysisHub& h)
    : integrated (h, LevelMeterPanel::Kind::integrated), shortTerm (h, LevelMeterPanel::Kind::shortTerm),
      momentary (h, LevelMeterPanel::Kind::momentary), rms (h, LevelMeterPanel::Kind::rms),
      truePeak (h, LevelMeterPanel::Kind::truePeak), scope (h), bands (h), spectrum (h),
      slotA (h, h.processor.slotA), slotB (h, h.processor.slotB)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &integrated, &shortTerm, &momentary, &rms, &truePeak,
                                                                         &scope, &bands, &spectrum, &slotA, &slotB })
        addAndMakeVisible (c);
    for (auto* m : { &integrated, &shortTerm, &momentary, &rms, &truePeak })
        m->setOnExpand ([this] (LevelMeterPanel::Kind k) { if (onShowSolo) onShowSolo ((int) k); });
    scopeHiddenFlag = &h.processor.scopeHidden;
    bands.onToggleScope = [this] { setScopeHidden (scope.isVisible()); };
    setScopeHidden (h.processor.scopeHidden.load());
   #if PEACE_SNAPSHOT
    if (auto* s = std::getenv ("PEACE_SLOTS"))   // e.g. "2,3": preview of other panel choices
    {
        auto parts = juce::StringArray::fromTokens (s, ",", {});
        if (parts.size() == 2) { slotA.setView (parts[0].getIntValue()); slotB.setView (parts[1].getIntValue()); }
    }
    if (std::getenv ("PEACE_NOSCOPE") != nullptr) setScopeHidden (true);
    if (auto* cs = std::getenv ("PEACE_CENTRE_STYLE")) viewhelpers::centreStyle = juce::String (cs).getIntValue();
   #endif
}

void MainPage::resized()
{
    // Designed for 1280 x 580; any extra room (wide TV, tall window) goes to the panels that use it.
    const int ex = juce::jmax (0, getWidth() - 1280), ey = juce::jmax (0, getHeight() - 580);
    const int topH = 324 + ey * 56 / 100, botY = topH + 8, botH = getHeight() - botY;
    const int mw = ex / 10;   // meters widen a little
    int x = 16;
    for (auto* m : { &integrated, &shortTerm, &momentary, &truePeak, &rms })   // RMS last, True Peak before it
    {
        const int w = ((m == &rms) ? 224 : 120) + mw / 5;   // RMS is wider: L | Dynamic | R + its number block
        m->setBounds (x, 0, w, topH);
        x += w + 8;
    }
    const int rest = getWidth() - 16 - x;          // scope + bands share what is left (8 px gap)
    if (scope.isVisible())
    {
        const int scopeW = (rest - 8) * 43 / 100;   // the 4-band panel keeps room for its labels
        scope.setBounds (x, 0, scopeW, topH);
        bands.setBounds (x + scopeW + 8, 0, getWidth() - 16 - (x + scopeW + 8), topH);
    }
    else
        bands.setBounds (x, 0, rest, topH);         // vectorscope closed: the 4 bands take its place

    const int avail = getWidth() - 32 - 16;        // spectrum | slot A | slot B
    const int specW = avail * 684 / 1232, aW = avail * 316 / 1232;
    spectrum.setBounds (16, botY, specW, botH);
    slotA.setBounds (16 + specW + 8, botY, aW, botH);
    slotB.setBounds (16 + specW + 8 + aW + 8, botY, getWidth() - 16 - (16 + specW + 8 + aW + 8), botH);
}

void MainPage::setScopeHidden (bool hidden)
{
    scope.setVisible (! hidden);
    bands.expanded = hidden;
    if (scopeHiddenFlag != nullptr) *scopeHiddenFlag = hidden;
    resized();
    repaint();
}

juce::Rectangle<int> MainPage::tourArea (int target) const
{
    switch (target)
    {
        case TutorialOverlay::lufsMeters:    return integrated.getBounds().getUnion (momentary.getBounds());
        case TutorialOverlay::rmsMeter:      return rms.getBounds();
        case TutorialOverlay::truePeakMeter: return truePeak.getBounds();
        case TutorialOverlay::scope:         return scope.isVisible() ? scope.getBounds() : bands.getBounds();
        case TutorialOverlay::bands:         return bands.getBounds();
        case TutorialOverlay::spectrum:      return spectrum.getBounds();
        case TutorialOverlay::slotA:         return slotA.getBounds();
        case TutorialOverlay::slotB:         return slotB.getBounds();
        case TutorialOverlay::bothSlots:     return slotA.getBounds().getUnion (slotB.getBounds());
        default:                             return {};
    }
}

void MainPage::animate()
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &integrated, &shortTerm, &momentary, &rms, &truePeak,
                                                                         &scope, &bands, &spectrum })
        c->repaint();
    slotA.animate();
    slotB.animate();
}

//==============================================================================
SpectrumPage::SpectrumPage (AnalysisHub& h) : spectrum (h, true)
{
    auto& st = h.processor.getState();
    addAndMakeVisible (spectrum);
    addAndMakeVisible (side);

    mode.addItemList (st.getParameter (ParamIDs::specMode)->getAllValueStrings(), 1);
    speed.addItemList (st.getParameter (ParamIDs::specSpeed)->getAllValueStrings(), 1);
    smoothing.addItemList (st.getParameter (ParamIDs::specSmoothing)->getAllValueStrings(), 1);
    ControlsPanel::styleSlider (slope);
    slope.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 120, 22);
    slope.setTextValueSuffix (" dB/oct");

    side.addRow ("Channels", mode);
    side.addRow ("Speed", speed);
    side.addRow ("Smoothing", smoothing);
    side.addRow ("Slope", slope, 52);
    side.addNote ("Slope tilts the display around 1 kHz.\n4.5 dB/oct makes a typical master look flat.");
    side.addNote ("");
    side.addNote ("Hover the graph to read frequency, note and level.");
    side.addNote ("Double-click to clear the dashed peak curve.");

    modeAtt = std::make_unique<ComboAttachment> (st, ParamIDs::specMode, mode);
    speedAtt = std::make_unique<ComboAttachment> (st, ParamIDs::specSpeed, speed);
    smoothAtt = std::make_unique<ComboAttachment> (st, ParamIDs::specSmoothing, smoothing);
    slopeAtt = std::make_unique<SliderAttachment> (st, ParamIDs::specSlope, slope);
}

void SpectrumPage::resized()
{
    spectrum.setBounds (16, 0, getWidth() - 292, getHeight());
    side.setBounds (getWidth() - 268, 0, 252, getHeight());
}

//==============================================================================
TonalPage::TonalPage (AnalysisHub& h) : tonal (h, true), summary (h)
{
    addAndMakeVisible (tonal);
    addAndMakeVisible (summary);
}

void TonalPage::resized()
{
    tonal.setBounds (16, 0, getWidth() - 372, getHeight());
    summary.setBounds (getWidth() - 348, 0, 332, getHeight());
}

void TonalPage::Summary::paint (juce::Graphics& g)
{
    paintBackground (g);
    auto b = getLocalBounds().toFloat().reduced (18.0f, 10.0f);
    drawPanelTitle (g, b.removeFromTop (28.0f), "Balance Summary");
    b.removeFromTop (8.0f);

    const int genre = juce::jlimit (0, (int) pm::kGenres.size() - 1, (int) param (ParamIDs::genre));
    const auto& ref = pm::kGenres[(size_t) genre];
    drawSmallCaps (g, b.removeFromTop (16.0f), "Reference", dim, 11.5f);
    g.setColour (text);
    g.setFont (regular (22.0f));
    g.drawText (tr (ref.name), b.removeFromTop (30.0f), juce::Justification::centredLeft, false);
    b.removeFromTop (12.0f);

    bool valid = false;
    const auto dev = TonalBalanceView::computeDeviation (hub, valid);
    static const char* labels[] = { "Bass", "Low Mid", "High Mid", "High" };
    for (int i = 0; i < 4; ++i)
    {
        auto row = b.removeFromTop (40.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (row.getX(), row.getBottom() - 1.0f, row.getWidth(), 1.0f);
        drawSmallCaps (g, row, labels[i], silver, 12.5f);
        if (! valid) continue;
        const float d = dev[(size_t) i];
        juce::String verdict = tr (std::abs (d) <= 2.0f ? "IN RANGE" : (d > 0 ? "TOO MUCH" : "TOO LITTLE"));
        g.setColour (std::abs (d) <= 2.0f ? silver : goldLight);
        g.setFont (medium (11.5f, 0.08f));
        g.drawText (verdict, row.withTrimmedRight (78.0f), juce::Justification::centredRight, false);
        g.setColour (text);
        g.setFont (regular (19.0f));
        g.drawText (formatSigned (d) + " dB", row, juce::Justification::centredRight, false);
    }

    b.removeFromTop (22.0f);
    drawSmallCaps (g, b.removeFromTop (16.0f), "Typical loudness for this style", dim, 11.5f);
    auto& rd = hub.readings;
    auto line = [&] (const juce::String& name, const juce::String& typical, float value, float lo, float hi, const juce::String& unit)
    {
        auto row = b.removeFromTop (36.0f);
        drawSmallCaps (g, row.removeFromTop (16.0f), tr (name) + "   " + typical, silver, 12.0f);
        const bool has = value > -99.0f;
        g.setColour (! has ? dim : (value >= lo && value <= hi ? text : goldLight));
        g.setFont (regular (17.0f));
        g.drawText (tr ("Your mix:") + "  " + (has ? juce::String (value, 1) + unit : juce::String ("--")), row, juce::Justification::centredLeft, false);
    };
    const juce::String dash (juce::CharPointer_UTF8 (" \xe2\x80\x93 "));
    line ("Integrated", juce::String (ref.lufsLow, 0) + dash + juce::String (ref.lufsHigh, 0) + " LUFS", rd.integrated.load(), ref.lufsLow, ref.lufsHigh, " LUFS");
    line ("Loudness range", juce::String (ref.lraLow, 0) + dash + juce::String (ref.lraHigh, 0) + " LU",
          rd.integrated.load() > -99.f ? rd.loudnessRange.load() : -150.f, ref.lraLow, ref.lraHigh, " LU");

    g.setColour (faint);
    g.setFont (regular (12.5f));
    g.drawFittedText (tr ("Reference curves and loudness ranges are approximate guides taken from typical commercial releases. "
                          "Trust your ears and your references."), b.removeFromBottom (54.0f).toNearestInt(), juce::Justification::bottomLeft, 4);
}

//==============================================================================
StereoPage::StereoPage (AnalysisHub& h) : scope (h, true), bands (h), stats (h), history (h)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &scope, &bands, &stats, &history })
        addAndMakeVisible (c);
}

void StereoPage::resized()
{
    const int ex = juce::jmax (0, getWidth() - 1280), ey = juce::jmax (0, getHeight() - 580);
    const int scopeW = 480 + juce::jmin (ex / 3, ey);      // keeps the scope roughly square
    const int topH = 324 + ey * 56 / 100;
    const int x = 16 + scopeW + 8, restW = getWidth() - 16 - x;
    scope.setBounds (16, 0, scopeW, getHeight());
    bands.setBounds (x, 0, (restW - 8) / 2, topH);
    stats.setBounds (x + (restW - 8) / 2 + 8, 0, restW - (restW - 8) / 2 - 8, topH);
    history.setBounds (x, topH + 8, restW, getHeight() - topH - 8);
}

void StereoPage::animate()
{
    scope.repaint(); bands.repaint(); stats.repaint(); history.repaint();
}

//==============================================================================
SettingsPage::SettingsPage (PeaceMonitorProcessor& p) : proc (p)
{
    setOpaque (true);
    auto& st = proc.getState();

    auto slider = [&] (juce::Slider& s, const char* id, const juce::String& suffix = {})
    {
        ControlsPanel::styleSlider (s, suffix);
        sliderAtts.add (new SliderAttachment (st, id, s));
    };
    auto combo = [&] (juce::ComboBox& c, const char* id)
    {
        c.addItemList (st.getParameter (id)->getAllValueStrings(), 1);
        comboAtts.add (new ComboAttachment (st, id, c));
    };
    auto toggle = [&] (juce::ToggleButton& t, const char* id)
    {
        t.setButtonText ({});
        buttonAtts.add (new ButtonAttachment (st, id, t));
    };

    slider (x1, ParamIDs::xover1);
    slider (x2, ParamIDs::xover2);
    slider (x3, ParamIDs::xover3);
    crossovers.addRow ("Low  |  Low Mid", x1);
    crossovers.addRow ("Low Mid  |  High Mid", x2);
    crossovers.addRow ("High Mid  |  High", x3);
    crossovers.addRow ({}, defaultsButton, 32, true);
    crossovers.addNote ("Default bands: 20-120 Hz, 120-500 Hz,\n500 Hz-2 kHz and 2-20 kHz (Linkwitz-Riley 24 dB/oct).");
    defaultsButton.onClick = [this]
    {
        for (auto [id, v] : { std::pair<const char*, float> { ParamIDs::xover1, 120.f }, { ParamIDs::xover2, 500.f }, { ParamIDs::xover3, 2000.f } })
            if (auto* prm = proc.getState().getParameter (id))
                prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };

    combo (platform, ParamIDs::platform);
    slider (customLufs, ParamIDs::customLufs, " LUFS");
    slider (customTp, ParamIDs::customTp, " dBTP");
    toggle (autoReset, ParamIDs::autoReset);
    loudness.addRow ("Platform / Target", platform);
    loudness.addRow ("Custom Target", customLufs);
    loudness.addRow ("Custom TP Limit", customTp);
    loudness.addRow ("Reset on Play", autoReset);
    combo (numRefresh, ParamIDs::numRefresh);
    loudness.addRow ("Number Refresh", numRefresh);
    // One switch for the gold target / limit line of every meter (LUFS, RMS and True Peak, in every view).
    guideLines.setButtonText ({});
    guideLines.setTooltip ("Shows or hides the gold target / limit line of every meter (LUFS, RMS and True Peak)");
    guideLines.onClick = [this]
    {
        const bool on = guideLines.getToggleState();
        proc.lufsTargetLine = on;
        proc.rmsTargetLine = on;
        proc.tpLimitLine = on;
    };
    loudness.addRow ("Target Lines", guideLines, 28);
    loudness.addNote ("Custom values apply when the target is set to \"Custom\".");

    combo (mode, ParamIDs::specMode);
    combo (speed, ParamIDs::specSpeed);
    combo (smoothing, ParamIDs::specSmoothing);
    slider (slope, ParamIDs::specSlope, " dB/oct");
    combo (genre, ParamIDs::genre);
    spectrum.addRow ("Channels", mode);
    spectrum.addRow ("Speed", speed);
    spectrum.addRow ("Smoothing", smoothing);
    spectrum.addRow ("Slope", slope);
    spectrum.addRow ("Genre Reference", genre);

    slider (corrAlert, ParamIDs::corrAlert);
    toggle (autoGain, ParamIDs::scopeAutoGain);
    toggle (peakHold, ParamIDs::peakHold);
    toggle (mono, ParamIDs::mono);
    stereo.addRow ("Phase Alert Below", corrAlert, 22);
    stereo.addRow ("Scope Auto Gain", autoGain, 22);
    stereo.addRow ("Peak Hold", peakHold, 22);
    stereo.addRow ("Mono Monitoring", mono, 22);
    combo (rmsMode, ParamIDs::rmsMode);
    stereo.addRow ("RMS Calibration", rmsMode, 22);
    combo (corrMode, ParamIDs::corrMode);
    stereo.addRow ("Correlation Mode", corrMode, 22);
    combo (rmsScale, ParamIDs::rmsScale);
    stereo.addRow ("RMS Meter Scale", rmsScale, 22);

    for (juce::Component* c : std::initializer_list<juce::Component*> { &crossovers, &loudness, &spectrum, &stereo, &about })
        addAndMakeVisible (c);

    about.autoCheck.onClick = [this] { if (onAutoCheckChanged) onAutoCheckChanged (about.autoCheck.getToggleState()); };
    about.checkNow.onClick  = [this] { if (onCheckNow) onCheckNow(); };
    about.tutorial.onClick = [this] { if (onShowTutorial) onShowTutorial(); };
    about.language.onChange = [this] { if (onLanguageChanged) onLanguageChanged (about.language.getSelectedId() == 2 ? 1 : 0); };
}

void SettingsPage::animate()
{
    // follow the switches of the big windows: on while any family still shows its line
    const bool any = proc.lufsTargetLine.load() || proc.rmsTargetLine.load() || proc.tpLimitLine.load();
    if (guideLines.getToggleState() != any)
        guideLines.setToggleState (any, juce::dontSendNotification);
}

void SettingsPage::setLanguage (int language)
{
    about.language.setSelectedId (language == 1 ? 2 : 1, juce::dontSendNotification);
}

void SettingsPage::resized()
{
    const int colW = (getWidth() - 32 - 18) / 3, topH = 300 + juce::jmax (0, getHeight() - 580) / 2;
    crossovers.setBounds (16, 0, colW, topH);
    loudness.setBounds (16 + colW + 9, 0, colW, topH);
    spectrum.setBounds (16 + 2 * (colW + 9), 0, getWidth() - 16 - (16 + 2 * (colW + 9)), topH);
    stereo.setBounds (16, topH + 8, colW, getHeight() - topH - 8);
    about.setBounds (16 + colW + 9, topH + 8, getWidth() - 16 - (16 + colW + 9), getHeight() - topH - 8);
}

SettingsPage::About::About()
{
    setOpaque (true);
    addAndMakeVisible (autoCheck);
    addAndMakeVisible (checkNow);
    addAndMakeVisible (tutorial);
    language.addItem ("English", 1);
    language.addItem (juce::String (juce::CharPointer_UTF8 ("Espa\xc3\xb1ol")), 2);
    language.setSelectedId (1, juce::dontSendNotification);
    addAndMakeVisible (language);
}

void SettingsPage::About::resized()
{
    auto b = getLocalBounds().reduced (28, 22);
    auto row = b.removeFromBottom (28);
    row.removeFromBottom (0);
    checkNow.setBounds (row.removeFromRight (120));
    row.removeFromRight (12);
    autoCheck.setBounds (row.removeFromRight (250));
    row.removeFromRight (12);
    tutorial.setBounds (row.removeFromRight (130));
    language.setBounds (getWidth() - 28 - 150, 22, 150, 30);
}

void SettingsPage::setUpdateState (bool autoCheckOn, const juce::String& status, const juce::String& arg)
{
    about.autoCheck.setToggleState (autoCheckOn, juce::dontSendNotification);
    about.statusKey = status;
    about.statusArg = arg;
    about.repaint();
}

void SettingsPage::About::paint (juce::Graphics& g)
{
    g.fillAll (background);
    drawPanel (g, getLocalBounds().toFloat().reduced (0.5f));
    auto b = getLocalBounds().toFloat().reduced (28.0f, 22.0f);
    auto left = b.removeFromLeft (170.0f);
    drawLogo (g, left.withSizeKeepingCentre (130.0f, 100.0f));
    b.removeFromLeft (24.0f);

    g.setColour (text);
    g.setFont (light (30.0f, 0.14f));
    {
        auto titleRow = b.removeFromTop (38.0f);
        g.drawText ("PEACE MONITOR", titleRow, juce::Justification::centredLeft, false);
        // Language selector label (both languages, so anyone can find it)
        drawSmallCaps (g, titleRow.withTrimmedRight (162.0f).withTrimmedTop (2.0f), "LANGUAGE / IDIOMA", gold, 11.5f,
                       juce::Justification::centredRight);
    }
    g.setColour (silver);
    g.setFont (regular (13.0f, 0.15f));
    g.drawText (tr ("PROFESSIONAL MASTERING ANALYZER") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + tr ("VERSION") + " " + JucePlugin_VersionString,
                b.removeFromTop (20.0f), juce::Justification::centredLeft, false);
    b.removeFromTop (14.0f);
    g.setColour (dim);
    g.setFont (regular (14.5f));
    g.drawFittedText (tr ("Loudness: ITU-R BS.1770-4 K-weighting and gating, EBU R128 momentary (400 ms), short-term (3 s), "
                          "integrated and loudness range (EBU Tech 3342).\n"
                          "Peaks: sample peak and true peak (4x oversampling up to 48 kHz, 2x up to 96 kHz).\n"
                          "RMS: 300 ms window in dBFS, AES17 calibration (a sine reads its peak value) + Dynamic (peak - RMS).\n"
                          "Stereo: correlation, 4-band correlation, width, mid/side and vectorscope."),
                      b.removeFromTop (110.0f).toNearestInt(), juce::Justification::topLeft, 8);
    auto controls = b.removeFromBottom (28.0f);   // update toggle + Check Now live here
    g.setColour (silver);
    g.setFont (regular (12.5f));
    juce::String status;
    if (statusKey == "New version")     status = tr ("New version") + " " + statusArg + " " + tr ("available") + ".";
    else if (statusKey == "Up to date") status = tr ("Up to date") + " (" + tr ("version") + " " + statusArg + ").";
    else                                status = tr (statusKey);
    g.drawText (status, controls.withTrimmedRight (532.0f), juce::Justification::centredLeft, true);
    b.removeFromBottom (6.0f);
    g.setColour (gold);
    g.setFont (medium (13.0f, 0.2f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9 ")) + "PEACE AUDIO LABS  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  " + tr ("DESIGNED BY") + " NACHO PEACE",
                b.removeFromBottom (20.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
//  SINGLE BIG METER
//==============================================================================
SoloMeterView::SoloMeterView (AnalysisHub& h) : hub (h)
{
    setOpaque (true);
    addAndMakeVisible (resetButton);
    addAndMakeVisible (backIcon);
    backIcon.setTooltip ("Back to the full view");
    backIcon.onClick = [this] { if (onBack) onBack(); };
    resetButton.onClick = [this] { hub.processor.requestReset(); };
}

void SoloMeterView::setKind (int kind)
{
    kind = juce::jlimit (0, (int) LevelMeterPanel::Kind::truePeak, kind);
    if (groupOf (kind) == 0) kind = 0;   // integrated, short-term and momentary share one window
    if (kind == currentKind && meter != nullptr) return;
    currentKind = kind;
    meter = std::make_unique<LevelMeterPanel> (hub, (LevelMeterPanel::Kind) kind);
    meter->setLarge (true);
    addAndMakeVisible (*meter);
    resetButton.setVisible (groupOf (kind) == 0);   // RMS / True Peak: only LEFT / switch / RIGHT below, like bx_meter
    resized();
    repaint();
}

void SoloMeterView::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (46);
    backIcon.setBounds (getWidth() - 32, 13, 20, 20);   // vertically centred with the logo (y 8..38)
    if (resetButton.isVisible())
        resetButton.setBounds (b.removeFromBottom (44).reduced (10, 8));
    if (meter != nullptr) meter->setBounds (b.reduced (6, 0).withTrimmedBottom (resetButton.isVisible() ? 0 : 6));
}

void SoloMeterView::paint (juce::Graphics& g)
{
    // One continuous graphite surface for the whole window (header and meter as one piece).
    auto r = getLocalBounds().toFloat();
    juce::ColourGradient grad (panelHi, 0, 0, panel, 0, r.getBottom(), false);
    grad.addColour (0.3, panel.brighter (0.02f));
    g.setGradientFill (grad);
    g.fillRect (r);
    // brushed texture, very subtle, over everything
    g.setColour (juce::Colours::white.withAlpha (0.010f));
    for (float y = 2.0f; y < r.getBottom(); y += 3.0f) g.fillRect (0.0f, y, r.getWidth(), 1.0f);

    g.setColour (juce::Colours::white);   // full opacity for the logo image
    drawLogo (g, { 10.0f, 8.0f, 40.0f, 30.0f });
    g.setColour (text);
    g.setFont (light (15.0f, 0.14f));
    g.drawText ("PEACE MONITOR", juce::Rectangle<float> (56.0f, 9.0f, r.getWidth() - 64.0f, 17.0f), juce::Justification::centredLeft, false);
    g.setColour (gold);
    g.setFont (medium (8.5f, 0.2f));
    g.drawText ("PEACE AUDIO LABS", juce::Rectangle<float> (57.0f, 26.0f, r.getWidth() - 64.0f, 11.0f), juce::Justification::centredLeft, false);

    // fine gold hairline under the brand, fading at both ends
    const float cx = r.getCentreX(), y = 45.0f;
    juce::ColourGradient glint (gold.withAlpha (0.0f), 12.0f, y, gold.withAlpha (0.0f), r.getRight() - 12.0f, y, false);
    glint.addColour (0.5, gold.withAlpha (0.45f));
    g.setGradientFill (glint);
    g.fillRect (12.0f, y, r.getWidth() - 24.0f, 1.0f);
    juce::ignoreUnused (cx);
}

void SoloMeterView::CompactReset::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25252a), 0, r.getY(), juce::Colour (0xff141416), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (down ? gold : (over ? silver.withAlpha (0.7f) : borderHi));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const auto f = medium (13.0f, 0.1f);
    const juce::String s (tr ("RESET"));
    const float tw = theme::textWidth (f, s), total = tw + 24.0f, x = r.getCentreX() - total * 0.5f;
    drawResetIcon (g, { x + 7.0f, r.getCentreY() }, 6.0f, down ? goldLight : gold);
    g.setColour (over ? theme::text : theme::text.withAlpha (0.9f));
    g.setFont (f);
    g.drawText (s, juce::Rectangle<float> (x + 24.0f, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
}

//==============================================================================
//  SWITCHABLE PANELS (main page)
//==============================================================================
const char* SwitchableSlot::viewTitle (int v)
{
    static const char* titles[] = { "Tonal Balance", "Monitor Control", "Loudness History", "Punch & Dynamics", "Peaks & Clips",
                                    "VU Meter", "Stereo Vectorscope" };
    return titles[juce::jlimit (0, (int) numViews - 1, v)];
}

SwitchableSlot::SwitchableSlot (AnalysisHub& h, std::atomic<int>& c)
    : choice (c), tonal (h), control (h), insight (h), vu (h), scope (h)
{
    addChildComponent (tonal);
    addChildComponent (control);
    addChildComponent (insight);
    addChildComponent (vu);
    addChildComponent (scope);
    scope.titleLeft = true;
    addAndMakeVisible (titleButton);
    titleButton.onClick = [this] { showMenu(); };
    setView (choice.load());
}

void SwitchableSlot::setView (int v)
{
    v = juce::jlimit (0, (int) numViews - 1, v);
    current = v;
    choice = v;
    tonal.setVisible (v == tonalView);
    control.setVisible (v == controlView);
    insight.setVisible (v >= historyView && v <= peaksView);
    vu.setVisible (v == vuView);
    scope.setVisible (v == scopeView);
    if (v == historyView) insight.setMode (InsightPanel::Mode::loudnessHistory);
    if (v == punchView)   insight.setMode (InsightPanel::Mode::punch);
    if (v == peaksView)   insight.setMode (InsightPanel::Mode::peaksLog);
    titleButton.toFront (false);
    resized();
    repaint();
}

void SwitchableSlot::resized()
{
    for (juce::Component* c : { (juce::Component*) &tonal, (juce::Component*) &control, (juce::Component*) &insight,
                                (juce::Component*) &vu, (juce::Component*) &scope })
        c->setBounds (getLocalBounds());
    // the title row is the click area (the arrow is drawn right after the title, in the current language;
    // on the wide Tonal Balance panel the genre box on the right stays clickable)
    const int reserve = (current == tonalView && getWidth() >= 290) ? 160 : 16;
    titleButton.setBounds (current == controlView ? 10 : 8, 6, getWidth() - (current == controlView ? 10 : 8) - reserve, 30);
}

void SwitchableSlot::animate()
{
    if (current == controlView) { control.refresh(); control.repaint(); }
    else if (current == tonalView) tonal.repaint();
    else if (current == vuView) vu.repaint();
    else if (current == scopeView) scope.repaint();
    else insight.repaint();
}

void SwitchableSlot::showMenu (juce::Component* embedIn)
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader (tr ("Show in this panel"));
    for (int v = 0; v < numViews; ++v)
        m.addItem (v + 1, tr (viewTitle (v)), true, v == current);
    juce::Component::SafePointer<SwitchableSlot> safe (this);
    auto options = juce::PopupMenu::Options().withTargetComponent (&titleButton).withMinimumWidth (200);
    if (embedIn != nullptr) options = options.withParentComponent (embedIn);
    m.showMenuAsync (options,
                     [safe] (int r) { if (safe != nullptr && r > 0) safe->setView (r - 1); });
}

void SwitchableSlot::TitleButton::paintButton (juce::Graphics& g, bool over, bool)
{
    // small arrow right after the panel title; the title itself is drawn by the panel
    const auto title = lang::upper (tr (viewTitle (owner.current)));
    const float tw = theme::textWidth (theme::medium (15.5f, 0.06f), title);
    const float x = juce::jmin ((float) getWidth() - 12.0f, 6.0f + tw + 12.0f);
    const float cy = (float) getHeight() * 0.5f + 1.0f;
    if (over)
    {
        g.setColour (theme::gold.withAlpha (0.10f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().withWidth (juce::jmin ((float) getWidth(), x + 16.0f)), 5.0f);
    }
    juce::Path arrow;
    arrow.addTriangle (x, cy - 3.0f, x + 9.0f, cy - 3.0f, x + 4.5f, cy + 3.0f);
    g.setColour (over ? theme::goldLight : theme::gold);
    g.fillPath (arrow);
}

//==============================================================================
//  TUTORIAL (first run)
//==============================================================================
namespace
{
struct TourStep
{
    int target;                    // TutorialOverlay::Target highlighted (0 = none)
    const char* title;
    const char* text;
};

// Areas follow the editor layout (pages start at y = 80).
const TourStep kTour[] = {
    { TutorialOverlay::none, "Welcome to Peace Monitor",
      "This short tour shows what each part of the plugin does. You can skip it at any time and open it again from Settings." },
    { TutorialOverlay::tabs, "Pages",
      "Switch between the Main view, the big Spectrum, Tonal Balance, Stereo and Settings." },
    { TutorialOverlay::lufsMeters, "Loudness (LUFS)",
      "Integrated: the loudness of the whole song (what the streaming platforms measure). Short-term: the last 3 seconds. Momentary: the last 0.4 seconds. The gold line is your target." },
    { TutorialOverlay::truePeakMeter, "True Peak",
      "The real peak level, including the peaks between samples. If it goes over the limit of your platform the number turns red and a warning appears at the bottom." },
    { TutorialOverlay::rmsMeter, "RMS and Dynamic",
      "RMS level of the left and right side (AES17, like bx_meter). The gold columns in the middle show the dynamic (peak minus RMS): long columns mean punch, very short columns mean a very compressed master. The gold line is your RMS target." },
    { TutorialOverlay::scope, "Vectorscope, balance and correlation",
      "The cloud shows the stereo image. Balance tells you if one side is louder. Correlation close to +1 is safe in mono; below 0 means phase problems." },
    { TutorialOverlay::bands, "4-band correlation",
      "Correlation of each frequency band. The lows should stay close to +1 so the bass stays solid in mono." },
    { TutorialOverlay::spectrum, "Spectrum",
      "Frequency content of your mix. Hover the graph to read frequency, note and level. The Spectrum page has a bigger view and its settings." },
    { TutorialOverlay::slotA, "Tonal balance",
      "Compares your mix with the chosen genre. The grey band is the typical range; arrows mark the bands with too much or too little energy." },
    { TutorialOverlay::slotB, "Monitor control",
      "Choose the platform: it sets the loudness target and the true peak limit. RMS target is your own RMS goal; the gold text shows the RMS your mix needs to reach the platform loudness. Reset Analysis clears every measurement." },
    { TutorialOverlay::bothSlots, "Panels you can switch",
      "Click the title of either of these two panels (the small gold arrow) to choose what it shows. Your choice is saved with the project." },
    { TutorialOverlay::bothSlots, "What each panel shows",
      "Tonal Balance and Monitor Control as you just saw. Loudness History: the loudness of the last 3 minutes. Punch & Dynamics: tells you if the master is squashed or punchy. Peaks & Clips: counts the true peak overs and clips." },
    { TutorialOverlay::footerControls, "Mono, Peak Hold and About",
      "Mono sums the output to check mono compatibility (only what you hear changes, never the meters). Peak Hold keeps the highest peaks until Reset. The i button shows information about Peace Monitor." },
    { TutorialOverlay::settingsTab, "Settings",
      "Language, crossovers, targets, display options, updates and this tutorial live here. Enjoy your mastering!" },
};
constexpr int kTourSteps = (int) (sizeof (kTour) / sizeof (kTour[0]));
}

TutorialOverlay::TutorialOverlay()
{
    setInterceptsMouseClicks (true, true);
    setWantsKeyboardFocus (true);
    for (auto* b : { &back, &next, &skip })
        addAndMakeVisible (b);
    back.onClick = [this] { goTo (step - 1); };
    next.onClick = [this] { if (step >= kTourSteps - 1) finish(); else goTo (step + 1); };
    skip.onClick = [this] { finish(); };
}

int TutorialOverlay::getNumSteps() const noexcept { return kTourSteps; }

juce::Rectangle<float> TutorialOverlay::areaOf (int target) const
{
    return (target == none || ! areaFor) ? juce::Rectangle<float>() : areaFor (target);
}

void TutorialOverlay::start (int firstStep)
{
    setVisible (true);
    toFront (true);
    goTo (firstStep);
}

void TutorialOverlay::goTo (int s)
{
    step = juce::jlimit (0, kTourSteps - 1, s);
    back.setVisible (step > 0);
    next.setButtonText (step == kTourSteps - 1 ? "Start" : "Next");
    skip.setVisible (step < kTourSteps - 1);
    resized();
    repaint();
}

void TutorialOverlay::finish()
{
    setVisible (false);
    if (onFinished) onFinished();
}

bool TutorialOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)     { finish(); return true; }
    if (k == juce::KeyPress::rightKey || k == juce::KeyPress::returnKey) { next.triggerClick(); return true; }
    if (k == juce::KeyPress::leftKey && step > 0) { goTo (step - 1); return true; }
    return false;
}

juce::Rectangle<float> TutorialOverlay::cardBounds() const
{
    const float w = 470.0f, h = 236.0f;
    const auto bounds = getLocalBounds().toFloat().reduced (14.0f);
    const auto a = areaOf (kTour[step].target);
    if (a.isEmpty())
        return juce::Rectangle<float> (w + 40.0f, h + 20.0f).withCentre (bounds.getCentre());

    auto fit = [&] (juce::Rectangle<float> c) { return bounds.contains (c); };
    const float cx = juce::jlimit (bounds.getX() + w * 0.5f, bounds.getRight() - w * 0.5f, a.getCentreX());
    const float cy = juce::jlimit (bounds.getY() + h * 0.5f, bounds.getBottom() - h * 0.5f, a.getCentreY());
    const juce::Rectangle<float> options[] = {
        { cx - w * 0.5f, a.getBottom() + 16.0f, w, h },          // below
        { cx - w * 0.5f, a.getY() - 16.0f - h, w, h },           // above
        { a.getRight() + 16.0f, cy - h * 0.5f, w, h },           // right
        { a.getX() - 16.0f - w, cy - h * 0.5f, w, h },           // left
    };
    for (auto& c : options)
        if (fit (c)) return c;
    return juce::Rectangle<float> (w, h).withCentre (bounds.getCentre());   // big areas: card on top, centred
}

void TutorialOverlay::resized()
{
    auto c = cardBounds().reduced (22.0f, 18.0f);
    auto row = c.removeFromBottom (32.0f).toNearestInt();
    next.setBounds (row.removeFromRight (110));
    row.removeFromRight (10);
    back.setBounds (row.removeFromRight (100));
    skip.setBounds (row.removeFromLeft (120));
}

void TutorialOverlay::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    const auto area = areaOf (kTour[step].target);

    // dim everything except the highlighted area
    juce::Path dimPath;
    dimPath.addRectangle (all);
    if (! area.isEmpty())
    {
        dimPath.addRoundedRectangle (area, 8.0f);
        dimPath.setUsingNonZeroWinding (false);
    }
    g.setColour (juce::Colours::black.withAlpha (0.74f));
    g.fillPath (dimPath);

    if (! area.isEmpty())
    {
        g.setColour (gold.withAlpha (0.25f));
        g.drawRoundedRectangle (area.expanded (3.0f), 10.0f, 4.0f);
        g.setColour (goldLight);
        g.drawRoundedRectangle (area, 8.0f, 1.6f);
    }

    // card
    const auto card = cardBounds();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (card.translated (0.0f, 4.0f).expanded (2.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff202024), 0, card.getY(), juce::Colour (0xff141416), 0, card.getBottom(), false));
    g.fillRoundedRectangle (card, 10.0f);
    g.setColour (gold.withAlpha (0.85f));
    g.drawRoundedRectangle (card.reduced (0.5f), 10.0f, 1.2f);

    auto b = card.reduced (22.0f, 18.0f);
    auto top = b.removeFromTop (18.0f);
    g.setColour (dim);
    g.setFont (medium (11.5f, 0.12f));
    g.drawText (juce::String (step + 1) + " / " + juce::String (kTourSteps), top, juce::Justification::centredRight, false);
    g.setColour (gold);
    g.drawText (lang::upper (tr ("Quick tour")), top, juce::Justification::centredLeft, false);
    b.removeFromTop (6.0f);
    g.setColour (theme::text);
    g.setFont (medium (19.0f, 0.02f));
    const auto& s = kTour[step];
    g.drawText (tr (s.title), b.removeFromTop (26.0f), juce::Justification::centredLeft, true);
    b.removeFromTop (6.0f);
    b.removeFromBottom (40.0f);
    g.setColour (silver);
    g.setFont (regular (14.5f));
    g.drawFittedText (tr (s.text), b.toNearestInt(), juce::Justification::topLeft, 6, 0.95f);
}
