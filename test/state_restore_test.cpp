// Session-restore check: a saved session must come back on the preset (and the tweaks) it was saved with, even when
// the host sends a stale program change right after restoring it (Fender Studio Pro did, which reset Torment to
// "Unease"). Exit code 0 = pass.
#include "../Source/PluginProcessor.h"

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; }

static bool sameParams (TormentProcessor& a, TormentProcessor& b)
{
    for (auto* p : a.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (std::abs (rp->getValue() - b.apvts.getParameter (rp->getParameterID())->getValue()) > 1.0e-6f) return false;
    return true;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    TormentProcessor saved;
    int target = -1;
    for (int i = 0; i < saved.getNumFactoryPresets(); ++i) if (saved.getProgramName (i) == "Total Dread") target = i;
    check (target > 1, "found the Total Dread preset");
    saved.loadProgram (target);
    if (auto* p = saved.apvts.getParameter ("cutoff")) p->setValueNotifyingHost (0.3f);   // a tweak on top of the preset
    juce::MemoryBlock state;
    saved.getStateInformation (state);

    {   // plain reopen
        TormentProcessor reopened;
        reopened.setStateInformation (state.getData(), (int) state.getSize());
        check (reopened.getCurrentProgram() == target, "reopen: same preset selected");
        check (sameParams (saved, reopened), "reopen: same sound (preset + tweak)");
    }
    {   // host restores the session, then sends the stale "Program" it remembered (Unease = 1, or Init = 0)
        for (int stale : { 0, 1, target })
        {
            TormentProcessor reopened;
            reopened.setStateInformation (state.getData(), (int) state.getSize());
            reopened.setCurrentProgram (stale);
            check (reopened.getCurrentProgram() == target, "stale host program change after restore: preset kept");
            check (sameParams (saved, reopened), "stale host program change after restore: sound kept");
        }
    }
    {   // a host program change long after the restore still works (host preset browser), and our own menu always does
        TormentProcessor fresh;
        fresh.setCurrentProgram (1);
        check (fresh.getCurrentProgram() == 1 && fresh.getProgramName (1) == "Unease", "host program change without a restore loads it");
        fresh.loadProgram (target);
        check (fresh.getCurrentProgram() == target, "own preset menu loads a preset");
    }
    std::printf (fails == 0 ? "ALL PASS\n" : "%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
