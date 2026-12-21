// Plugin-level smoke test: every factory preset must produce finite, bounded, audible output; state round trip.
#include "PluginProcessor.h"
#include <cstdio>
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    int bad = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        MegaGammaProcessor proc;
        proc.setPlayConfigDetails (0, 2, 48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
        std::printf ("%-26s %8s %8s %s\n", "preset", "rms", "peak", pass ? "(second pass: after state round trip)" : "");
        for (int i = 0; i < proc.numFactoryPresets(); ++i)
        {
            proc.loadFactoryPreset (i);
            if (pass) { juce::MemoryBlock mb; proc.getStateInformation (mb); proc.setStateInformation (mb.getData(), (int) mb.getSize()); }
            double acc = 0; float peak = 0; bool fin = true; int n = 0;
            for (int blk = 0; blk < 200; ++blk)
            {
                juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer mid;
                if (blk == 0) mid.addEvent (juce::MidiMessage::noteOn (1, 52, (juce::uint8) 100), 0);
                if (blk == 120) mid.addEvent (juce::MidiMessage::noteOff (1, 52), 0);
                proc.processBlock (buf, mid);
                if (blk >= 4 && blk < 120)
                    for (int s = 0; s < 512; ++s) { const float v = buf.getSample (0, s); acc += (double) v * v; ++n; peak = std::max (peak, std::fabs (v)); fin = fin && std::isfinite (v); }
            }
            const double rms = std::sqrt (acc / n);
            const bool silent = rms < 1.0e-4; if (! fin || silent || peak > 1.0001f) ++bad;
            std::printf ("%-26s %8.4f %8.4f %s\n", proc.factoryName (i).toRawUTF8(), rms, peak, ! fin ? "NON-FINITE" : (silent ? "SILENT" : ""));
        }
    }
    std::printf ("%d problem(s)\n", bad);
    return bad ? 1 : 0;
}
