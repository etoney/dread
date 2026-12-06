// Renders every DRONE TYPES factory preset through the real plugin (processBlock) to <outdir>/<preset>.wav
//   TormentPresetDemo <outdir>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    dir.createDirectory();
    TormentProcessor proc;
    const double sr = 48000.0; const int B = 512;
    proc.setPlayConfigDetails (0, 2, sr, B);
    bool started = false;
    for (int i = 0; i < proc.getNumFactoryPresets(); ++i)
    {
        if (proc.getProgramName (i) == "Grave Pressure") started = true;
        if (! started) continue;
        proc.setCurrentProgram (i);
        proc.prepareToPlay (sr, B);
        juce::AudioBuffer<float> out (2, (int) (sr * 11.0)), buf (2, B);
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
        const auto f = dir.getChildFile (juce::File::createLegalFileName (proc.getProgramName (i)).replaceCharacter (' ', '_') + ".wav");
        f.deleteFile();
        juce::WavAudioFormat wav;
        if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 16, {}, 0)))
            { os.release(); w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples()); }
        std::printf ("%s  peak %.3f\n", f.getFileName().toRawUTF8(), out.getMagnitude (0, out.getNumSamples()));
    }
    return 0;
}
