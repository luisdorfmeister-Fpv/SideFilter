#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

//==============================================================================
// Farben & kleine UI-Bausteine (Neon-Look)
namespace Neon
{
    inline const juce::Colour bg     { 0xff5a8bb5 };
    inline const juce::Colour panel  { 0xff0e1318 };
    inline const juce::Colour panel2 { 0xff1b242d };
    inline const juce::Colour line   { 0xff2b3844 };
    inline const juce::Colour cyan   { 0xfff2f8ff };
    inline const juce::Colour violet { 0xff9fcdf2 };
    inline const juce::Colour text   { 0xfff0f6fc };
    inline const juce::Colour dim    { 0xff93aec6 };
    inline const juce::Colour dark   { 0xff0b0f14 };
    inline const juce::Colour section{ 0xff4a79a2 };
    inline const juce::Colour navy   { 0xff173048 };
    inline const juce::Colour danger { 0xffff6b6b };

    inline juce::Font font (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    inline juce::Colour accentAt (float t)
    {
        return cyan.interpolatedWith (violet, juce::jlimit (0.f, 1.f, t));
    }
}

//==============================================================================
// Drehregler mit animiertem Hover
class NeonKnob : public juce::Slider, private juce::Timer
{
public:
    NeonKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        setColour (juce::Slider::textBoxTextColourId, Neon::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, Neon::violet.withAlpha (0.4f));
        setMouseDragSensitivity (180);
    }

    void refreshText() { updateText(); }
    float hover = 0.f;

    void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); startTimerHz (60); }
    void mouseExit  (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e);  startTimerHz (60); }

private:
    void timerCallback() override
    {
        const float target = isMouseOverOrDragging (true) ? 1.f : 0.f;
        hover += (target - hover) * 0.25f;
        if (std::abs (target - hover) < 0.01f)
        {
            hover = target;
            stopTimer();
        }
        repaint();
    }
};

//==============================================================================
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, Neon::panel2);
        setColour (juce::ComboBox::outlineColourId, Neon::line);
        setColour (juce::ComboBox::textColourId, Neon::text);
        setColour (juce::ComboBox::arrowColourId, Neon::cyan);
        setColour (juce::PopupMenu::backgroundColourId, Neon::panel);
        setColour (juce::PopupMenu::textColourId, Neon::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Neon::violet.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::AlertWindow::backgroundColourId, Neon::panel);
        setColour (juce::AlertWindow::textColourId, Neon::text);
        setColour (juce::AlertWindow::outlineColourId, Neon::line);
        setColour (juce::TextEditor::backgroundColourId, Neon::panel2);
        setColour (juce::TextEditor::textColourId, Neon::text);
        setColour (juce::TextEditor::outlineColourId, Neon::line);
        setColour (juce::TextEditor::focusedOutlineColourId, Neon::cyan);
        setColour (juce::TextButton::buttonColourId, Neon::panel2);
        setColour (juce::TextButton::textColourOffId, Neon::text);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Neon::font (13.f, true); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        using namespace juce;
        const float hov = (dynamic_cast<NeonKnob*> (&slider) != nullptr) ? static_cast<NeonKnob&> (slider).hover : 0.f;
        const bool bipolar = (bool) slider.getProperties()["bipolar"];

        auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float d = jmin (bounds.getWidth(), bounds.getHeight());
        const auto c = bounds.getCentre();
        const float r = d * 0.5f;
        const float arcR = r - 3.f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        // Spur
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startAngle, endAngle, true);
        g.setColour (Colour (0xff2c5276).withAlpha (0.75f));
        g.strokePath (track, PathStrokeType (4.f, PathStrokeType::curved, PathStrokeType::rounded));

        // Wertbogen mit Glow
        const float from = bipolar ? startAngle + 0.5f * (endAngle - startAngle) : startAngle;
        Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.f, jmin (from, angle), jmax (from, angle), true);

        ColourGradient grad (Neon::cyan, c.x - arcR, c.y, Neon::violet, c.x + arcR, c.y, false);
        g.setGradientFill (grad);
        g.setOpacity (0.12f + 0.22f * hov);
        g.strokePath (val, PathStrokeType (10.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setGradientFill (grad);
        g.strokePath (val, PathStrokeType (4.f, PathStrokeType::curved, PathStrokeType::rounded));

        // Knopfkörper
        const float br = arcR - 7.f;
        ColourGradient body (Colour (0xff77a8d2).brighter (0.1f * hov), c.x, c.y - br,
                             Colour (0xff3b6890), c.x, c.y + br, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f);
        g.setColour (Neon::line.interpolatedWith (Neon::cyan, 0.55f * hov));
        g.drawEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f, 1.3f);

        // Zeiger
        const float sx = std::sin (angle), sy = -std::cos (angle);
        Path ptr;
        ptr.startNewSubPath (c.x + sx * br * 0.35f, c.y + sy * br * 0.35f);
        ptr.lineTo (c.x + sx * br * 0.88f, c.y + sy * br * 0.88f);
        g.setColour (Colours::white.withAlpha (0.92f));
        g.strokePath (ptr, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }
};

//==============================================================================
// Button im Neon-Look mit animiertem Hover. Optional als SYNC/HZ-Segmentschalter.
class NeonButton : public juce::Button, private juce::Timer
{
public:
    explicit NeonButton (const juce::String& label, juce::Colour accentColour = Neon::cyan)
        : juce::Button (label), accent (accentColour)
    {
        setButtonText (label);
    }

    void setSegments (const juce::String& a, const juce::String& b)
    {
        segA = a;
        segB = b;
        segmented = true;
        repaint();
    }

    void mouseEnter (const juce::MouseEvent& e) override { juce::Button::mouseEnter (e); startTimerHz (60); }
    void mouseExit  (const juce::MouseEvent& e) override { juce::Button::mouseExit (e);  startTimerHz (60); }

    void paintButton (juce::Graphics& g, bool /*over*/, bool down) override
    {
        using namespace juce;
        if (! isEnabled())
            g.beginTransparencyLayer (0.4f);

        auto r = getLocalBounds().toFloat().reduced (1.f);
        if (down)
            r = r.reduced (0.8f);

        const bool on = getToggleState();
        const float lit = segmented ? hover : jmax (hover * 0.6f, on ? 1.f : 0.f);

        if (on && ! segmented)
        {
            g.setColour (accent.withAlpha (0.14f));
            g.fillRoundedRectangle (r.expanded (2.f), 9.f);
        }

        ColourGradient fill (Neon::panel2.brighter (0.15f * hover), r.getX(), r.getY(),
                             Neon::panel2.darker (0.25f), r.getX(), r.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (r, 7.f);

        if (on && ! segmented)
        {
            g.setColour (accent.withAlpha (0.24f));
            g.fillRoundedRectangle (r, 7.f);
        }

        if (segmented)
        {
            auto left = r.withWidth (r.getWidth() * 0.5f);
            auto right = left.translated (left.getWidth(), 0.f);
            auto active = (on ? right : left).reduced (2.f);
            ColourGradient ag (Neon::cyan.withAlpha (0.4f), active.getX(), 0.f,
                               Neon::violet.withAlpha (0.4f), active.getRight(), 0.f, false);
            g.setGradientFill (ag);
            g.fillRoundedRectangle (active, 5.f);

            g.setFont (Neon::font (jmin (12.f, r.getHeight() * 0.55f), true));
            g.setColour (on ? Neon::dim : Colours::white);
            g.drawText (segA, left, Justification::centred);
            g.setColour (on ? Colours::white : Neon::dim);
            g.drawText (segB, right, Justification::centred);
        }

        g.setColour (Neon::line.interpolatedWith (accent, lit));
        g.drawRoundedRectangle (r, 7.f, 1.2f);

        if (! segmented)
        {
            const float fs = jmin (13.f, r.getHeight() * 0.5f,
                                   r.getWidth() / ((float) jmax (3, getButtonText().length()) * 0.72f));
            g.setFont (Neon::font (fs, true));
            g.setColour (Neon::dim.interpolatedWith (Neon::text, jmax (hover, on ? 1.f : 0.f)));
            g.drawText (getButtonText(), r, Justification::centred);
        }

        if (! isEnabled())
            g.endTransparencyLayer();
    }

    float hover = 0.f;
    juce::Colour accent;

private:
    void timerCallback() override
    {
        const float target = isMouseOver (true) ? 1.f : 0.f;
        hover += (target - hover) * 0.28f;
        if (std::abs (target - hover) < 0.01f)
        {
            hover = target;
            stopTimer();
        }
        repaint();
    }

    bool segmented = false;
    juce::String segA, segB;
};
