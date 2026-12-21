#pragma once
// MegaGamma-1 (PLEXIS Labs) - DSP core. No JUCE dependency, standard C++ only.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mg
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

// Control-rate chunk (samples) for pitch, LFO, filter coefficients.
constexpr int kChunk = 16;

// Keyboard: 32 keys F2..C5 = MIDI 41..72, 1 V/octave, 0 V at F2.
constexpr int kLowNote  = 41;
constexpr int kHighNote = 72;
constexpr int kNumKeys  = 32;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float flushDenormal (float x) { return std::fabs (x) < 1.0e-20f ? 0.0f : x; }

struct Rng
{
    uint32_t s = 0x12345678u;
    void seed (uint32_t v) { s = v ? v : 0x9E3779B9u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); } // [0,1)
    float bi() { return uni() * 2.0f - 1.0f; }
};

// Audio-taper potentiometer (about 10 % of the resistance at mid-travel). x in 0..1.
inline float audioTaper (float x)
{
    x = clampf (x, 0.0f, 1.0f);
    return x <= 0.5f ? 0.2f * x : 0.1f + 1.8f * (x - 0.5f);
}

// One-sample-delayed polyBLEP residual accumulator. Each channel feeds its raw (naive) sample
// plus the corrections computed from the edges that occurred during the sample.
struct BlepChannel
{
    float prevRaw = 0.0f, prevAfter = 0.0f;
    // Edge of height 'delta' occurring 'd' samples before the current sample instant (0..1).
    static void addEdge (float& before, float& after, float delta, float d)
    {
        before += 0.5f * delta * d * d;
        after  += 0.5f * delta * (2.0f * d - d * d - 1.0f);
    }
    float tick (float raw, float before, float after)
    {
        const float y = prevRaw + prevAfter + before;
        prevRaw = raw;
        prevAfter = after;
        return y;
    }
    void reset (float v = 0.0f) { prevRaw = v; prevAfter = 0.0f; }
};
} // namespace mg
