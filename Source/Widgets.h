#pragma once
/*
    Widgets.h
    Small custom controls. Each one talks to the plugin parameters through JUCE's attachments, so
    host automation, preset recall and undo all work the same as with stock controls.
*/

#include <juce_audio_processors/juce_audio_processors.h>

#include "UiCommon.h"

using HintCallback = std::function<void (const juce::String&)>;

//==============================================================================
/** Rotary slider with sensible keyboard steps (2% per arrow press, instead of one parameter step). */
class KnobSlider : public juce::Slider
{
public:
    KnobSlider()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (190);
        setScrollWheelEnabled (true);
        setWantsKeyboardFocus (true);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        const auto code = k.getKeyCode();
        double delta = 0.0;
        bool   step = false;
        if (code == juce::KeyPress::upKey   || code == juce::KeyPress::rightKey) { delta = 0.02;  step = true; }
        if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)  { delta = -0.02; step = true; }
        if (code == juce::KeyPress::pageUpKey)   { delta = 0.10;  step = true; }
        if (code == juce::KeyPress::pageDownKey) { delta = -0.10; step = true; }

        if (step)
        {
            nudge (delta);
            return true;
        }
        if (code == juce::KeyPress::homeKey) { setProportion (0.0); return true; }
        if (code == juce::KeyPress::endKey)  { setProportion (1.0); return true; }
        if (code == juce::KeyPress::returnKey || code == juce::KeyPress::spaceKey)
        {
            setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
            return true;
        }
        return false;
    }

private:
    void setProportion (double p) { setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, p)), juce::sendNotificationSync); }
    void nudge (double delta)     { setProportion (valueToProportionOfLength (getValue()) + delta); }
};

/** A knob with its value readout and label underneath. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& labelText, const juce::String& hint)
        : label (labelText)
    {
        getProperties().set ("hint", hint);
        slider.setTitle (labelText);
        slider.setTooltip (hint);
        addAndMakeVisible (slider);

        attachment = std::make_unique<juce::SliderParameterAttachment> (*apvts.getParameter (paramId), slider, nullptr);
        slider.onValueChange = [this] { repaint(); };
    }

    void resized() override
    {
        const float s = scale();
        slider.setBounds (juce::Rectangle<float> (10.0f * s, 0.0f, 88.0f * s, 88.0f * s).toNearestInt());
    }

    void paint (juce::Graphics& g) override
    {
        const float s = scale();
        g.setColour (ui::col::fg);
        g.setFont (ui::font (ui::Weight::Medium, 15.0f * s, -0.01f));
        g.drawText (slider.getTextFromValue (slider.getValue()), juce::Rectangle<float> (0, 93.0f * s, 108.0f * s, 22.0f * s), juce::Justification::centred, false);
        ui::drawCaption (g, label, { 0, 120.0f * s, 108.0f * s, 16.0f * s }, s, juce::Justification::centred);
    }

    static constexpr float designWidth = 108.0f, designHeight = 140.0f;

private:
    float scale() const { return (float) getWidth() / designWidth; }

    KnobSlider slider;
    juce::String label;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
/** The six note-length buttons with a glider that slides to the active one. */
class NoteRail : public juce::Component, private juce::Timer
{
public:
    NoteRail (juce::RangedAudioParameter& param, HintCallback hintFn)
        : onHint (std::move (hintFn)),
          attachment (param, [this] (float v) { setIndex (juce::roundToInt (v)); }, nullptr)
    {
        setWantsKeyboardFocus (true);
        setTitle ("Echo time as a note length");
        attachment.sendInitialUpdate();
        gliderPos = (float) index;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto  area = getLocalBounds().toFloat();
        const float s = area.getWidth() / 944.0f;
        const float cell = area.getWidth() / (float) ppd::kNumDivisions;
        const float radius = 18.0f * s;

        g.setColour (ui::col::white (0.022f));
        g.fillRoundedRectangle (area, radius);
        g.setColour (ui::col::hair());
        g.drawRoundedRectangle (area.reduced (0.5f), radius, 1.0f);

        // glider
        const auto glider = Rectangle<float> (gliderPos * cell, 0.0f, cell, area.getHeight()).reduced (0.5f);
        {
            Graphics::ScopedSaveState state (g);
            Path clip; clip.addRoundedRectangle (area, radius);
            g.reduceClipRegion (clip, {});

            ui::glow (g, glider.getCentreX(), glider.getCentreY() + 4.0f * s, cell * 0.62f, area.getHeight() * 0.95f, ui::col::violet.withAlpha (0.30f));

            g.setGradientFill (ColourGradient (ui::col::white (0.085f), 0, glider.getY(), ui::col::white (0.025f), 0, glider.getBottom(), false));
            g.fillRoundedRectangle (glider, radius);
            g.setColour (ui::col::hairStrong());
            g.drawRoundedRectangle (glider, radius, 1.0f);
            g.setColour (ui::col::white (0.14f));
            g.drawLine (glider.getX() + radius * 0.8f, glider.getY() + 1.0f, glider.getRight() - radius * 0.8f, glider.getY() + 1.0f, 1.0f);

            const float barX0 = glider.getX() + cell * 0.24f, barX1 = glider.getRight() - cell * 0.24f, barY = glider.getBottom() - 1.5f * s;
            g.setColour (ui::col::teal.withAlpha (0.16f));
            g.fillRoundedRectangle (barX0 - 4.0f * s, barY - 4.0f * s, barX1 - barX0 + 8.0f * s, 8.0f * s, 4.0f * s);
            g.setGradientFill (ColourGradient (ui::col::teal, barX0, barY, ui::col::violet, barX1, barY, false));
            g.fillRoundedRectangle (barX0, barY - 1.0f * s, barX1 - barX0, 2.0f * s, 1.0f * s);
        }

        // labels
        for (int i = 0; i < ppd::kNumDivisions; ++i)
        {
            const float closeness = jmax (0.0f, 1.0f - std::abs (gliderPos - (float) i));
            const float hover = (i == hoverIndex) ? 0.45f : 0.0f;
            const auto  colour = ui::col::muted.interpolatedWith (ui::col::fg, jmin (1.0f, jmax (closeness, hover)));
            const auto  cellArea = Rectangle<float> ((float) i * cell, 0.0f, cell, area.getHeight());

            g.setColour (colour);
            g.setFont (ui::font (ui::Weight::Light, 25.0f * s, -0.02f));
            g.drawText (ui::kDivisionNames[i], cellArea.withTrimmedBottom (area.getHeight() * 0.30f), Justification::centred, false);

            g.setColour (colour.withAlpha (0.8f));
            g.setFont (ui::font (ui::Weight::Medium, 10.5f * s, 0.08f));
            g.drawText (ui::utf8 (ui::kDivisionBeats[i]).toUpperCase(), cellArea.withTrimmedTop (area.getHeight() * 0.62f), Justification::centredTop, false);
        }

        if (hasKeyboardFocus (false))
        {
            g.setColour (ui::col::teal.withAlpha (0.9f));
            g.drawRoundedRectangle (area.expanded (2.0f), radius + 2.0f, 1.5f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position.x);
        if (i != hoverIndex) { hoverIndex = i; repaint(); }
        if (onHint) onHint (ui::kDivisionHints[i]);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverIndex = -1; repaint(); if (onHint) onHint ({}); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        attachment.setValueAsCompleteGesture ((float) indexAt (e.position.x));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int d = (k == juce::KeyPress::rightKey || k == juce::KeyPress::downKey) ? 1
                    : (k == juce::KeyPress::leftKey  || k == juce::KeyPress::upKey)   ? -1 : 0;
        if (d == 0) return false;
        attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, ppd::kNumDivisions - 1, index + d));
        return true;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

private:
    int indexAt (float x) const
    {
        return juce::jlimit (0, ppd::kNumDivisions - 1, (int) (x / ((float) getWidth() / (float) ppd::kNumDivisions)));
    }
    void setIndex (int i)
    {
        index = juce::jlimit (0, ppd::kNumDivisions - 1, i);
        if (std::abs (gliderPos - (float) index) > 0.001f)
            startTimerHz (60);
        repaint();
    }
    void timerCallback() override
    {
        gliderPos += ((float) index - gliderPos) * 0.24f;
        if (std::abs (gliderPos - (float) index) < 0.002f)
        {
            gliderPos = (float) index;
            stopTimer();
        }
        repaint();
    }

    HintCallback onHint;
    juce::ParameterAttachment attachment;
    int   index = 2, hoverIndex = -1;
    float gliderPos = 2.0f;
};

//==============================================================================
/** Straight / Dotted / Triplet: three words with a lit underline under the active one. */
class FeelSelector : public juce::Component
{
public:
    FeelSelector (juce::RangedAudioParameter& param, HintCallback hintFn)
        : onHint (std::move (hintFn)),
          attachment (param, [this] (float v) { index = juce::jlimit (0, ppd::kNumFeels - 1, juce::roundToInt (v)); repaint(); }, nullptr)
    {
        setWantsKeyboardFocus (true);
        setTitle ("Feel");
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const float cell = (float) getWidth() / (float) ppd::kNumFeels;
        const float s = (float) getHeight() / 40.0f;
        for (int i = 0; i < ppd::kNumFeels; ++i)
        {
            const bool on = i == index;
            const auto area = juce::Rectangle<float> ((float) i * cell, 0.0f, cell, (float) getHeight());
            g.setColour (on ? ui::col::fg : (i == hoverIndex ? ui::col::fg.withAlpha (0.8f) : ui::col::muted));
            g.setFont (ui::font (on ? ui::Weight::SemiBold : ui::Weight::Medium, 13.0f * s));
            g.drawText (ui::kFeelNames[i], area, juce::Justification::centred, false);

            if (on)
            {
                const float w = cell - 28.0f * s;
                const float x = area.getCentreX() - w * 0.5f, y = area.getBottom() - 6.0f * s;
                g.setColour (ui::col::teal.withAlpha (0.18f));
                g.fillRoundedRectangle (x - 3.0f * s, y - 3.0f * s, w + 6.0f * s, 8.0f * s, 4.0f * s);
                g.setGradientFill (juce::ColourGradient (ui::col::teal, x, y, ui::col::violet, x + w, y, false));
                g.fillRoundedRectangle (x, y, w, 2.0f * s, 1.0f * s);
            }
        }
        if (hasKeyboardFocus (false))
        {
            g.setColour (ui::col::teal.withAlpha (0.9f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.5f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position.x);
        if (i != hoverIndex) { hoverIndex = i; repaint(); }
        if (onHint) onHint (ui::kFeelHints[i]);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverIndex = -1; repaint(); if (onHint) onHint ({}); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        attachment.setValueAsCompleteGesture ((float) indexAt (e.position.x));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int d = (k == juce::KeyPress::rightKey || k == juce::KeyPress::downKey) ? 1
                    : (k == juce::KeyPress::leftKey  || k == juce::KeyPress::upKey)   ? -1 : 0;
        if (d == 0) return false;
        attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, ppd::kNumFeels - 1, index + d));
        return true;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

private:
    int indexAt (float x) const { return juce::jlimit (0, ppd::kNumFeels - 1, (int) (x / ((float) getWidth() / (float) ppd::kNumFeels))); }

    HintCallback onHint;
    juce::ParameterAttachment attachment;
    int index = 0, hoverIndex = -1;
};

//==============================================================================
/** Round outline button showing a minus or plus. */
class GlyphButton : public juce::Button
{
public:
    explicit GlyphButton (bool isPlus) : juce::Button (isPlus ? "plus" : "minus"), plus (isPlus) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float s = r.getWidth() / 38.0f;
        if (over || down)
        {
            g.setColour (ui::col::white (down ? 0.12f : 0.07f));
            g.fillEllipse (r);
        }
        g.setColour (isEnabled() ? ui::col::hairStrong() : ui::col::hair());
        g.drawEllipse (r, 1.0f);
        g.setColour (isEnabled() ? ui::col::fg : ui::col::muted);
        const auto c = r.getCentre();
        g.drawLine (c.x - 5.0f * s, c.y, c.x + 5.0f * s, c.y, 1.4f);
        if (plus) g.drawLine (c.x, c.y - 5.0f * s, c.x, c.y + 5.0f * s, 1.4f);
    }

private:
    bool plus;
};

/** Tempo box: minus, number, plus. Shows the host tempo (greyed) while following the host. */
class TempoStepper : public juce::Component
{
public:
    TempoStepper (juce::RangedAudioParameter& param)
        : minus (false), plus (true),
          attachment (param, [this] (float v) { manualBpm = juce::roundToInt (v); refresh(); }, nullptr)
    {
        getProperties().set ("hint", "Tempo in beats per minute, from 40 to 240. Echo times are worked out from it, so they always stay in time with the music. Double-click the number to type one.");
        addAndMakeVisible (minus);
        addAndMakeVisible (plus);
        addAndMakeVisible (number);

        number.setJustificationType (juce::Justification::centred);
        number.setEditable (false, true, false);
        number.setColour (juce::Label::textColourId, ui::col::fg);
        number.setColour (juce::Label::textWhenEditingColourId, ui::col::fg);
        number.setTitle ("Tempo in BPM");
        number.onTextChange = [this]
        {
            const int v = juce::jlimit (40, 240, number.getText().getIntValue());
            attachment.setValueAsCompleteGesture ((float) v);
            refresh();
        };
        minus.onClick = [this] { attachment.setValueAsCompleteGesture ((float) juce::jmax (40, manualBpm - 1)); };
        plus.onClick  = [this] { attachment.setValueAsCompleteGesture ((float) juce::jmin (240, manualBpm + 1)); };
        minus.setTitle ("Lower tempo by 1 BPM");
        plus.setTitle ("Raise tempo by 1 BPM");

        attachment.sendInitialUpdate();
    }

    void setFollowingHost (bool following, int shownBpm)
    {
        if (following == followingHost && shownBpm == hostShown) return;
        followingHost = following;
        hostShown = shownBpm;
        refresh();
    }

    void resized() override
    {
        const float h = (float) getHeight();
        minus.setBounds (0, 0, juce::roundToInt (h), getHeight());
        plus.setBounds (getWidth() - juce::roundToInt (h), 0, juce::roundToInt (h), getHeight());
        number.setBounds (minus.getRight() + 2, 0, plus.getX() - minus.getRight() - 4, getHeight());
        number.setFont (ui::font (ui::Weight::Light, h * 0.6f, -0.02f));
    }

private:
    void refresh()
    {
        const int shown = followingHost ? hostShown : manualBpm;
        if (! number.isBeingEdited())
            number.setText (juce::String (shown), juce::dontSendNotification);
        number.setEnabled (! followingHost);
        number.setAlpha (followingHost ? 0.55f : 1.0f);
        minus.setEnabled (! followingHost);
        plus.setEnabled (! followingHost);
        minus.setAlpha (followingHost ? 0.5f : 1.0f);
        plus.setAlpha (followingHost ? 0.5f : 1.0f);
    }

    GlyphButton minus, plus;
    juce::Label number;
    juce::ParameterAttachment attachment;
    int  manualBpm = 120, hostShown = 120;
    bool followingHost = false;
};

//==============================================================================
/** "Synced to host - 128 BPM" or "Manual BPM - 120". Click to switch between the two. */
class HostSyncPill : public juce::Button
{
public:
    HostSyncPill() : juce::Button ("Host sync")
    {
        setClickingTogglesState (true);
        setTitle ("Follow the host tempo");
        getProperties().set ("hint", "Click to switch between following your DAW's tempo and using the tempo box. Standalone, there is no host, so the tempo box is always used.");
    }

    void setReadout (const juce::String& lead, const juce::String& value, bool active)
    {
        if (lead == leadText && value == valueText && active == lit) return;
        leadText = lead; valueText = value; lit = active;
        repaint();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float s = r.getHeight() / 40.0f;
        if (over || down)
        {
            g.setColour (ui::col::white (down ? 0.07f : 0.04f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
        g.setColour (ui::col::hairStrong());
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

        const float dotX = r.getX() + 18.0f * s, dotY = r.getCentreY();
        if (lit)
            ui::glow (g, dotX, dotY, 9.0f * s, 9.0f * s, ui::col::teal.withAlpha (0.55f));
        g.setColour (lit ? ui::col::teal : ui::col::muted);
        g.fillEllipse (dotX - 3.0f * s, dotY - 3.0f * s, 6.0f * s, 6.0f * s);

        const auto f1 = ui::font (ui::Weight::Medium, 12.0f * s), f2 = ui::font (ui::Weight::SemiBold, 12.0f * s);
        const float w1 = ui::textWidth (f1, leadText), w2 = ui::textWidth (f2, valueText);
        const float x = dotX + 14.0f * s;
        g.setFont (f1); g.setColour (ui::col::muted);
        g.drawText (leadText, juce::Rectangle<float> (x, r.getY(), w1 + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
        g.setFont (f2); g.setColour (ui::col::fg);
        g.drawText (valueText, juce::Rectangle<float> (x + w1, r.getY(), w2 + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);

        if (hasKeyboardFocus (false))
        {
            g.setColour (ui::col::teal.withAlpha (0.9f));
            g.drawRoundedRectangle (r.expanded (2.0f), r.getHeight() * 0.5f + 2.0f, 1.5f);
        }
    }

private:
    juce::String leadText, valueText;
    bool lit = false;
};

//==============================================================================
/** Two thin glowing output meters (left over right). */
class LevelMeter : public juce::Component
{
public:
    LevelMeter()
    {
        setInterceptsMouseClicks (false, false);
        getProperties().set ("hint", "Output level for the left and right channels. Keep it below the end of the bar to avoid distortion.");
    }

    void setLevels (float l, float r)
    {
        if (std::abs (l - levelL) > 0.002f || std::abs (r - levelR) > 0.002f)
        {
            levelL = l; levelR = r;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const float h = (float) getHeight() / 2.0f;
        const float barH = juce::jmax (3.0f, h * 0.5f);
        const float lv[2] = { levelL, levelR };
        for (int i = 0; i < 2; ++i)
        {
            const auto bar = juce::Rectangle<float> (0.0f, (float) i * h + (h - barH) * 0.5f, (float) getWidth(), barH);
            g.setColour (ui::col::white (0.07f));
            g.fillRoundedRectangle (bar, barH * 0.5f);
            const float w = bar.getWidth() * lv[i];
            if (w > 1.0f)
            {
                const auto fill = bar.withWidth (w);
                g.setColour (ui::col::teal.withAlpha (0.18f));
                g.fillRoundedRectangle (fill.expanded (0.0f, barH), barH * 1.5f);
                g.setGradientFill (juce::ColourGradient (ui::col::teal, bar.getX(), 0, ui::col::violet, bar.getRight(), 0, false));
                g.fillRoundedRectangle (fill, barH * 0.5f);
            }
        }
    }

private:
    float levelL = 0.0f, levelR = 0.0f;
};
