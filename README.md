# MegaGamma-1 — version 1.0.0

A monophonic analog-style synthesizer plugin (VST3 / Standalone, JUCE 8 + CMake) by PLEXIS Labs,
inspired by a 1983 32-key portable synthesizer. Circuit-faithful modelling; where the original
specifications and the service-manual circuit disagree, the circuit wins.

## Build
- Windows (CI): see `.github/workflows/build.yml` — DSP tests run first (`-DMG1_TESTS_ONLY=ON`), then
  `cmake -S . -B build -A x64` and `cmake --build build --config Release --target MegaGamma1_VST3`.
- Local DSP tests: `g++ -std=c++20 -O2 -ISource/DSP Tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests` (70 checks; also clean under ASan/UBSan).
- Tools: `-DMG1_BUILD_TOOLS=ON` adds `mg1_screenshot` (offscreen UI PNG) and `mg1_smoke` (all presets finite/audible/bounded, state round trip).

## Instrument
- Keyboard F2–C5 (32 keys, MIDI 41–72), high-note priority, glide. Notes outside the range are ignored (option: fold octaves).
- Tone Sources 1/2 (saw/square, pulse, sync, detune, octave), Bell, 32-note polyphonic-tuned bank, pink noise, mixer.
- 4-pole ladder filter (cutoff, peak emphasis up to self-oscillation, keyboard tracking Out/½/Full, contour and LFO amounts).
- Contour generator (rise/fall, sustain, auto/keyed/continuous VCA), LFO 0.3–31 Hz (triangle/square/random), auto trigger.
- Quality: PolyBLEP oscillators, 2x oversampled sources+filter, stable self-oscillation.

## Panels
- **PRESETS** bar at the top: Factory (Init + 21 patches from the manual's patch diagrams) and User presets (`*.mg1preset`, in your user application-data folder under PLEXIS Labs/MegaGamma-1/Presets).
- **OPTIONS** (all neutral by default): Age/Drift (1981–2045 scale → 1981–2026 slider, default 1983), Master Tune, velocity, mod wheel (pitch/filter), pitch-bend range (0 = off), out-of-range notes.
- **SERVICE**: 14 trimmer pots at nominal values + "Reset to nominal".

## Notes / known caveats
- Factory preset transcription is approximate (about ±1 graduation, switch positions inferred): verify by ear.
- Hi End trimmer defaults to exactly 31/12 V (2.5833 V) instead of the manual's 2.580 V (≈4 cents at C5).
- Modelling hypotheses H1–H10 are listed in the specification document.
- Never abbreviate the product name in the UI; original-instrument references belong in documentation only.
