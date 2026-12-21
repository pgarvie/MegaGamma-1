#pragma once
#include "Common.h"

namespace mg
{
// Tone Source 1 + Tone Source 2 + Bell Tone, with hard sync (TS1 reset also resets TS2) and
// polyBLEP on every edge, including the sync resets. All waves are bipolar (-1..+1).
//   TS1: falling saw (12 V -> 0 V) or square (duty from the service trimmer)
//   TS2: falling saw or 10 % pulse (high while the ramp is below 1.2 V of 12 V)
//   Bell Tone: XOR of TS1 square and TS2 pulse (product of the two +-1 signals)
class ToneSources
{
public:
    struct Out { float ts1Saw, ts1Sq, ts2Saw, ts2Pulse, bell; };

    void reset() { p1 = p2 = 0.0f; for (auto& c : ch) c.reset(); ch[1].reset (1.0f); ch[3].reset (-1.0f); ch[4].reset (-1.0f); }
    void setDuty (float d1) { duty1 = clampf (d1, 0.05f, 0.95f); }

    // inc1/inc2: cycles per sample (must be < 0.5).
    Out tick (float inc1, float inc2, bool sync)
    {
        struct Ev { float t; int w; float delta; };
        Ev ev[10]; int ne = 0;
        auto add = [&] (float t, int w, float d) { if (ne < 10) ev[ne++] = { t, w, d }; };

        const bool a0 = p1 < duty1;                 // TS1 square state at sample start
        float tReset = -1.0f;
        float p1n = p1 + inc1;
        if (p1 < duty1 && p1n >= duty1) add ((duty1 - p1) / inc1, 1, -2.0f);
        if (p1n >= 1.0f)
        {
            const float t = (1.0f - p1) / inc1;
            add (t, 0, 2.0f);
            add (t, 1, 2.0f);
            tReset = t;
            p1n -= 1.0f;
        }
        p1 = p1n;

        const bool b0 = p2 >= th2;                  // TS2 pulse state at sample start
        if (sync && tReset >= 0.0f)
        {
            runSeg (p2, 0.0f, tReset, inc2, add);
            if (p2 > 1.0e-6f) add (tReset, 2, 2.0f * p2);       // saw jumps back to 1
            if (p2 >= th2) add (tReset, 3, -2.0f);               // pulse falls
            p2 = 0.0f;
            runSeg (p2, tReset, 1.0f, inc2, add);
        }
        else
            runSeg (p2, 0.0f, 1.0f, inc2, add);

        // sort by time
        for (int i = 1; i < ne; ++i)
            for (int j = i; j > 0 && ev[j].t < ev[j - 1].t; --j) std::swap (ev[j], ev[j - 1]);

        float before[5] = {}, after[5] = {};
        float a = a0 ? 1.0f : -1.0f, b = b0 ? 1.0f : -1.0f;
        for (int i = 0; i < ne; ++i)
        {
            const float d = 1.0f - ev[i].t;
            BlepChannel::addEdge (before[ev[i].w], after[ev[i].w], ev[i].delta, d);
            if (ev[i].w == 1) { BlepChannel::addEdge (before[4], after[4], ev[i].delta * b, d); a += ev[i].delta; }
            else if (ev[i].w == 3) { BlepChannel::addEdge (before[4], after[4], ev[i].delta * a, d); b += ev[i].delta; }
        }
        const float sq = p1 < duty1 ? 1.0f : -1.0f;
        const float pu = p2 >= th2 ? 1.0f : -1.0f;
        const float raw[5] = { 1.0f - 2.0f * p1, sq, 1.0f - 2.0f * p2, pu, sq * pu };
        float y[5];
        for (int i = 0; i < 5; ++i) y[i] = ch[i].tick (raw[i], before[i], after[i]);
        return { y[0], y[1], y[2], y[3], y[4] };
    }

private:
    template <class F>
    void runSeg (float& p, float t0, float t1, float inc, F&& add)
    {
        float t = t0;
        for (int guard = 0; guard < 4; ++guard)
        {
            const float pEnd = p + inc * (t1 - t);
            if (p < th2 && pEnd >= th2) add (t + (th2 - p) / inc, 3, 2.0f);
            if (pEnd >= 1.0f)
            {
                const float te = t + (1.0f - p) / inc;
                add (te, 2, 2.0f);
                add (te, 3, -2.0f);
                p = 0.0f; t = te;
                continue;
            }
            p = pEnd;
            return;
        }
    }
    static constexpr float th2 = 0.9f; // 10 % pulse
    float p1 = 0.0f, p2 = 0.0f, duty1 = 0.5f;
    BlepChannel ch[5];
};

// 32 free-running 50 % squares (one per key), keyed by the keyboard through a short ramp.
class PolyBank
{
public:
    void reset() { for (int k = 0; k < kNumKeys; ++k) { ph[k] = 0.0f; gate[k] = 0.0f; bl[k].reset (1.0f); } }
    // f0: frequency of key 0 (Hz), ratio is equal temperament (hypothesis H9).
    void setBase (float f0Hz, float sampleRate)
    {
        for (int k = 0; k < kNumKeys; ++k)
            inc[k] = clampf (f0Hz * std::exp2 ((float) k / 12.0f) / sampleRate, 1.0e-6f, 0.45f);
        rampCoef = 1.0f - std::exp (-1.0f / (0.0003f * sampleRate));
    }
    float frequency (int key, float sampleRate) const { return inc[key] * sampleRate; }
    float tick (const bool* keysDown)
    {
        float sum = 0.0f;
        for (int k = 0; k < kNumKeys; ++k)
        {
            gate[k] += ((keysDown[k] ? 1.0f : 0.0f) - gate[k]) * rampCoef;
            float p = ph[k] + inc[k];
            float before = 0.0f, after = 0.0f;
            if (ph[k] < 0.5f && p >= 0.5f) BlepChannel::addEdge (before, after, -2.0f, 1.0f - (0.5f - ph[k]) / inc[k]);
            if (p >= 1.0f) { BlepChannel::addEdge (before, after, 2.0f, 1.0f - (1.0f - ph[k]) / inc[k]); p -= 1.0f; }
            ph[k] = p;
            const float y = bl[k].tick (p < 0.5f ? 1.0f : -1.0f, before, after);
            if (gate[k] > 1.0e-4f || keysDown[k]) sum += gate[k] * y;
        }
        return sum;
    }
private:
    float ph[kNumKeys] = {}, inc[kNumKeys] = {}, gate[kNumKeys] = {}, rampCoef = 0.1f;
    BlepChannel bl[kNumKeys];
};

// White noise (digital) shaped to pink (-3 dB/oct) by a bank of one-pole low-passes
// spaced by octaves with weights proportional to sqrt(fc).
class PinkNoise
{
public:
    void prepare (float sampleRate, uint32_t seed = 0xC0FFEEu)
    {
        rng.seed (seed);
        n = 0;
        for (float fc = 8.0f; fc < 0.42f * sampleRate && n < kMax; fc *= 2.0f)
        {
            a[n] = std::exp (-kTwoPi * fc / sampleRate);
            w[n] = 1.0f / std::sqrt (fc);
            z[n] = 0.0f;
            ++n;
        }
        // normalise so the output RMS equals that of a +-1 saw (0.577)
        norm = 1.0f; double acc = 0.0; const int N = 200000;
        for (int i = 0; i < N; ++i) { const float v = raw(); acc += (double) v * v; }
        norm = 0.577f / std::sqrt ((float) (acc / N));
        for (int i = 0; i < n; ++i) z[i] = 0.0f;
    }
    float tick() { return raw() * norm; }
    float white() { return rng.bi(); }
private:
    float raw()
    {
        float s = 0.0f;   // independent white source per pole: powers add, giving PSD ~ 1/f
        for (int i = 0; i < n; ++i) { z[i] = a[i] * z[i] + (1.0f - a[i]) * rng.bi(); s += w[i] * z[i]; }
        return s;
    }
    static constexpr int kMax = 20;
    float a[kMax] = {}, w[kMax] = {}, z[kMax] = {}, norm = 1.0f; int n = 0;
    Rng rng;
};
} // namespace mg
