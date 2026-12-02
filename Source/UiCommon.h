#pragma once
/*
    UiCommon.h
    Palette, fonts and small drawing helpers shared by every UI component.
    Design language: one dark faceplate, light type, hairlines, and a single teal-to-violet accent.
*/

#include <BinaryData.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PingPongEngine.h"

namespace ui
{
//==============================================================================
namespace col
{
    inline const juce::Colour bg       { 0xff06070b };
    inline const juce::Colour plateTop { 0xff151720 };
    inline const juce::Colour plateMid { 0xff0e1017 };
    inline const juce::Colour plateBot { 0xff0a0b10 };
    inline const juce::Colour fg       { 0xffeceef6 };
    inline const juce::Colour muted    { 0xff8087a3 };
    inline const juce::Colour teal     { 0xff4fd8c4 };
    inline const juce::Colour violet   { 0xff9a85ff };
    inline const juce::Colour ink      { 0xff07080c };

    inline juce::Colour white (float alpha)      { return juce::Colours::white.withAlpha (alpha); }
    inline juce::Colour hair()                   { return white (0.075f); }
    inline juce::Colour hairStrong()             { return white (0.14f); }
    inline juce::Colour accent (float t)         { return teal.interpolatedWith (violet, juce::jlimit (0.0f, 1.0f, t)); }
} // namespace col

//==============================================================================
/** JUCE reads a plain `String (const char*)` as ASCII, so anything with accents or symbols goes through here. */
inline juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

enum class Weight { ExtraLight, Light, Regular, Medium, SemiBold };

inline juce::Typeface::Ptr typefaceFor (Weight w)
{
    static const juce::Typeface::Ptr faces[] =
    {
        juce::Typeface::createSystemTypefaceFor (BinaryData::ManropeExtraLight_ttf, (size_t) BinaryData::ManropeExtraLight_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::ManropeLight_ttf,      (size_t) BinaryData::ManropeLight_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::ManropeRegular_ttf,    (size_t) BinaryData::ManropeRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::ManropeMedium_ttf,     (size_t) BinaryData::ManropeMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::ManropeSemiBold_ttf,   (size_t) BinaryData::ManropeSemiBold_ttfSize),
    };
    return faces[(int) w];
}

/** A Manrope font whose em size is `px` pixels, with optional letter-spacing (in em). */
inline juce::Font font (Weight w, float px, float tracking = 0.0f)
{
    auto tf = typefaceFor (w);
    juce::Font f (tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions());
    f = f.withPointHeight (px);
    if (std::abs (tracking) > 1.0e-6f)
        f = f.withExtraKerningFactor (tracking);
    return f;
}

inline float textWidth (const juce::Font& f, const juce::String& text)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

/** Small uppercase label with wide tracking, used for section captions. */
inline void drawCaption (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, float scale,
                         juce::Justification just = juce::Justification::centredLeft, juce::Colour colour = col::muted)
{
    g.setColour (colour);
    g.setFont (font (Weight::SemiBold, 11.0f * scale, 0.18f));
    g.drawText (text.toUpperCase(), area, just, false);
}

//==============================================================================
/** Soft elliptical glow: `centre` at the middle fading to transparent at the radii. */
inline void glow (juce::Graphics& g, float cx, float cy, float rx, float ry, juce::Colour centre)
{
    if (rx < 0.5f || ry < 0.5f || centre.getAlpha() == 0)
        return;

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::scale (1.0f, ry / rx, cx, cy));

    juce::ColourGradient grad (centre, cx, cy, centre.withAlpha (0.0f), cx + rx, cy, true);
    grad.addColour (0.35, centre.withMultipliedAlpha (0.45f));
    g.setGradientFill (grad);
    g.fillEllipse (cx - rx, cy - rx, rx * 2.0f, rx * 2.0f);
}

//==============================================================================
// Note naming and readouts shared by the stage, the rail and the editor.
inline const char* const kDivisionNames[ppd::kNumDivisions] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
inline const char* const kDivisionBeats[ppd::kNumDivisions] = { "2 beats", "1 beat", "\xc2\xbd beat", "\xc2\xbc beat", "1/8 beat", "1/16 beat" };
inline const char* const kFeelNames[ppd::kNumFeels]         = { "Straight", "Dotted", "Triplet" };

inline juce::String noteName (int division, int feel)
{
    juce::String s = kDivisionNames[juce::jlimit (0, ppd::kNumDivisions - 1, division)];
    if (feel == 1) s << " dotted";
    if (feel == 2) s << " triplet";
    return s;
}

inline juce::String formatMs (double seconds)
{
    const double ms = seconds * 1000.0;
    juce::String n = ms >= 100.0 ? juce::String (juce::roundToInt (ms)) : juce::String (ms, 1);
    if (n.endsWith (".0"))
        n = n.dropLastCharacters (2);
    return n + " ms";
}

/** Plain-language explanations, shown in the hint bar. */
inline const char* const kDivisionHints[ppd::kNumDivisions] =
{
    "1/2 note: two beats between echoes. Slow and spacious, good for pads and ambient sounds.",
    "1/4 note: one beat between echoes. Each echo lands right on the pulse.",
    "1/8 note: half a beat between echoes. The classic rhythmic echo.",
    "1/16 note: a quarter of a beat. Quick and bouncy.",
    "1/32 note: an eighth of a beat. Echoes crowd together and start to flutter.",
    "1/64 note: tiny gaps. The echoes blur into a short metallic ring."
};
inline const char* const kFeelHints[ppd::kNumFeels] =
{
    "Straight: the note length exactly as written.",
    "Dotted: 1.5 times longer. Gives a skipping, swung rhythm.",
    "Triplet: two thirds as long, so three echoes fit where two normally would."
};

inline const char* const kDefaultHint =
    "Hover any control to see what it does. Drag a knob up or down, use the arrow keys, or double-click to reset it.";

} // namespace ui
