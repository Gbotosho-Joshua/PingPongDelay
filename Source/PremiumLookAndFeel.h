#pragma once

#include "UiCommon.h"

/** Draws the rotary knobs: a lit tick ring, a gradient value arc and a machined metal cap. */
class PremiumLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PremiumLookAndFeel()
    {
        setColour (juce::Label::textColourId, ui::col::fg);
        setColour (juce::TextEditor::textColourId, ui::col::fg);
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, ui::col::teal.withAlpha (0.6f));
        setColour (juce::TextEditor::highlightColourId, ui::col::violet.withAlpha (0.45f));
        setColour (juce::CaretComponent::caretColourId, ui::col::teal);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        using namespace juce;
        const auto bounds = Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (1.0f);
        const float size  = jmin (bounds.getWidth(), bounds.getHeight());
        const auto  c     = bounds.getCentre();
        const float R     = size * 0.5f;
        const float u     = size / 104.0f;                         // one design pixel
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const bool  hot   = slider.isMouseOverOrDragging();
        const bool  down  = slider.isMouseButtonDown();

        auto pt = [&] (float r, float a) { return Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };

        // ---- tick ring: lights up in the accent gradient up to the current value
        constexpr int numTicks = 31;
        for (int i = 0; i < numTicks; ++i)
        {
            const float t = (float) i / (float) (numTicks - 1);
            const float a = startAngle + t * (endAngle - startAngle);
            const bool major = i % 5 == 0;
            const bool lit = t <= sliderPos + 0.0001f;
            g.setColour (lit ? ui::col::accent (t).withAlpha (0.95f) : ui::col::white (0.13f));
            g.drawLine ({ pt (R * (major ? 0.875f : 0.91f), a), pt (R * 0.985f, a) }, 1.3f * u);
        }

        // ---- value arc
        const float arcR = R * 0.76f;
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (ui::col::white (0.08f));
        g.strokePath (track, PathStrokeType (2.0f * u, PathStrokeType::curved, PathStrokeType::rounded));

        if (sliderPos > 0.003f)
        {
            Path value;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
            g.setColour (ui::col::teal.withAlpha (0.13f));
            g.strokePath (value, PathStrokeType (7.0f * u, PathStrokeType::curved, PathStrokeType::rounded));
            g.setGradientFill (ColourGradient (ui::col::teal, c.x - R, c.y + R, ui::col::violet, c.x + R, c.y - R, false));
            g.strokePath (value, PathStrokeType (2.6f * u, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // ---- cap
        const float capD = size * 0.62f * (down ? 0.965f : 1.0f);
        const auto  cap  = Rectangle<float> (capD, capD).withCentre (c);
        const float capR = capD * 0.5f;

        if (hot)
            ui::glow (g, c.x, c.y, capR * 1.9f, capR * 1.9f, ui::col::violet.withAlpha (0.20f));

        Path capPath;
        capPath.addEllipse (cap);
        DropShadow (Colours::black.withAlpha (0.85f), roundToInt (14.0f * u), { 0, roundToInt (8.0f * u) }).drawForPath (g, capPath);

        // brushed-metal look: a conic gradient built from thin wedges
        static const Colour stops[] = { Colour (0xff1a1c27), Colour (0xff353848), Colour (0xff151721), Colour (0xff30333f), Colour (0xff1a1c27) };
        constexpr int wedges = 36;
        for (int i = 0; i < wedges; ++i)
        {
            const float f = ((float) i + 0.5f) / (float) wedges * 4.0f;
            const int   k = jmin (3, (int) f);
            const auto  colour = stops[k].interpolatedWith (stops[k + 1], f - (float) k);
            const float a0 = MathConstants<float>::twoPi * (float) i / (float) wedges + 0.35f;
            const float a1 = a0 + MathConstants<float>::twoPi / (float) wedges + 0.02f;
            Path wedge;
            wedge.addPieSegment (cap, a0, a1, 0.0f);
            g.setColour (colour);
            g.fillPath (wedge);
        }

        // soft top-left highlight, rim light and inner recess
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.24f), c.x - capR * 0.36f, c.y - capR * 0.56f,
                                           Colours::white.withAlpha (0.0f),  c.x - capR * 0.36f + capR * 0.95f, c.y - capR * 0.56f, true));
        g.fillEllipse (cap);
        g.setColour (ui::col::white (0.10f));
        g.drawEllipse (cap.reduced (0.5f), 1.0f * u);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.drawEllipse (cap.reduced (capR * 0.26f), 1.4f * u);
        g.setColour (ui::col::white (0.05f));
        g.drawEllipse (cap.reduced (capR * 0.26f + 1.4f * u), 1.0f * u);

        // ---- marker line, with a small glow
        Path marker;
        const float mTop = c.y - capR + capD * 0.08f, mLen = capD * 0.24f;
        marker.addRoundedRectangle (c.x - 1.5f * u, mTop, 3.0f * u, mLen, 1.5f * u);
        {
            Graphics::ScopedSaveState state (g);
            g.addTransform (AffineTransform::rotation (angle, c.x, c.y));
            g.setColour (ui::col::teal.withAlpha (0.28f));
            g.fillPath (marker, AffineTransform::scale (2.4f, 1.0f, c.x, mTop + mLen * 0.5f));
            g.setGradientFill (ColourGradient (ui::col::teal, c.x, mTop, ui::col::violet, c.x, mTop + mLen, false));
            g.fillPath (marker);
        }

        // ---- keyboard focus ring
        if (slider.hasKeyboardFocus (false))
        {
            g.setColour (ui::col::teal.withAlpha (0.9f));
            g.drawEllipse (Rectangle<float> (size, size).withCentre (c).expanded (2.0f * u), 1.5f * u);
        }
    }
};
