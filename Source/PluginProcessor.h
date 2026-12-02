#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

#include "PingPongEngine.h"

namespace ids
{
inline constexpr const char* division = "division";
inline constexpr const char* feel     = "feel";
inline constexpr const char* feedback = "feedback";
inline constexpr const char* mix      = "mix";
inline constexpr const char* pingpong = "pingpong";
inline constexpr const char* lowcut   = "lowcut";
inline constexpr const char* highcut  = "highcut";
inline constexpr const char* output   = "output";
inline constexpr const char* bpm      = "bpm";
inline constexpr const char* hostsync = "hostsync";
} // namespace ids

class PingPongProcessor : public juce::AudioProcessor
{
public:
    PingPongProcessor();
    ~PingPongProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    /** Raw parameter values, cached so the audio thread never looks anything up by name. */
    std::atomic<float> *pDivision, *pFeel, *pFeedback, *pMix, *pPingPong, *pLowCut, *pHighCut, *pOutput, *pBpm, *pHostSync;

    //==========================================================================
    // Telemetry for the editor. Written by the audio thread, read by the UI thread.
    std::atomic<double>   effectiveBpm   { 120.0 };  // tempo actually used for the echoes
    std::atomic<double>   hostBpm        { 0.0 };    // tempo reported by the host (0 if none)
    std::atomic<bool>     hostBpmValid   { false };
    std::atomic<double>   delaySecondsNow { 0.25 };
    std::atomic<uint32_t> onsetCounter   { 0 };      // increments for every note the input plays
    std::atomic<float>    peakL { 0.0f }, peakR { 0.0f }; // output peaks since the UI last read them

private:
    ppd::PingPongEngine engine;
    ppd::OnsetDetector  onsets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PingPongProcessor)
};
