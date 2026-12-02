#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
namespace
{
juce::String formatPercent (float v, int)          { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
float        parsePercent (const juce::String& t)  { return t.getFloatValue() / 100.0f; }

juce::String formatHz (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
}
float parseHz (const juce::String& t)
{
    const float n = t.getFloatValue();
    return t.containsIgnoreCase ("k") ? n * 1000.0f : n;
}

juce::String formatDb (float v, int)
{
    if (std::abs (v) < 0.05f) return "0.0 dB";
    return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB";
}
float parseDb (const juce::String& t) { return t.getFloatValue(); }

juce::String formatBpm (float v, int) { return juce::String (juce::roundToInt (v)) + " BPM"; }
float        parseBpm (const juce::String& t) { return t.getFloatValue(); }

/** Exact logarithmic mapping, so the knob feels even from 20 Hz to 1 kHz or 1 kHz to 20 kHz. */
juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float n) { return s * std::pow (e / s, n); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float, float, float v)     { return v; } };
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout PingPongProcessor::createLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::division, 1 }, "Time Division",
                                                         StringArray { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" }, 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::feel, 1 }, "Feel",
                                                         StringArray { "Straight", "Dotted", "Triplet" }, 0));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::feedback, 1 }, "Feedback",
                                                        NormalisableRange<float> (0.0f, ppd::kMaxFeedback, 0.001f), 0.55f,
                                                        Attr().withStringFromValueFunction (formatPercent).withValueFromStringFunction (parsePercent)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::mix, 1 }, "Mix",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.4f,
                                                        Attr().withStringFromValueFunction (formatPercent).withValueFromStringFunction (parsePercent)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::pingpong, 1 }, "Ping-Pong",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f,
                                                        Attr().withStringFromValueFunction (formatPercent).withValueFromStringFunction (parsePercent)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::lowcut, 1 }, "Low Cut", logRange (20.0f, 1000.0f), 120.0f,
                                                        Attr().withStringFromValueFunction (formatHz).withValueFromStringFunction (parseHz)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::highcut, 1 }, "High Cut", logRange (1000.0f, 20000.0f), 5000.0f,
                                                        Attr().withStringFromValueFunction (formatHz).withValueFromStringFunction (parseHz)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::output, 1 }, "Output",
                                                        NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
                                                        Attr().withStringFromValueFunction (formatDb).withValueFromStringFunction (parseDb)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids::bpm, 1 }, "Manual BPM",
                                                        NormalisableRange<float> (40.0f, 240.0f, 1.0f), 120.0f,
                                                        Attr().withStringFromValueFunction (formatBpm).withValueFromStringFunction (parseBpm)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ids::hostsync, 1 }, "Host Sync", true));

    return { p.begin(), p.end() };
}

//==============================================================================
PingPongProcessor::PingPongProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PingPongDelay", createLayout())
{
    pDivision = apvts.getRawParameterValue (ids::division);
    pFeel     = apvts.getRawParameterValue (ids::feel);
    pFeedback = apvts.getRawParameterValue (ids::feedback);
    pMix      = apvts.getRawParameterValue (ids::mix);
    pPingPong = apvts.getRawParameterValue (ids::pingpong);
    pLowCut   = apvts.getRawParameterValue (ids::lowcut);
    pHighCut  = apvts.getRawParameterValue (ids::highcut);
    pOutput   = apvts.getRawParameterValue (ids::output);
    pBpm      = apvts.getRawParameterValue (ids::bpm);
    pHostSync = apvts.getRawParameterValue (ids::hostsync);
}

bool PingPongProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Stereo out always; mono or stereo in (a mono source is fed to both sides).
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void PingPongProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    onsets.prepare (sampleRate);
}

void PingPongProcessor::reset()
{
    engine.reset();   // clears the echoes, e.g. after bypass or when the transport jumps
    onsets.reset();
}

double PingPongProcessor::getTailLengthSeconds() const
{
    const double d  = delaySecondsNow.load();
    const double fb = (double) pFeedback->load();
    const double repeats = fb < 0.01 ? 1.0 : std::ceil (std::log (0.001) / std::log (fb)); // until 60 dB down
    return juce::jlimit (0.05, 60.0, repeats * d + 0.1);
}

//==============================================================================
void PingPongProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    // Mono source: feed the same signal to both sides. Anything beyond stereo is silenced.
    if (getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    // ---- tempo: follow the host when it tells us, otherwise use the manual BPM
    double host = 0.0;
    bool   hostValid = false;
    if (auto* transport = getPlayHead())
        if (auto position = transport->getPosition())
            if (auto hostTempo = position->getBpm())
            {
                host = *hostTempo;
                hostValid = host >= 20.0 && host <= 999.0;
            }

    const bool   useHost = pHostSync->load() >= 0.5f && hostValid;
    const double bpm     = useHost ? host : (double) pBpm->load();

    hostBpm.store (hostValid ? host : 0.0);
    hostBpmValid.store (hostValid);
    effectiveBpm.store (bpm);

    ppd::PingPongEngine::Params params;
    params.bpm       = bpm;
    params.division  = juce::jlimit (0, ppd::kNumDivisions - 1, juce::roundToInt (pDivision->load()));
    params.feel      = juce::jlimit (0, ppd::kNumFeels - 1, juce::roundToInt (pFeel->load()));
    params.feedback  = pFeedback->load();
    params.mix       = pMix->load();
    params.pingPong  = pPingPong->load();
    params.lowCutHz  = pLowCut->load();
    params.highCutHz = pHighCut->load();
    params.outputDb  = pOutput->load();
    engine.setParams (params);
    delaySecondsNow.store (engine.getDelaySeconds());

    // ---- note starts, so the display can launch a bouncing ball per note
    if (const int found = onsets.process (left, right, numSamples))
        onsetCounter.fetch_add ((uint32_t) found, std::memory_order_relaxed);

    // ---- the delay itself, in place
    engine.process (left, right, left, right, numSamples);

    // ---- output peaks for the meters (UI resets them after reading)
    const float pl = buffer.getMagnitude (0, 0, numSamples);
    const float pr = buffer.getMagnitude (1, 0, numSamples);
    if (pl > peakL.load (std::memory_order_relaxed)) peakL.store (pl, std::memory_order_relaxed);
    if (pr > peakR.load (std::memory_order_relaxed)) peakR.store (pr, std::memory_order_relaxed);
}

//==============================================================================
juce::AudioProcessorEditor* PingPongProcessor::createEditor()
{
    return new PingPongEditor (*this);
}

void PingPongProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PingPongProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PingPongProcessor();
}
