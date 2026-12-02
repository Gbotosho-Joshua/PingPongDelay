#pragma once

#include "PluginProcessor.h"
#include "PremiumLookAndFeel.h"
#include "StageComponent.h"
#include "Widgets.h"

/**
    The plugin window: one dark faceplate. Designed on a 1000 x 780 grid and scaled to whatever
    size the user drags it to (the aspect ratio is locked, so nothing ever reflows).
*/
class PingPongEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit PingPongEditor (PingPongProcessor&);
    ~PingPongEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseEnter (const juce::MouseEvent&) override { showHintFor (); }
    void mouseMove  (const juce::MouseEvent&) override { showHintFor(); }
    void mouseExit  (const juce::MouseEvent&) override { setHint ({}); }

    /** One display frame: updates animation, meters and readouts. Public so tools can drive it. */
    void tick();

    static constexpr int designWidth = 1000, designHeight = 780;

private:
    void timerCallback() override { tick(); }
    void showHintFor();
    void setHint (const juce::String& text);
    juce::Rectangle<int> scaled (float x, float y, float w, float h) const;
    float scale() const { return (float) getWidth() / (float) designWidth; }

    PingPongProcessor& processor;
    PremiumLookAndFeel lookAndFeel;

    StageComponent stage;
    NoteRail       rail;
    FeelSelector   feelSelector;
    TempoStepper   tempo;
    HostSyncPill   pill;
    LevelMeter     meter;
    Knob           kFeedback, kMix, kPingPong, kLowCut, kHighCut, kLevel;
    juce::ButtonParameterAttachment pillAttachment;

    juce::Image grain;
    juce::String readoutBig, readoutSmall, hintText;
    float meterL = 0.0f, meterR = 0.0f;
    bool  hasHint = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PingPongEditor)
};
