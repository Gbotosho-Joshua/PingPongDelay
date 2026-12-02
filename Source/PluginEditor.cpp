#include "PluginEditor.h"

using namespace juce;

namespace
{
/** Plain-language knob explanations, shown in the hint bar. */
constexpr const char* hintFeedback = "Feedback: how many times the echo repeats. Low gives one or two echoes, high gives a long trail. It stops at 95% so it can never run away.";
constexpr const char* hintMix      = "Mix: the balance between your original sound (0%) and the echoes (100%).";
constexpr const char* hintPingPong = "Ping-pong: how far the echoes jump between left and right. 0% puts them in the middle, 100% bounces them fully from side to side.";
constexpr const char* hintLowCut   = "Low-cut: removes bass from the echoes every time they come round, so they get thinner and do not muddy the mix.";
constexpr const char* hintHighCut  = "High-cut: softens the treble of the echoes every time round, so they get darker and sit further back, like a tape echo.";
constexpr const char* hintLevel    = "Level: the final volume of everything you hear, in decibels. 0 dB leaves the level unchanged.";

Image makeGrain()
{
    Image img (Image::ARGB, 256, 256, true);
    Random rng (20240611);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            img.setPixelAt (x, y, Colours::white.withAlpha ((uint8) rng.nextInt (14)));
    return img;
}
} // namespace

PingPongEditor::PingPongEditor (PingPongProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      stage (p),
      rail (*p.apvts.getParameter (ids::division), [this] (const String& t) { setHint (t); }),
      feelSelector (*p.apvts.getParameter (ids::feel), [this] (const String& t) { setHint (t); }),
      tempo (*p.apvts.getParameter (ids::bpm)),
      kFeedback (p.apvts, ids::feedback, "Feedback", hintFeedback),
      kMix      (p.apvts, ids::mix,      "Mix",      hintMix),
      kPingPong (p.apvts, ids::pingpong, "Ping-pong", hintPingPong),
      kLowCut   (p.apvts, ids::lowcut,   "Low-cut",  hintLowCut),
      kHighCut  (p.apvts, ids::highcut,  "High-cut", hintHighCut),
      kLevel    (p.apvts, ids::output,   "Level",    hintLevel),
      pillAttachment (*p.apvts.getParameter (ids::hostsync), pill, nullptr),
      grain (makeGrain()),
      hintText (ui::kDefaultHint)
{
    setLookAndFeel (&lookAndFeel);

    for (Component* c : std::initializer_list<Component*> { &stage, &rail, &feelSelector, &tempo, &pill, &meter,
                                                            &kFeedback, &kMix, &kPingPong, &kLowCut, &kHighCut, &kLevel })
        addAndMakeVisible (c);

    // knobs, the pill and the tempo box describe themselves through a "hint" property
    addMouseListener (this, true);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designWidth / (double) designHeight);
    setResizeLimits (700, 546, 1800, 1404);
    setSize (designWidth, designHeight);

    tick();
    startTimerHz (60);
}

PingPongEditor::~PingPongEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
Rectangle<int> PingPongEditor::scaled (float x, float y, float w, float h) const
{
    const float s = scale();
    return Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt();
}

void PingPongEditor::resized()
{
    pill.setBounds (scaled (742, 18, 230, 40));
    stage.setBounds (scaled (28, 70, 944, 290));
    rail.setBounds (scaled (28, 372, 944, 60));

    feelSelector.setBounds (scaled (520, 446, 240, 40));
    tempo.setBounds (scaled (828, 446, 144, 40));

    // three knob groups: Echo (3), Tone (2), Output (1 + meters)
    const float ky = 548.0f, kw = Knob::designWidth, kh = Knob::designHeight, gap = 14.0f;
    kFeedback.setBounds (scaled (28, ky, kw, kh));
    kMix.setBounds      (scaled (28 + (kw + gap), ky, kw, kh));
    kPingPong.setBounds (scaled (28 + 2 * (kw + gap), ky, kw, kh));
    kLowCut.setBounds   (scaled (496, ky, kw, kh));
    kHighCut.setBounds  (scaled (496 + (kw + gap), ky, kw, kh));
    kLevel.setBounds    (scaled (853, ky, kw, kh));
    meter.setBounds     (scaled (855, ky + 150.0f, 104, 14));
}

void PingPongEditor::tick()
{
    stage.tick();

    // tempo state
    const bool   following = processor.pHostSync->load() >= 0.5f && processor.hostBpmValid.load();
    const double bpm = processor.effectiveBpm.load();
    pill.setReadout (ui::utf8 (following ? "Synced to host  \xc2\xb7  " : "Manual BPM  \xc2\xb7  "), String (roundToInt (bpm)), following);
    tempo.setFollowingHost (following, roundToInt (bpm));

    // readouts under the rail
    const int div  = jlimit (0, ppd::kNumDivisions - 1, roundToInt (processor.pDivision->load()));
    const int feel = jlimit (0, ppd::kNumFeels - 1, roundToInt (processor.pFeel->load()));
    const double d = processor.delaySecondsNow.load();
    const String big = ui::noteName (div, feel) + " = " + ui::formatMs (d) + " @ " + String (roundToInt (bpm)) + " BPM";
    const String small = "Left at " + ui::formatMs (d) + ", right at " + ui::formatMs (2.0 * d) + ", left at " + ui::formatMs (3.0 * d);
    if (big != readoutBig || small != readoutSmall)
    {
        readoutBig = big;
        readoutSmall = small;
        repaint (scaled (28, 440, 480, 56));
    }

    // meters: take the peak since last frame, show it with a gentle fall-off
    auto toFraction = [] (float peak) { return jlimit (0.0f, 1.0f, (20.0f * std::log10 (peak + 1.0e-6f) + 60.0f) / 60.0f); };
    meterL = jmax (toFraction (processor.peakL.exchange (0.0f)), meterL - 0.02f);
    meterR = jmax (toFraction (processor.peakR.exchange (0.0f)), meterR - 0.02f);
    meter.setLevels (meterL, meterR);
}

//==============================================================================
void PingPongEditor::setHint (const String& text)
{
    const String shown = text.isEmpty() ? String (ui::kDefaultHint) : text;
    if (shown != hintText)
    {
        hintText = shown;
        repaint (scaled (28, 728, 944, 44));
    }
}

void PingPongEditor::showHintFor()
{
    // find the control under the mouse that carries a "hint" property
    const auto mouse = getMouseXYRelative();
    for (Component* c = getComponentAt (mouse); c != nullptr && c != this; c = c->getParentComponent())
    {
        if (c == &rail || c == &feelSelector)
            return;                                   // these two report their own, per-segment hints

        const var h = c->getProperties()["hint"];
        if (h.isString())
        {
            setHint (h.toString());
            return;
        }
    }
    setHint ({});                                     // nothing under the mouse: back to the default tip
}

//==============================================================================
void PingPongEditor::paint (Graphics& g)
{
    const float s = scale();
    const auto  r = getLocalBounds().toFloat();
    const float w = r.getWidth(), h = r.getHeight();

    // ---- faceplate
    g.setColour (ui::col::bg);
    g.fillAll();
    ColourGradient plate (ui::col::plateTop, 0, 0, ui::col::plateBot, 0, h, false);
    plate.addColour (0.52, ui::col::plateMid);
    g.setGradientFill (plate);
    g.fillAll();
    ui::glow (g, w * 0.5f, -h * 0.05f, w * 0.75f, h * 0.55f, ui::col::violet.withAlpha (0.12f));
    ui::glow (g, w * 0.04f, h * 1.05f, w * 0.50f, h * 0.40f, ui::col::teal.withAlpha (0.07f));

    g.setTiledImageFill (grain, 0, 0, 0.55f);
    g.fillAll();

    g.setColour (Colours::white.withAlpha (0.07f));
    g.drawLine (0, 0.5f, w, 0.5f, 1.0f);
    g.setColour (ui::col::hair());
    g.drawRect (r, 1.0f);

    // ---- brand
    {
        const float cx = 28.0f * s, cy = 38.0f * s;
        g.setColour (ui::col::teal);
        g.fillEllipse (cx + 2.0f * s, cy + 6.0f * s, 8.0f * s, 8.0f * s);
        g.setColour (ui::col::violet);
        g.fillEllipse (cx + 24.0f * s, cy + 6.0f * s, 8.0f * s, 8.0f * s);
        g.setColour (ui::col::fg.withAlpha (0.8f));
        for (int i = 0; i < 9; ++i)
        {
            const float t = (float) i / 8.0f;
            const float x = cx + 6.0f * s + t * 24.0f * s;
            const float y = cy + 6.0f * s - std::sin (t * MathConstants<float>::pi) * 20.0f * s;
            g.fillEllipse (x - 1.0f * s, y - 1.0f * s, 2.0f * s, 2.0f * s);
        }
        g.setColour (ui::col::fg);
        g.setFont (ui::font (ui::Weight::SemiBold, 13.0f * s, 0.32f));
        g.drawText ("PING-PONG DELAY", Rectangle<float> (cx + 46.0f * s, 22.0f * s, 300.0f * s, 32.0f * s), Justification::centredLeft, false);
    }

    // ---- time readout, feel and tempo captions
    g.setColour (ui::col::fg);
    g.setFont (ui::font (ui::Weight::SemiBold, 15.0f * s));
    g.drawText (readoutBig, Rectangle<float> (28.0f * s, 446.0f * s, 470.0f * s, 22.0f * s), Justification::centredLeft, false);
    g.setColour (ui::col::muted);
    g.setFont (ui::font (ui::Weight::Regular, 12.5f * s));
    g.drawText (readoutSmall, Rectangle<float> (28.0f * s, 468.0f * s, 470.0f * s, 20.0f * s), Justification::centredLeft, false);
    ui::drawCaption (g, "Feel", { 470.0f * s, 446.0f * s, 46.0f * s, 40.0f * s }, s, Justification::centredRight);
    ui::drawCaption (g, "Tempo", { 762.0f * s, 446.0f * s, 60.0f * s, 40.0f * s }, s, Justification::centredRight);

    // ---- knob groups
    g.setColour (ui::col::hair());
    g.fillRect (28.0f * s, 512.0f * s, 944.0f * s, 1.0f);
    ui::drawCaption (g, "Echo",   { 28.0f * s, 522.0f * s, 200.0f * s, 16.0f * s }, s);
    ui::drawCaption (g, "Tone",   { 496.0f * s, 522.0f * s, 200.0f * s, 16.0f * s }, s);
    ui::drawCaption (g, "Output", { 853.0f * s, 522.0f * s, 108.0f * s, 16.0f * s }, s, Justification::centred);
    g.setColour (ui::col::hair());
    g.fillRect (438.0f * s, 524.0f * s, 1.0f, 176.0f * s);
    g.fillRect (784.0f * s, 524.0f * s, 1.0f, 176.0f * s);

    // ---- hint bar
    g.setColour (ui::col::hair());
    g.fillRect (28.0f * s, 722.0f * s, 944.0f * s, 1.0f);
    {
        const auto dot = Rectangle<float> (28.0f * s, 737.0f * s, 20.0f * s, 20.0f * s);
        g.setColour (ui::col::hairStrong());
        g.drawEllipse (dot.reduced (0.5f), 1.0f);
        g.setColour (ui::col::muted);
        g.setFont (ui::font (ui::Weight::SemiBold, 11.0f * s));
        g.drawText ("i", dot, Justification::centred, false);
        g.setColour (ui::col::muted);
        g.setFont (ui::font (ui::Weight::Regular, 13.0f * s));
        g.drawFittedText (hintText, Rectangle<float> (60.0f * s, 730.0f * s, 912.0f * s, 36.0f * s).toNearestInt(), Justification::centredLeft, 2, 1.0f);
    }
}
