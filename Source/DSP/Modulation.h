#pragma once
#include "Common.h"

namespace mg
{
// Contour generator: 6.8 uF capacitor charged towards 12 V and stopped at 6 V (rise), discharged
// exponentially towards 0 V (fall). Output 0..6 V. Re-trigger resumes from the current level.
class Contour
{
public:
    static constexpr float kC = 6.8e-6f;
    void reset() { v = 0.0f; phase = Idle; prevTrig = false; }
    // Rise: time to reach 6 V (0.693 R C), 4 ms .. 4.7 s. Fall: 10 ms .. 15 s (~2.2 tau).
    static float riseSeconds (float pot) { return 0.693f * (849.0f + 1.0e6f * audioTaper (pot)) * kC; }
    static float fallSeconds (float pot) { return 2.2f * (668.0f + 1.0e6f * audioTaper (pot)) * kC; }
    void setTimes (float risePot, float fallPot, float sampleRate)
    {
        tauR = riseSeconds (risePot) / 0.693f;
        tauF = fallSeconds (fallPot) / 2.2f;
        aR = std::exp (-1.0f / (tauR * sampleRate));
        aF = std::exp (-1.0f / (tauF * sampleRate));
    }
    float tick (bool trig, bool sustainIn)
    {
        if (trig && ! prevTrig) phase = Rising;
        prevTrig = trig;
        switch (phase)
        {
            case Rising:
                v = 12.0f - (12.0f - v) * aR;
                if (v >= 6.0f) { v = 6.0f; phase = (sustainIn && trig) ? Holding : Falling; }
                break;
            case Holding:
                if (! trig || ! sustainIn) phase = Falling;
                break;
            case Falling:
                v *= aF;
                if (v < 1.0e-5f) { v = 0.0f; phase = Idle; }
                break;
            default: break;
        }
        return v;
    }
    float volts() const { return v; }
private:
    enum Phase { Idle, Rising, Holding, Falling };
    float v = 0.0f, tauR = 1, tauF = 1, aR = 0, aF = 0; Phase phase = Idle; bool prevTrig = false;
};

// LFO 0.3..31 Hz. u = unipolar modulation 0..1 (rises above the played note), squareHigh = LED/trigger.
class Lfo
{
public:
    void prepare (float sampleRate, uint32_t seed = 0xBEEF1u) { fs = sampleRate; rng.seed (seed); reset(); }
    void reset() { ph = 0; u = 0; sq = true; held = 0.5f; lp = 0; }
    static float rateHz (float pos01) { return 0.3f * std::pow (31.0f / 0.3f, clampf (pos01, 0.0f, 1.0f)); } // H6
    void advance (float rate01, int wave, int samples)
    {
        ph += rateHz (rate01) * (float) samples / fs;
        const bool wrapped = ph >= 1.0f;
        if (wrapped) ph -= 1.0f;
        // pink-ish noise low-passed at 154 Hz (47 kohm / 0.022 uF)
        const float a = std::exp (-kTwoPi * 154.0f * (float) samples / fs);
        lp = a * lp + (1.0f - a) * rng.bi() * std::sqrt (1.0f / (1.0f - a * a)) * 0.35f * 1.0f;
        const bool newSq = ph < 0.5f;
        if (newSq != sq || wrapped) held = clampf (0.5f + lp * 1.2f, 0.0f, 1.0f); // H5: S&H on each edge
        sq = newSq;
        switch (wave)
        {
            case 0: u = ph < 0.5f ? 2.0f * ph : 2.0f - 2.0f * ph; break; // triangle 0..1
            case 1: u = sq ? 0.0f : 1.0f; break;                           // LED on = played note
            default: u = held; break;
        }
    }
    float value() const { return u; }
    bool squareHigh() const { return sq; }
private:
    float fs = 48000, ph = 0, u = 0, held = 0.5f, lp = 0; bool sq = true; Rng rng;
};
} // namespace mg
