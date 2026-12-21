#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Params.h"

// Parameter table. Panel sliders use the units printed on the faceplate (0..10, 1..5, +-2).
// IDs are stored in DAW projects: never rename them.
namespace pid
{
enum class Kind { Float, Choice, Bool };
struct Spec
{
    const char* id; const char* name; Kind kind;
    float lo, hi, def, step;
    const char* choices;   // '|'-separated (Choice kind)
};

inline const std::vector<Spec>& all()
{
    static const std::vector<Spec> v = {
        // ---- panel ----
        { "volume",          "Master Volume",     Kind::Float, 0, 10, 7.5f, 0.01f, "" },
        { "tsTune",          "Tuning Tone Sources", Kind::Float, -3, 3, 0, 0.01f, "" },
        { "polyTune",        "Tuning Polyphony",  Kind::Float, -2.5f, 2.5f, 0, 0.01f, "" },
        { "lfoWave",         "LFO Wave Shape",    Kind::Choice, 0, 2, 0, 1, "Triangle|Square|Random" },
        { "autoTrigger",     "Auto Contour Trigger", Kind::Bool, 0, 1, 0, 1, "" },
        { "tsMod",           "Mod Tone Sources",  Kind::Float, 0, 10, 0, 0.01f, "" },
        { "filterMod",       "Mod Filter",        Kind::Float, 0, 10, 0, 0.01f, "" },
        { "glide",           "Keyboard Glide",    Kind::Float, 0, 10, 0, 0.01f, "" },
        { "lfoRate",         "LFO Rate",          Kind::Float, 1, 5, 1, 0.01f, "" },
        { "sync",            "Sync 2>1",          Kind::Bool, 0, 1, 0, 1, "" },
        { "ts1Oct",          "TS1 Octave",        Kind::Choice, 0, 2, 0, 1, "0|-1|-2" },
        { "ts1Wave",         "TS1 Wave Shape",    Kind::Choice, 0, 1, 0, 1, "Saw|Square" },
        { "detune",          "TS2 Detune",        Kind::Float, -2, 2, 0, 0.01f, "" },
        { "ts2Oct",          "TS2 Octave",        Kind::Choice, 0, 2, 1, 1, "+1|0|-1" },
        { "ts2Wave",         "TS2 Wave Shape",    Kind::Choice, 0, 1, 0, 1, "Saw|Pulse" },
        { "sustain",         "Sustain",           Kind::Choice, 0, 1, 1, 1, "Out|In" },
        { "vcaMode",         "Tone Sources Mode", Kind::Choice, 0, 2, 0, 1, "Contoured|Keyed|Continuous" },
        { "rise",            "Rise Time",         Kind::Float, 0, 10, 0, 0.01f, "" },
        { "fall",            "Fall Time",         Kind::Float, 0, 10, 0, 0.01f, "" },
        { "tracking",        "Keyboard Tracking", Kind::Choice, 0, 2, 0, 1, "Out|1/2|Full" },
        { "cutoff",          "Cutoff Freq",       Kind::Float, 0, 10, 10, 0.01f, "" },
        { "peakEmph",        "Peak Emph",         Kind::Float, 0, 10, 0, 0.01f, "" },
        { "contouredCutoff", "Contoured Cutoff",  Kind::Float, 0, 10, 0, 0.01f, "" },
        { "mixTone1",        "Mixer Tone One",    Kind::Float, 0, 10, 6, 0.01f, "" },
        { "mixTone2",        "Mixer Tone Two",    Kind::Float, 0, 10, 0, 0.01f, "" },
        { "mixNoise",        "Mixer Noise",       Kind::Float, 0, 10, 0, 0.01f, "" },
        { "mixBell",         "Mixer Bell Tone",   Kind::Float, 0, 10, 0, 0.01f, "" },
        { "mixPoly",         "Mixer Polyphony",   Kind::Float, 0, 10, 0, 0.01f, "" },
        // ---- off-faceplate options (neutral by default) ----
        { "ageYear",         "Unit Age (year)",   Kind::Float, 1981, 2026, 1983, 1, "" },
        { "masterTune",      "Master Tune (cents)", Kind::Float, -100, 100, 0, 0.1f, "" },
        { "velocity",        "Velocity Amount",   Kind::Float, 0, 1, 0, 0.01f, "" },
        { "wheelPitch",      "Mod Wheel > Pitch (st)", Kind::Float, 0, 12, 0, 0.01f, "" },
        { "wheelFilter",     "Mod Wheel > Filter (oct)", Kind::Float, 0, 3, 0, 0.01f, "" },
        { "bendRange",       "Pitch Bend Range (st)", Kind::Float, 0, 12, 0, 0.01f, "" },
        { "outOfRange",      "Out-of-range Notes", Kind::Choice, 0, 1, 0, 1, "Ignore|Fold octaves" },
        // ---- SERVICE trimmers (defaults = nominal values of the service manual) ----
        { "svPolyA",         "Poly Freq (R2001) Hz", Kind::Float, 430, 450, 440, 0.01f, "" },
        { "svHiEnd",         "Hi End (R2057) V",  Kind::Float, 2.45f, 2.7f, 31.0f / 12.0f, 0.0005f, "" },
        { "svLowEnd",        "Low End (R2051) V", Kind::Float, -0.1f, 0.1f, 0, 0.0005f, "" },
        { "svTs1Ref",        "TS1 Freq (R1001) Hz", Kind::Float, 42.3f, 45.0f, 43.6535f, 0.001f, "" },
        { "svTs2Ref",        "TS2 Freq (R1026) Hz", Kind::Float, 84.7f, 89.9f, 87.3071f, 0.001f, "" },
        { "svTs1Scale",      "TS1 Scale (R1008)", Kind::Float, 0.97f, 1.03f, 1, 0.0005f, "" },
        { "svTs2Scale",      "TS2 Scale (R1037)", Kind::Float, 0.97f, 1.03f, 1, 0.0005f, "" },
        { "svTs1Hi",         "TS1 Hi Freq (R1009) cents", Kind::Float, -50, 50, 0, 0.1f, "" },
        { "svTs2Hi",         "TS2 Hi Freq (R1038) cents", Kind::Float, -50, 50, 0, 0.1f, "" },
        { "svDuty",          "Square Duty (R1016)", Kind::Float, 0.4f, 0.6f, 0.5f, 0.001f, "" },
        { "svCentre",        "Filter Cutoff (R1110) Hz", Kind::Float, 600, 720, 660, 0.1f, "" },
        { "svFScale",        "Filter Scale (R1113)", Kind::Float, 0.9f, 1.1f, 1, 0.001f, "" },
        { "svKmax",          "Emphasis (R1093)",  Kind::Float, 5, 8, 6.25f, 0.01f, "" },
        { "svVcaBal",        "VCA Balance (R1094)", Kind::Float, -0.05f, 0.05f, 0, 0.0005f, "" },
    };
    return v;
}
inline bool isService (const char* id) { return std::strncmp (id, "sv", 2) == 0 && id[2] >= 'A' && id[2] <= 'Z'; }
} // namespace pid

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : pid::all())
    {
        const juce::ParameterID id { s.id, 1 };
        switch (s.kind)
        {
            case pid::Kind::Float:
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, s.name, juce::NormalisableRange<float> (s.lo, s.hi, s.step), s.def));
                break;
            case pid::Kind::Choice:
            {
                juce::StringArray c = juce::StringArray::fromTokens (s.choices, "|", "");
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, s.name, c, (int) s.def));
                break;
            }
            case pid::Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, s.name, s.def > 0.5f));
                break;
        }
    }
    return layout;
}
