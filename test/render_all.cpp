// Renders factory presets through the real plugin (processBlock) to <outdir>/<preset>.wav and saves each preset's
// session state to <outdir>/<preset>.state. With a third argument, loads that saved session state instead and
// renders it to <outdir>/<name>.wav (old-session compatibility check).
//   TormentRenderAll <outdir> [first preset name] | TormentRenderAll <outdir> --state <file> <name>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

static void renderTo (TormentProcessor& proc, const juce::File& f, double seconds = 11.0)
{
    const double sr = 48000.0; const int B = 512;
    proc.prepareToPlay (sr, B);
    juce::AudioBuffer<float> out (2, (int) (sr * seconds)), buf (2, B);
    const int blocks = out.getNumSamples() / B;
    for (int b = 0; b < blocks; ++b)
    {
        const double t = b * B / sr;
        juce::MidiBuffer midi;
        auto at = [&] (double sec) { return t <= sec && sec < t + B / sr; };
        if (at (0.0))  midi.addEvent (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 100), 0);
        if (at (3.0))  midi.addEvent (juce::MidiMessage::noteOn (1, 47, (juce::uint8) 85), 0);
        if (at (5.5))  midi.addEvent (juce::MidiMessage::noteOn (1, 46, (juce::uint8) 85), 0);
        if (at (5.5))  midi.addEvent (juce::MidiMessage::noteOff (1, 47), 1);
        if (at (8.0))  { midi.addEvent (juce::MidiMessage::noteOff (1, 40), 0); midi.addEvent (juce::MidiMessage::noteOff (1, 46), 0); }
        buf.clear(); proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, b * B, buf, c, 0, B);
    }
    f.deleteFile();
    juce::WavAudioFormat wav;
    if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 32, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples()); }
    std::printf ("%s  peak %.3f\n", f.getFileName().toRawUTF8(), out.getMagnitude (0, out.getNumSamples()));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    dir.createDirectory();
    TormentProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    if (argc > 4 && juce::String (argv[2]) == "--gui")   // --gui <preset> <lane 0-7>: screenshot the editor
    {
        for (int i = 0; i < proc.getNumFactoryPresets(); ++i) if (proc.getProgramName (i) == juce::String (argv[3])) proc.setCurrentProgram (i);
        proc.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 100), 0);
        for (int b = 0; b < 37; ++b) { buf.clear(); proc.processBlock (buf, midi); midi.clear(); }   // playhead on a step
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (auto* lanes = dynamic_cast<StepLaneEditor*> (ed->findChildWithID ("lanes")))
        {
            lanes->setLane (juce::String (argv[4]).getIntValue());
            lanes->update (proc.getCurrentStep(), (int) proc.apvts.getRawParameterValue ("seqSteps")->load(), true);
        }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const auto f = dir.getChildFile (juce::String (argv[3]).replaceCharacter (' ', '_') + "_lane" + argv[4] + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::printf ("%s\n", f.getFullPathName().toRawUTF8());
        return 0;
    }
    if (argc > 3 && juce::String (argv[2]) == "--nosq")   // --nosq <preset>: the preset with the sequencer switched off
    {
        for (int i = 0; i < proc.getNumFactoryPresets(); ++i) if (proc.getProgramName (i) == juce::String (argv[3])) proc.setCurrentProgram (i);
        proc.apvts.getParameter ("seqOn")->setValueNotifyingHost (0.0f);
        renderTo (proc, dir.getChildFile (juce::String (argv[3]).replaceCharacter (' ', '_') + "_sequencer_off.wav"));
        return 0;
    }
    if (argc > 4 && juce::String (argv[2]) == "--state")
    {
        juce::MemoryBlock mb; juce::File (argv[3]).loadFileAsData (mb);
        proc.setStateInformation (mb.getData(), (int) mb.getSize());
        if (auto* on = proc.apvts.getRawParameterValue ("seqOn"))
            std::printf ("loaded: gateDepth %.2f seqOn %.0f\n", proc.apvts.getRawParameterValue ("gateDepth")->load(), on->load());
        renderTo (proc, dir.getChildFile (juce::String (argv[4]) + ".wav"));
        return 0;
    }
    const juce::String first = argc > 2 ? juce::String (argv[2]) : juce::String();
    bool started = first.isEmpty();
    for (int i = 0; i < proc.getNumFactoryPresets(); ++i)
    {
        if (proc.getProgramName (i) == first) started = true;
        if (! started) continue;
        proc.setCurrentProgram (i);
        const auto base = juce::File::createLegalFileName (proc.getProgramName (i)).replaceCharacter (' ', '_');
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        dir.getChildFile (base + ".state").replaceWithData (mb.getData(), mb.getSize());
        renderTo (proc, dir.getChildFile (base + ".wav"));
    }
    return 0;
}
