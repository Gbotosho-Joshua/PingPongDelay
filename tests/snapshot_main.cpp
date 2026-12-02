// Renders the plugin editor to a PNG without a plugin host, for quick visual checks.
//   PingPongSnapshot out.png [delayMs=450] [width=1000] [key=value ...]
// key=value pairs set parameters first (division, feel, feedback, mix, pingpong, lowcut, highcut, output, bpm).
#include "PluginEditor.h"
#include "PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const juce::String outPath = argc > 1 ? argv[1] : "snapshot.png";
    const int  waitMs = argc > 2 ? juce::String (argv[2]).getIntValue() : 450;
    const int  width  = argc > 3 ? juce::String (argv[3]).getIntValue() : 1000;

    PingPongProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    for (int i = 4; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        if (auto* p = processor.apvts.getParameter (arg.upToFirstOccurrenceOf ("=", false, false)))
        {
            const float v = arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
        }
    }

    // run one block of audio so the processor publishes its tempo and delay readouts
    juce::AudioBuffer<float> buffer (2, 512);
    buffer.clear();
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (width, width * PingPongEditor::designHeight / PingPongEditor::designWidth);

    // let the first preview bounce travel for a while
    const auto start = juce::Time::getMillisecondCounter();
    while (juce::Time::getMillisecondCounter() - start < (juce::uint32) waitMs)
    {
        if (auto* e = dynamic_cast<PingPongEditor*> (editor.get())) e->tick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (16);
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    juce::File f (outPath);
    f.deleteFile();
    juce::FileOutputStream stream (f);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    std::printf ("wrote %s (%d x %d)\n", outPath.toRawUTF8(), image.getWidth(), image.getHeight());
    editor.reset();
    return 0;
}
