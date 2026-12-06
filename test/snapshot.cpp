// Headless checks run in CI:
//  1) renders the editor to gui.png
//  2) user-preset round trip: save -> list -> change -> reload -> delete
//  3) clicks SAVE and renders the name dialog to gui_save.png
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"

static bool writePng (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    if (auto os = f.createOutputStream()) return juce::PNGImageFormat().writeImageToStream (img, *os);
    return false;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argc > 1 ? juce::File (juce::String (argv[1])).getParentDirectory() : juce::File::getCurrentWorkingDirectory());
    int failures = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("[%s] %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++failures; };
    {
        TormentProcessor proc;
        proc.setPlayConfigDetails (0, 2, 48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        check (writePng (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), dir.getChildFile ("gui.png")), "main snapshot");

        // ---- opens on Init (Clean) with every effect off
        check (proc.getProgramName (proc.getCurrentProgram()) == "Init (Clean)", "opens on Init (Clean)");
        {
            bool off = true;
            for (auto id : { "dread", "torment", "ringMix", "wobble", "gateDepth", "distDrive", "delayMix", "reverbMix" })
                off = off && proc.apvts.getRawParameterValue (id)->load() < 0.0001f;
            check (off, "Init (Clean): all effects off");
        }
        // ---- RAISE HELL: changes effects, never touches sources / envelope / output
        {
            const float droneBefore = proc.apvts.getRawParameterValue ("droneLevel")->load();
            const float outBefore   = proc.apvts.getRawParameterValue ("outputDb")->load();
            const float attackBefore = proc.apvts.getRawParameterValue ("attack")->load();
            const auto character = proc.raiseHell();
            std::printf ("raise hell -> %s\n", character.toRawUTF8());
            check (character.isNotEmpty(), "raise hell returns a character");
            check (proc.apvts.getRawParameterValue ("reverbMix")->load() > 0.05f, "raise hell set the reverb");
            check (proc.apvts.getRawParameterValue ("droneLevel")->load() == droneBefore
                   && proc.apvts.getRawParameterValue ("outputDb")->load() == outBefore
                   && proc.apvts.getRawParameterValue ("attack")->load() == attackBefore, "raise hell leaves sources/envelope/output alone");
            // knobs must still work after RAISE HELL: render through the real processBlock, turn knobs, render again
            auto renderPlugin = [&proc]
            {
                proc.prepareToPlay (48000.0, 512);
                std::vector<float> out; juce::AudioBuffer<float> buf (2, 512);
                for (int b = 0; b < 140; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 45, (juce::uint8) 110), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 52, (juce::uint8) 100), 0); }
                    buf.clear(); proc.processBlock (buf, midi);
                    out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 512);
                }
                return out;
            };
            auto diffDb = [] (const std::vector<float>& a, const std::vector<float>& b)
            { double d = 0, sg = 0; for (size_t i = 0; i < a.size(); ++i) { d += (a[i] - b[i]) * (a[i] - b[i]); sg += a[i] * a[i]; } return 10.0 * std::log10 (d / (sg + 1e-20) + 1e-20); };
            auto turn = [&proc] (const char* id, float value) { auto* rp = proc.apvts.getParameter (id); rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->convertTo0to1 (value)); rp->endChangeGesture(); };
            for (int round = 0; round < 3; ++round)
            {
                proc.raiseHell();
                const auto before = renderPlugin();
                const float d0 = proc.apvts.getRawParameterValue ("delayMix")->load(), r0 = proc.apvts.getRawParameterValue ("ringMix")->load();
                turn ("delayMix", juce::jmin (1.0f, d0 + 0.45f)); turn ("ringMix", juce::jmin (1.0f, r0 + 0.5f));
                const double dd = diffDb (before, renderPlugin());
                std::printf ("after raise hell round %d: turning Delay+Ring up changed the output by %.1f dB\n", round, dd);
                check (dd > -21.0, "knobs still change the sound after RAISE HELL");
            }

            juce::TextButton* hb = nullptr;
            for (auto* c : ed->getChildren()) if (auto* tb = dynamic_cast<juce::TextButton*> (c)) if (tb->getButtonText() == "RAISE HELL") hb = tb;
            check (hb != nullptr, "RAISE HELL button exists");
            if (hb != nullptr && hb->onClick) hb->onClick();
            check (writePng (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), dir.getChildFile ("gui_hell.png")), "raise hell snapshot");
            proc.setCurrentProgram (0);
        }

        // ---- DRONE TYPE: old sessions (saved before droneType existed) load as Classic; every drone preset plays
        {
            proc.setCurrentProgram (0);
            check (proc.apvts.getRawParameterValue ("droneType")->load() < 0.5f, "default drone type is Classic Saws");
            auto* dt = proc.apvts.getParameter ("droneType");
            dt->setValueNotifyingHost (dt->convertTo0to1 (7.0f));
            auto old = proc.apvts.copyState();
            for (int i = old.getNumChildren(); --i >= 0;)
                if (old.getChild (i).getProperty ("id").toString() == "droneType") old.removeChild (i, nullptr);
            juce::MemoryBlock mb;
            if (auto xml = old.createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, mb);
            proc.setStateInformation (mb.getData(), (int) mb.getSize());
            check (proc.apvts.getRawParameterValue ("droneType")->load() < 0.5f, "pre-1.14 session loads with Classic Saws");

            int dronePresets = 0, silent = 0;
            for (int i = 0; i < proc.getNumFactoryPresets(); ++i)
            {
                proc.setCurrentProgram (i);
                if (proc.apvts.getRawParameterValue ("droneType")->load() < 0.5f) continue;
                ++dronePresets;
                proc.prepareToPlay (48000.0, 512);
                juce::AudioBuffer<float> buf (2, 512); double e = 0;
                for (int b = 0; b < 200; ++b)
                {
                    juce::MidiBuffer midi; if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 45, (juce::uint8) 100), 0);
                    buf.clear(); proc.processBlock (buf, midi);
                    for (int s = 0; s < 512; ++s) e += buf.getSample (0, s) * buf.getSample (0, s);
                }
                if (! (e > 1e-3) || ! std::isfinite (e)) { ++silent; std::printf ("   silent/bad: %s\n", proc.getProgramName (i).toRawUTF8()); }
            }
            std::printf ("drone-type presets: %d\n", dronePresets);
            check (dronePresets >= 16 && silent == 0, "every drone-type preset plays");
            for (int i = 0; i < proc.getNumFactoryPresets(); ++i)
                if (proc.getProgramName (i) == "Choir of the Damned") proc.setCurrentProgram (i);
            {
                std::unique_ptr<juce::AudioProcessorEditor> fresh (proc.createEditor());   // fresh editor: shows the preset name, no RAISE HELL banner
                check (writePng (fresh->createComponentSnapshot (fresh->getLocalBounds(), true, 2.0f), dir.getChildFile ("gui_drone.png")), "drone type snapshot");
            }
            proc.setCurrentProgram (0);
        }

        // ---- preset folder location (matches Possessed)
        const auto folder = TormentProcessor::getUserPresetFolder().getFullPathName();
        std::printf ("preset folder: %s\n", folder.toRawUTF8());
       #if JUCE_MAC
        check (folder.contains ("Library/Application Support/Castle Danger/Torment/Presets"), "preset folder is in Application Support");
       #endif
        // ---- preset round trip
        const juce::String name = "CI Test Preset";
        const int before = proc.getNumPrograms();
        auto* drive = proc.apvts.getParameter ("distDrive");
        drive->setValueNotifyingHost (drive->convertTo0to1 (0.73f));
        check (proc.saveUserPreset (name), "save user preset");
        check (proc.getNumPrograms() == before + 1, "preset count +1 after save");
        check (proc.getProgramName (proc.getCurrentProgram()) == name, "saved preset becomes current");
        const int idx = proc.getCurrentProgram();
        proc.setCurrentProgram (0);
        check (std::abs (proc.apvts.getRawParameterValue ("distDrive")->load()) < 0.001f, "factory preset resets drive");
        proc.setCurrentProgram (idx);
        check (std::abs (proc.apvts.getRawParameterValue ("distDrive")->load() - 0.73f) < 0.01f, "user preset restores drive");
        check (proc.deleteUserPreset (idx), "delete user preset");
        check (proc.getNumPrograms() == before && ! proc.userPresetExists (name), "preset gone after delete");
        check (! proc.deleteUserPreset (0), "factory preset cannot be deleted");

        // ---- click SAVE and capture the dialog
        juce::TextButton* save = nullptr;
        for (auto* c : ed->getChildren())
            if (auto* tb = dynamic_cast<juce::TextButton*> (c)) if (tb->getButtonText() == "SAVE") save = tb;
        check (save != nullptr, "SAVE button exists");
        if (save != nullptr && save->onClick)
        {
            save->onClick();
            bool found = false;
            for (auto* c : ed->getChildren())
                if (auto* aw = dynamic_cast<juce::AlertWindow*> (c))
                {
                    found = true;
                    if (auto* te = aw->getTextEditor ("name")) te->setText ("Chained In The Basement");
                }
            check (found, "save dialog opens");
            check (writePng (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), dir.getChildFile ("gui_save.png")), "dialog snapshot");
        }
        ed.reset();
    }
    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
