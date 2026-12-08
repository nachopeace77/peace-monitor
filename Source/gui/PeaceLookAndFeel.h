// Peace Monitor - Peace Audio inc.
#pragma once

#include "Theme.h"

class PeaceLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PeaceLookAndFeel()
    {
        using namespace theme;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::ComboBox::backgroundColourId, well);
        setColour (juce::ComboBox::outlineColourId, borderHi);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, gold);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141416));
        setColour (juce::PopupMenu::textColourId, silver);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff232327));
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff17171a));
        setColour (juce::TooltipWindow::textColourId, silver);
        setColour (juce::TooltipWindow::outlineColourId, borderHi);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, border);
        setColour (juce::Slider::textBoxBackgroundColourId, well);
        setColour (juce::Slider::textBoxHighlightColourId, goldDark);
        setColour (juce::Label::textColourId, text);
        setDefaultSansSerifTypeface (Fonts::get().regular);
    }

    // ------------------------------------------------------------------ ComboBox
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace theme;
        auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (box.isMouseOver (true) ? silver.withAlpha (0.55f) : borderHi);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);

        const float ax = (float) width - 18.0f, ay = (float) height * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (ax - 5.0f, ay - 2.5f);
        arrow.lineTo (ax, ay + 2.5f);
        arrow.lineTo (ax + 5.0f, ay - 2.5f);
        g.setColour (gold);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox& b) override { return theme::medium (juce::jmin (16.0f, (float) b.getHeight() * 0.55f)); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getPopupMenuFont() override { return theme::regular (15.0f); }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (theme::borderHi);
        g.drawRect (0, 0, width, height, 1);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* colour) override
    {
        if (isSeparator || hasSubMenu || icon != nullptr || colour != nullptr || shortcut.isNotEmpty())
        {
            LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu,
                                               tr (text), shortcut, icon, colour);
            return;
        }
        auto r = area.toFloat();
        if (isHighlighted && isActive)
        {
            g.setColour (findColour (juce::PopupMenu::highlightedBackgroundColourId));
            g.fillRect (r);
        }
        if (isTicked)
        {
            g.setColour (theme::gold);
            g.fillRect (r.getX() + 6.0f, r.getCentreY() - 6.0f, 2.0f, 12.0f);
        }
        g.setColour (isTicked ? theme::text : (isHighlighted ? theme::text : theme::silver));
        g.setFont (getPopupMenuFont());
        g.drawText (tr (text), r.withTrimmedLeft (16.0f), juce::Justification::centredLeft, true);
    }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
    {
        LookAndFeel_V4::getIdealPopupMenuItemSize (tr (text), isSeparator, standardHeight, w, h);
    }

    /** Combo boxes show their (English) item text translated. */
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (dynamic_cast<juce::ComboBox*> (label.getParentComponent()) == nullptr || label.isBeingEdited())
        {
            LookAndFeel_V4::drawLabel (g, label);
            return;
        }
        g.fillAll (label.findColour (juce::Label::backgroundColourId));
        g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
        g.setFont (getLabelFont (label));
        const auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
        g.drawFittedText (tr (label.getText()), area, label.getJustificationType(),
                          juce::jmax (1, (int) ((float) area.getHeight() / g.getCurrentFont().getHeight())),
                          label.getMinimumHorizontalScale());
    }

    // ------------------------------------------------------------------ Sliders (flat bar)
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float, float,
                           const juce::Slider::SliderStyle, juce::Slider& s) override
    {
        using namespace theme;
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
        auto track = r.withSizeKeepingCentre (r.getWidth(), 6.0f);
        g.setColour (well);
        g.fillRoundedRectangle (track, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (track, 3.0f, 1.0f);

        auto fill = track.withRight (sliderPos);
        juce::ColourGradient gr (silver.withAlpha (0.35f), fill.getX(), 0, silver.withAlpha (0.8f), fill.getRight(), 0, false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (fill, 3.0f);

        const float kx = sliderPos, ky = r.getCentreY();
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillEllipse (kx - 8.0f, ky - 8.0f, 16.0f, 16.0f);
        juce::ColourGradient knob (juce::Colour (0xffe7e8eb), kx, ky - 7.0f, juce::Colour (0xff8a8e96), kx, ky + 7.0f, false);
        g.setGradientFill (knob);
        g.fillEllipse (kx - 6.5f, ky - 6.5f, 13.0f, 13.0f);
        g.setColour (s.isMouseOverOrDragging() ? gold : goldDark);
        g.fillEllipse (kx - 2.0f, ky - 2.0f, 4.0f, 4.0f);
    }

    juce::Font getLabelFont (juce::Label& l) override
    {
        if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
            return theme::medium (15.0f);
        return LookAndFeel_V4::getLabelFont (l);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (theme::medium (15.0f));
        l->setColour (juce::Label::textColourId, theme::text);
        l->setColour (juce::Label::backgroundColourId, theme::well);
        l->setColour (juce::Label::outlineColourId, theme::border);
        l->setColour (juce::TextEditor::backgroundColourId, theme::well);
        l->setColour (juce::TextEditor::textColourId, theme::text);
        l->setColour (juce::TextEditor::highlightColourId, theme::goldDark);
        l->setJustificationType (juce::Justification::centredRight);
        return l;
    }

    // ------------------------------------------------------------------ Toggle (switch)
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        using namespace theme;
        auto r = b.getLocalBounds().toFloat();
        const float sw = 34.0f, sh = 18.0f;
        auto sr = juce::Rectangle<float> (r.getRight() - sw - 1.0f, r.getCentreY() - sh * 0.5f, sw, sh);

        g.setColour (over ? text : silver);
        g.setFont (medium (14.0f, 0.08f));
        g.drawText (lang::upper (tr (b.getButtonText())), r.withRight (sr.getX() - 10.0f), juce::Justification::centredRight, false);

        const bool on = b.getToggleState();
        g.setColour (well);
        g.fillRoundedRectangle (sr, sh * 0.5f);
        g.setColour (on ? gold.withAlpha (0.55f) : borderHi);
        g.drawRoundedRectangle (sr.reduced (0.5f), sh * 0.5f, 1.0f);

        const float d = sh - 5.0f;
        const float kx = on ? sr.getRight() - d - 2.5f : sr.getX() + 2.5f;
        auto knob = juce::Rectangle<float> (kx, sr.getY() + 2.5f, d, d);
        if (on)
        {
            g.setColour (gold.withAlpha (0.25f));
            g.fillEllipse (knob.expanded (3.0f));
            juce::ColourGradient gg (goldLight, knob.getX(), knob.getY(), goldDark, knob.getRight(), knob.getBottom(), false);
            g.setGradientFill (gg);
        }
        else
        {
            juce::ColourGradient sg (juce::Colour (0xff9a9da4), knob.getX(), knob.getY(), juce::Colour (0xff4a4c51), knob.getRight(), knob.getBottom(), false);
            g.setGradientFill (sg);
        }
        g.fillEllipse (knob);
    }

    // ------------------------------------------------------------------ Buttons
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace theme;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        juce::ColourGradient gr (juce::Colour (0xff222226), r.getX(), r.getY(), juce::Colour (0xff141416), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (down ? gold : (over ? silver.withAlpha (0.6f) : borderHi));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return theme::medium (juce::jmin (15.0f, (float) h * 0.45f), 0.08f); }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                         .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (tr (b.getButtonText()), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 1, 0.8f);
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        return LookAndFeel_V4::getTooltipBounds (tr (tip), pos, parent);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        g.fillAll (findColour (juce::TooltipWindow::backgroundColourId));
        g.setColour (theme::borderHi);
        g.drawRect (0, 0, width, height);
        g.setColour (theme::silver);
        g.setFont (theme::regular (14.0f));
        g.drawFittedText (tr (text), juce::Rectangle<int> (0, 0, width, height).reduced (8, 4), juce::Justification::centredLeft, 4);
    }
};
