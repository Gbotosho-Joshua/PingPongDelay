#include "StageComponent.h"

using namespace juce;

StageComponent::StageComponent (PingPongProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    setOpaque (false);
    lastOnsetCount = proc.onsetCounter.load();
    spawn (now());               // one bounce on opening, so the display never starts empty
    lastPreview = now();
}

void StageComponent::spawn (double t0)
{
    hits.push_back ({ t0, juce::jmax (0.02, proc.delaySecondsNow.load()) });
    if (hits.size() > 6)
        hits.erase (hits.begin());
}

void StageComponent::tick()
{
    const double t = now();

    // real notes from the audio thread
    const auto count = proc.onsetCounter.load (std::memory_order_relaxed);
    if (count != lastOnsetCount)
    {
        lastOnsetCount = count;
        lastRealOnset = t;
        spawn (t - 0.010);
    }

    // turning a control while nothing is playing shows what the echo would do
    const Snapshot now_ { roundToInt (proc.pDivision->load()), roundToInt (proc.pFeel->load()), proc.pFeedback->load(),
                          proc.pMix->load(), proc.pPingPong->load(), (float) proc.effectiveBpm.load() };
    const bool changed = now_.div != snapshot.div || now_.feel != snapshot.feel || std::abs (now_.bpm - snapshot.bpm) > 0.01f
                      || std::abs (now_.fb - snapshot.fb) > 0.004f || std::abs (now_.pp - snapshot.pp) > 0.004f
                      || std::abs (now_.mix - snapshot.mix) > 0.004f;
    const bool first = snapshot.div < 0;
    snapshot = now_;
    if (changed && ! first && t - lastRealOnset > 3.0 && t - lastPreview > 1.0)
    {
        hits.clear();
        spawn (t);
        lastPreview = t;
    }

    repaint();
}

//==============================================================================
void StageComponent::drawBackground (Graphics& g, Rectangle<float> r, float s)
{
    const float w = r.getWidth(), h = r.getHeight();
    g.setGradientFill (ColourGradient (Colour (0xff080910), 0, 0, Colour (0xff0b0d15), 0, h, false));
    g.fillRect (r);
    ui::glow (g, w * 0.50f, h * 1.05f, w * 0.60f, h * 0.95f, ui::col::violet.withAlpha (0.20f));
    ui::glow (g, w * 0.10f, h * 0.75f, w * 0.30f, h * 0.60f, ui::col::teal.withAlpha (0.12f));
    ui::glow (g, w * 0.90f, h * 0.75f, w * 0.30f, h * 0.60f, ui::col::violet.withAlpha (0.10f));
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0, h * 0.7f, Colours::black.withAlpha (0.45f), 0, h, false));
    g.fillRect (r);
    ignoreUnused (s);
}

void StageComponent::drawOverlay (Graphics& g, float s) const
{
    const int   div  = jlimit (0, ppd::kNumDivisions - 1, roundToInt (proc.pDivision->load()));
    const int   feel = jlimit (0, ppd::kNumFeels - 1, roundToInt (proc.pFeel->load()));
    const double d   = proc.delaySecondsNow.load();
    const double ms  = d * 1000.0;
    const float  fb  = proc.pFeedback->load();
    const float  w   = (float) getWidth();

    // delay time, large and light
    ui::drawCaption (g, "Delay time", { 26.0f * s, 20.0f * s, 200.0f * s, 16.0f * s }, s);
    const String number = ms >= 100.0 ? String (roundToInt (ms)) : String (ms, 1);
    const auto   bigFont = ui::font (ui::Weight::ExtraLight, 66.0f * s, -0.03f);
    g.setColour (ui::col::fg);
    g.setFont (bigFont);
    const float nw = ui::textWidth (bigFont, number);
    g.drawText (number, Rectangle<float> (26.0f * s, 34.0f * s, nw + 8.0f * s, 76.0f * s), Justification::centredLeft, false);
    g.setColour (ui::col::muted);
    g.setFont (ui::font (ui::Weight::Regular, 15.0f * s));
    g.drawText ("ms", Rectangle<float> (26.0f * s + nw + 10.0f * s, 34.0f * s, 40.0f * s, 76.0f * s).translated (0, 10.0f * s), Justification::centredLeft, false);
    g.setFont (ui::font (ui::Weight::Medium, 13.0f * s));
    g.drawText (ui::noteName (div, feel) + ui::utf8 ("  \xc2\xb7  ") + String (roundToInt (proc.effectiveBpm.load())) + " BPM",
                Rectangle<float> (26.0f * s, 112.0f * s, 320.0f * s, 20.0f * s), Justification::centredLeft, false);

    // width and tail, top right
    const double repeats = fb < 0.02f ? 1.0 : std::ceil (std::log (0.001) / std::log ((double) fb));
    const double tail = repeats * d;
    const String tailText = tail >= 30.0 ? String ("30 s+") : String (tail, 1) + " s";
    const String widthText = String (roundToInt (proc.pPingPong->load() * 100.0f)) + "%";

    const float rx = w - 26.0f * s - 160.0f * s;
    ui::drawCaption (g, "Width", { rx, 22.0f * s, 160.0f * s, 14.0f * s }, s, Justification::centredRight);
    g.setColour (ui::col::fg);
    g.setFont (ui::font (ui::Weight::Light, 20.0f * s, -0.01f));
    g.drawText (widthText, Rectangle<float> (rx, 36.0f * s, 160.0f * s, 26.0f * s), Justification::centredRight, false);
    ui::drawCaption (g, "Tail", { rx, 70.0f * s, 160.0f * s, 14.0f * s }, s, Justification::centredRight);
    g.setColour (ui::col::fg);
    g.setFont (ui::font (ui::Weight::Light, 20.0f * s, -0.01f));
    g.drawText (tailText, Rectangle<float> (rx, 84.0f * s, 160.0f * s, 26.0f * s), Justification::centredRight, false);
}

void StageComponent::paint (Graphics& g)
{
    const auto  bounds = getLocalBounds().toFloat();
    const float w = bounds.getWidth(), h = bounds.getHeight();
    const float s = w / 944.0f;
    if (w < 10.0f) return;

    {
        Path clip;
        clip.addRoundedRectangle (bounds, 20.0f * s);
        g.reduceClipRegion (clip, {});
    }
    drawBackground (g, bounds, s);

    const double t = now();
    const float cx = w * 0.5f;
    const float yF = h * 0.79f;                         // floor line
    const float ph = jmin (96.0f * s, h * 0.27f);       // paddle height
    const float y0 = yF - ph * 0.5f;                    // paddle centre
    const float padX = jmax (40.0f * s, w * 0.08f);
    const float pp = proc.pPingPong->load();
    const float E = (w * 0.5f - padX) * jmax (0.07f, pp);
    const float xL = cx - E, xR = cx + E;
    const float fb = proc.pFeedback->load();
    const float mix = proc.pMix->load();
    const float base = 0.3f + 0.7f * std::sin (mix * MathConstants<float>::halfPi);
    auto level = [&] (int n) { return base * std::pow (fb, (float) (n - 1)); };

    // ---- floor: horizon glow and perspective grid
    const float fh = h - yF;
    {
        ColourGradient horizon (Colours::white.withAlpha (0.0f), 0, yF, Colours::white.withAlpha (0.0f), w, yF, false);
        horizon.addColour (0.5, Colours::white.withAlpha (0.20f));
        g.setGradientFill (horizon);
        g.fillRect (0.0f, yF, w, 1.0f);

        for (int i = 1; i < 7; ++i)
        {
            const float k = std::pow ((float) i / 6.0f, 1.7f);
            g.setColour (Colours::white.withAlpha (0.075f * (1.0f - k * 0.85f)));
            g.fillRect (0.0f, yF + k * fh, w, 1.0f);
        }
        for (int k = -14; k <= 14; ++k)
        {
            g.setColour (Colours::white.withAlpha (0.06f * jmax (0.0f, 1.0f - std::abs ((float) k) / 15.0f)));
            g.drawLine (cx + (float) k * 20.0f * s, yF, cx + (float) k * 95.0f * s, h, 1.0f);
        }
    }

    // ---- where is every ball?
    auto position = [&] (const Hit& hit, double age) -> BallPos
    {
        BallPos p;
        if (age < 0.0) return p;
        const double T = hit.period;
        const int    n = (int) std::floor (age / T) + 1;
        const float  L = level (n);
        if (L < 0.02f) return p;
        const float f = (float) ((age - (double) (n - 1) * T) / T);
        const float x0 = n == 1 ? cx : (((n - 1) % 2) ? xL : xR);
        const float x1 = (n % 2) ? xL : xR;
        const float arcH = (y0 - 34.0f * s) * jmin (1.0f, 0.3f + (float) T / 0.3f);
        p.arc = 4.0f * f * (1.0f - f);
        p.x = jmap (f, x0, x1);
        p.y = y0 - arcH * p.arc;
        p.level = L;
        p.valid = true;
        return p;
    };

    float flash[2] = { 0, 0 };
    struct Ring { float x, r, k; Colour c; };
    std::vector<Ring> rings;
    int alive = 0;

    for (auto& hit : hits)
    {
        const double age = t - hit.t0;
        if (age < 0.0) continue;
        const int n = (int) std::floor (age / hit.period) + 1;
        if (level (n) < 0.02f || age > 30.0) { hit.dead = true; continue; }
        ++alive;

        if (age < 0.5) rings.push_back ({ cx, (float) (age / 0.5), 0.6f, Colours::white });
        const int landed = n - 1;                       // bounces that already happened
        if (landed >= 1)
        {
            const double since = age - (double) landed * hit.period;
            if (since < 0.5)
            {
                const int   side = (landed % 2) ? 0 : 1;
                const float k = (float) (1.0 - since / 0.5) * jmin (1.0f, level (landed) * 1.5f);
                flash[side] = jmax (flash[side], k * (since < 0.12 ? 1.0f : 0.85f));
                rings.push_back ({ side ? xR : xL, (float) (since / 0.5), k, side ? ui::col::violet : ui::col::teal });
            }
        }
    }
    hits.erase (std::remove_if (hits.begin(), hits.end(), [] (const Hit& h_) { return h_.dead; }), hits.end());

    // ---- floor ripples
    for (auto& rg : rings)
    {
        const float rxr = 10.0f * s + rg.r * 90.0f * s;
        g.setColour (rg.c.withAlpha (jlimit (0.0f, 1.0f, 0.5f * (1.0f - rg.r) * rg.k)));
        g.drawEllipse (rg.x - rxr, yF + 4.0f * s - rxr * 0.2f, rxr * 2.0f, rxr * 0.4f, 1.5f);
    }

    // ---- paddles: light pool on the floor, glowing bar, soft reflection
    for (int side = 0; side < 2; ++side)
    {
        const float x = side ? xR : xL;
        const Colour c = side ? ui::col::violet : ui::col::teal;
        const float f = flash[side];

        ui::glow (g, x, yF + 3.0f * s, 90.0f * s, 18.0f * s, c.withAlpha (0.28f + 0.55f * f));

        for (int layer = 3; layer >= 0; --layer)       // halo
        {
            const float spread = (3.0f + (float) layer * (4.0f + 9.0f * f)) * s;
            g.setColour (c.withAlpha ((0.05f + 0.10f * f) * (1.0f - (float) layer * 0.2f)));
            g.fillRoundedRectangle (x - spread, y0 - ph * 0.5f, spread * 2.0f, ph, spread);
        }
        ColourGradient bar (c.withAlpha (0.0f), 0, y0 - ph * 0.5f, c.withAlpha (0.25f), 0, y0 + ph * 0.5f, false);
        bar.addColour (0.3, c.withAlpha (0.55f + 0.45f * f));
        bar.addColour (0.8, c.withAlpha (0.55f + 0.45f * f));
        g.setGradientFill (bar);
        g.fillRoundedRectangle (x - 1.5f * s, y0 - ph * 0.5f, 3.0f * s, ph, 1.5f * s);

        ColourGradient refl (c.withAlpha (0.2f + 0.2f * f), 0, yF, c.withAlpha (0.0f), 0, yF + ph * 0.55f, false);
        g.setGradientFill (refl);
        g.fillRect (x - 1.5f * s, yF, 3.0f * s, jmin (ph * 0.55f, h - yF));
    }

    // source marker where the dry note enters
    g.setColour (Colours::white.withAlpha (0.28f));
    g.drawEllipse (cx - 8.0f * s, yF + 4.0f * s - 2.0f * s, 16.0f * s, 4.0f * s, 1.0f);

    // ---- the balls: comet trail, bloom, floor glow, reflection, bright core
    constexpr int   steps = 14;
    constexpr double dt = 0.011;
    for (auto& hit : hits)
    {
        const double age = t - hit.t0;
        if (age < 0.0) continue;

        BallPos trail[steps + 1];
        for (int j = 0; j <= steps; ++j) trail[j] = position (hit, age - (double) j * dt);
        const BallPos head = trail[0];
        if (! head.valid) continue;

        auto tint = [&] (float x) { return ui::col::accent (jlimit (0.0f, 1.0f, (x - xL) / (xR - xL + 1.0e-6f))); };

        for (int j = steps; j >= 1; --j)
        {
            const auto &a = trail[j], &b = trail[j - 1];
            if (! a.valid || ! b.valid || std::abs (a.x - b.x) > E * 1.2f + 4.0f) continue;
            const float k = 1.0f - (float) j / (float) (steps + 1);
            g.setColour (tint (b.x).withAlpha (jlimit (0.0f, 1.0f, k * k * 0.7f * (0.3f + 0.7f * head.level))));
            Path seg;
            seg.startNewSubPath (a.x, a.y);
            seg.lineTo (b.x, b.y);
            g.strokePath (seg, PathStrokeType ((1.0f + 6.0f * head.level) * k * s * 1.2f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        const Colour c = tint (head.x);
        const float shade = 1.0f - head.arc * 0.55f;
        ui::glow (g, head.x, yF + 4.0f * s, (34.0f * shade + 8.0f) * s, (34.0f * shade + 8.0f) * s * 0.2f, c.withAlpha (0.38f * head.level * shade));

        const float rr = (7.0f + 14.0f * head.level) * s;
        ui::glow (g, head.x, 2.0f * yF - head.y, rr * 2.2f, rr * 2.2f, c.withAlpha (0.16f * head.level));

        const float r = (8.0f + 18.0f * head.level) * s;
        ui::glow (g, head.x, head.y, r * 2.6f, r * 2.6f, c.withAlpha (0.55f * (0.35f + 0.65f * head.level)));
        g.setColour (Colours::white.withAlpha (0.35f + 0.65f * head.level));
        const float core = (2.0f + 3.2f * head.level) * s;
        g.fillEllipse (head.x - core, head.y - core, core * 2.0f, core * 2.0f);
    }

    // ---- labels under the paddles
    g.setFont (ui::font (ui::Weight::SemiBold, 11.0f * s, 0.3f));
    g.setColour (ui::col::teal.withAlpha (0.85f));
    g.drawText ("L", Rectangle<float> (xL - 20.0f * s, yF + 14.0f * s, 40.0f * s, 16.0f * s), Justification::centred, false);
    g.setColour (ui::col::violet.withAlpha (0.9f));
    g.drawText ("R", Rectangle<float> (xR - 20.0f * s, yF + 14.0f * s, 40.0f * s, 16.0f * s), Justification::centred, false);

    if (alive == 0)
    {
        g.setColour (ui::col::muted);
        g.setFont (ui::font (ui::Weight::Medium, 12.0f * s));
        g.drawText ("Waiting for sound. Play something through the plugin.", Rectangle<float> (0, h - 28.0f * s, w, 18.0f * s), Justification::centred, false);
    }

    drawOverlay (g, s);

    g.setColour (ui::col::hair());
    g.drawRoundedRectangle (bounds.reduced (0.5f), 20.0f * s, 1.0f);
}
