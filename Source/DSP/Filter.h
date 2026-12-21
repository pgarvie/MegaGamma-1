#pragma once
#include "Common.h"
#include <vector>

namespace mg
{
// 4-pole (24 dB/oct) Moog-style ladder, zero-delay-feedback (TPT) with output feedback k
// (Peak Emphasis = positive feedback: passband gain ~ 1/(1+k), self-oscillation at k = 4).
// A tanh limits the feedback path so oscillation is bounded and stable.
class Ladder
{
public:
    void reset() { for (float& v : s) v = 0.0f; }
    void setCoeffs (float cutoffHz, float k_, float sampleRate)
    {
        cutoffHz = clampf (cutoffHz, 5.0f, 0.45f * sampleRate);
        const float g = std::tan (kPi * cutoffHz / sampleRate);
        G = g / (1.0f + g);
        k = k_;
        G2 = G * G; G3 = G2 * G; G4 = G2 * G2;
        oneMinusG = 1.0f - G;
    }
    float process (float x)
    {
        const float S = G3 * oneMinusG * s[0] + G2 * oneMinusG * s[1] + G * oneMinusG * s[2] + oneMinusG * s[3];
        float u = (x - k * S) / (1.0f + k * G4);
        u = std::tanh (u);
        float in = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (in - s[i]) * G;
            const float y = v + s[i];
            s[i] = flushDenormal (y + v);
            in = y;
        }
        return in;
    }
private:
    float s[4] = {};
    float G = 0.1f, G2 = 0, G3 = 0, G4 = 0, oneMinusG = 0.9f, k = 0;
};

// 2x decimator: half-band low-pass (same Kaiser design) then keep every second sample.
class Decimator2x
{
public:
    Decimator2x() { design(); reset(); }
    void reset() { buf.assign (kN, 0.0f); pos = 0; }
    float push2 (float a, float b)
    {
        pos = (pos + 1) % kN; buf[(size_t) pos] = a;
        pos = (pos + 1) % kN; buf[(size_t) pos] = b;
        float acc = 0.0f;
        for (int n = 0; n < kN; ++n) acc += h[n] * buf[(size_t) ((pos - n + kN * 2) % kN)];
        return acc;
    }
private:
    static constexpr int kN = 127;
    float h[kN] = {};
    std::vector<float> buf; int pos = 0;
    static double bessel0 (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    void design()
    {
        const double beta = 9.0; const int M = kN - 1; double sum = 0;
        for (int n = 0; n < kN; ++n)
        {
            const double m = n - M / 2.0;
            const double sinc = m == 0 ? 0.5 : std::sin (3.14159265358979 * 0.5 * m) / (3.14159265358979 * m);
            const double r = 2.0 * n / M - 1.0;
            h[n] = (float) (sinc * bessel0 (beta * std::sqrt (1 - r * r)) / bessel0 (beta)); sum += h[n];
        }
        for (int n = 0; n < kN; ++n) h[n] = (float) (h[n] / sum);
    }
};

// 2x oversampler: Kaiser-windowed half-band FIR (47 taps).
class Oversampler2x
{
public:
    Oversampler2x() { design(); reset(); }
    void reset() { upBuf.assign (kN, 0.0f); dnBuf.assign (kN, 0.0f); pos = 0; }
    template <class F>
    float process (float x, F&& fn)
    {
        // upsample: two output samples per input
        const float y0 = fn (up (x * 2.0f));
        const float y1 = fn (up (0.0f));
        // downsample: filter both, keep one
        push (dnBuf, dnPos, y0);
        push (dnBuf, dnPos, y1);
        return conv (dnBuf, dnPos);
    }
private:
    static constexpr int kN = 47;
    float h[kN] = {};
    std::vector<float> upBuf, dnBuf; int pos = 0, dnPos = 0;
    static double bessel0 (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    void design()
    {
        const double beta = 8.0; const int M = kN - 1;
        double sum = 0;
        for (int n = 0; n < kN; ++n)
        {
            const double m = n - M / 2.0;
            const double sinc = m == 0 ? 0.5 : std::sin (3.14159265358979 * 0.5 * m) / (3.14159265358979 * m);
            const double r = 2.0 * n / M - 1.0;
            const double win = bessel0 (beta * std::sqrt (1 - r * r)) / bessel0 (beta);
            h[n] = (float) (sinc * win); sum += h[n];
        }
        for (int n = 0; n < kN; ++n) h[n] = (float) (h[n] / sum);
    }
    float up (float x) { push (upBuf, pos, x); return conv (upBuf, pos); }
    static void push (std::vector<float>& b, int& p, float v) { p = (p + 1) % kN; b[(size_t) p] = v; }
    float conv (const std::vector<float>& b, int p) const
    {
        float acc = 0.0f;
        for (int n = 0; n < kN; ++n) acc += h[n] * b[(size_t) ((p - n + kN * 2) % kN)];
        return acc;
    }
};
} // namespace mg
