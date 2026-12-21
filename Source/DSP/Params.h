#pragma once
#include "Common.h"

namespace mg
{
// Service-panel trimmers. Defaults = nominal values from the service manual.
struct Service
{
    float polyA          = 440.0f;          // Poly Freq (R2001): high A of the polyphonic bank, Hz
    float hiEnd          = 31.0f / 12.0f;   // Hi End (R2057): keyboard voltage at C5 (manual: 2.580 V +-)
    float lowEnd         = 0.0f;            // Low End (R2051): keyboard voltage at F2
    float ts1Ref         = 43.6535f;        // TS1 Freq (R1001): Hz at F2, octave -2
    float ts2Ref         = 87.3071f;        // TS2 Freq (R1026): Hz at F2, octave -1
    float ts1Scale       = 1.0f;            // R1008: volts-per-octave scale
    float ts2Scale       = 1.0f;            // R1037
    float ts1HiFreq      = 0.0f;            // R1009: cents of error at +4 octaves above reference
    float ts2HiFreq      = 0.0f;            // R1038
    float squareDuty     = 0.5f;            // R1016: TS1 square duty cycle
    float filterCentreHz = 660.0f;          // R1110: filter centre frequency
    float filterScale    = 1.0f;            // R1113: filter keyboard-tracking scale
    float emphasisKmax   = 6.25f;           // R1093: feedback at full Peak Emph (oscillates from 8/10)
    float vcaBalance     = 0.0f;            // R1094: VCA control feedthrough / DC offset
};

// All panel + off-panel controls. Normalised 0..1 unless noted.
struct Params
{
    float masterVolume = 0.75f;
    // Keyboard
    float glide      = 0.0f;   // pot position 0..1 (audio taper): t90 5 ms .. 2.3 s
    float tsTune     = 0.0f;   // -1..1 -> +-3 semitones
    float polyTune   = 0.0f;   // -1..1 -> +-2.5 semitones
    // Tone sources
    int   ts1Oct     = 0;      // index 0..2 -> octave 0, -1, -2
    int   ts1Wave    = 0;      // 0 saw, 1 square
    int   ts2Oct     = 1;      // index 0..2 -> +1, 0, -1
    int   ts2Wave    = 0;      // 0 saw, 1 pulse 10 %
    float detune     = 0.0f;   // -1..1 : +-7 st (sync off) / +-12 st (sync on)
    bool  sync       = false;
    // Mixer 0..1 (panel 0..10)
    float mixTone1 = 0.0f, mixTone2 = 0.0f, mixNoise = 0.0f, mixBell = 0.0f, mixPoly = 0.0f;
    // Filter
    float cutoff     = 0.5f;   // 0..1, 0.5 = centre (660 Hz), +-5.5 octaves
    int   tracking   = 0;      // 0 Out, 1 Half, 2 Full
    float contouredCutoff = 0.0f; // 0..1 -> 0..7 octaves at 6 V contour
    float peakEmph   = 0.0f;   // 0..1 (audio taper)
    float filterMod  = 0.0f;   // 0..1 -> 0..5 octaves
    // Contour / VCA
    float rise       = 0.1f;   // audio taper
    float fall       = 0.3f;   // audio taper
    bool  sustainIn  = true;   // Sustain In / Out
    int   vcaMode    = 1;      // 0 Contoured, 1 Keyed, 2 Continuous
    // Modulation
    float lfoRate    = 0.4f;   // 0..1 (panel 1..5)
    int   lfoWave    = 0;      // 0 triangle, 1 square, 2 random
    float tsMod      = 0.0f;   // 0..1 -> 0..18 semitones
    bool  autoTrigger = false;
    // Off-faceplate options (all neutral by default except the age slider)
    float ageYear    = 1983.0f; // 1981..2026 : unit age (1981 = new)
    float masterTuneCents = 0.0f;
    float velocityAmount  = 0.0f;  // 0 = no velocity (original)
    float modWheelPitchSt = 0.0f;  // semitones added at full wheel
    float modWheelFilterOct = 0.0f;
    float bendRangeSt     = 0.0f;  // 0 = pitch bend off (original has none)
    Service service;
};
} // namespace mg
