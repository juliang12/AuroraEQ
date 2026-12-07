#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
inline const juce::Colour background  { 0xff0e1014 };
inline const juce::Colour panel       { 0xff16191f };
inline const juce::Colour panelLight  { 0xff1f232b };
inline const juce::Colour grid        { 0xff262a33 };
inline const juce::Colour gridStrong  { 0xff343945 };
inline const juce::Colour text        { 0xffc9ced8 };
inline const juce::Colour textDim     { 0xff6c7381 };
inline const juce::Colour curve       { 0xfff3e7c4 };
inline const juce::Colour spectrum    { 0xff8fb4ff };
inline const juce::Colour accent      { 0xff59a7ff };

inline juce::Colour bandColour (int band)
{
    static const juce::Colour colours[] = {
        juce::Colour (0xffff5f6d), juce::Colour (0xffffa24d), juce::Colour (0xffffdd57),
        juce::Colour (0xff7ee081), juce::Colour (0xff4dd6c8), juce::Colour (0xff59a7ff),
        juce::Colour (0xffa37bff), juce::Colour (0xffff7ad9)
    };
    return colours[(size_t) juce::jlimit (0, 7, band)];
}
}

// Look & feel oscuro con perillas de arco fino.
class AuroraLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AuroraLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::background);
        setColour (juce::Label::textColourId, theme::text);
        setColour (juce::Slider::textBoxTextColourId, theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, theme::accent.withAlpha (0.4f));
        setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
        setColour (juce::ComboBox::backgroundColourId, theme::panelLight);
        setColour (juce::ComboBox::outlineColourId, theme::gridStrong);
        setColour (juce::ComboBox::textColourId, theme::text);
        setColour (juce::ComboBox::arrowColourId, theme::textDim);
        setColour (juce::PopupMenu::backgroundColourId, theme::panel);
        setColour (juce::PopupMenu::textColourId, theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, theme::panelLight);
        setColour (juce::TextButton::buttonOnColourId, theme::accent);
        setColour (juce::TextButton::textColourOffId, theme::textDim);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::ToggleButton::textColourId, theme::text);
        setColour (juce::ToggleButton::tickColourId, theme::accent);
        setColour (juce::ToggleButton::tickDisabledColourId, theme::textDim);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const auto fill = s.findColour (juce::Slider::rotarySliderFillColourId);
        const float alpha = s.isEnabled() ? 1.0f : 0.35f;

        // Cuerpo
        auto body = juce::Rectangle<float> (r * 1.45f, r * 1.45f).withCentre (c);
        g.setGradientFill (juce::ColourGradient (theme::panelLight.brighter (0.15f), body.getTopLeft(),
                                                 theme::panel.darker (0.3f), body.getBottomRight(), false));
        g.fillEllipse (body);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (body, 1.0f);

        // Pista
        const float arcR = r - 3.0f;
        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (theme::grid.brighter (0.1f));
        g.strokePath (track, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

        // Valor (bipolar si el rango cruza el cero)
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path value;
        value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.strokePath (value, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });

        // Indicador
        g.setColour (juce::Colours::white.withAlpha (0.85f * alpha));
        g.drawLine ({ c.getPointOnCircumference (r * 0.22f, angle), c.getPointOnCircumference (r * 0.68f, angle) }, 2.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto col = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId)
                                      : b.findColour (juce::TextButton::buttonColourId);
        if (over) col = col.brighter (0.1f);
        if (down) col = col.darker (0.1f);
        g.setColour (col);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (theme::gridStrong);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
};
