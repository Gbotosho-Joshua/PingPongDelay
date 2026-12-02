#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UiCommon.h"

/**
    The hero display. Every note that plays through the plugin launches a glowing ball that
    bounces left, right, left... at the real delay time, getting smaller with each bounce
    exactly as fast as the Feedback knob says it fades. Width follows the Ping-pong knob.
*/
class StageComponent : public juce::Component
{
public:
    explicit StageComponent (PingPongProcessor& p);

    /** Call once per display frame: picks up new notes from the audio thread and repaints. */
    void tick();

    void paint (juce::Graphics& g) override;

private:
    struct Hit
    {
        double t0;     // when the note started (seconds, UI clock)
        double period; // delay time in seconds, fixed when the note started
        bool   dead = false;
    };
    struct BallPos
    {
        float x = 0, y = 0, level = 0, arc = 0;
        bool  valid = false;
    };

    static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    void spawn (double t0);
    void drawBackground (juce::Graphics& g, juce::Rectangle<float> r, float s);
    void drawOverlay (juce::Graphics& g, float s) const;

    PingPongProcessor& proc;
    std::vector<Hit>   hits;
    uint32_t           lastOnsetCount = 0;
    double             lastRealOnset = -100.0, lastPreview = -100.0;

    // snapshot of the controls, to show a preview bounce when the user turns something
    struct Snapshot { int div = -1, feel = -1; float fb = -1, mix = -1, pp = -1, bpm = -1; } snapshot;
};
