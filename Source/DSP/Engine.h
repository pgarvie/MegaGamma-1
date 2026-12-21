#pragma once
#include "Common.h"
#include "Params.h"
#include "Keyboard.h"
#include "Sources.h"
#include "Filter.h"
#include "Modulation.h"

namespace mg
{
// Monophonic engine: 32-key keyboard (high-note priority, glide with track-and-hold),
// TS1/TS2 (+Bell, sync), 32-square poly bank, pink noise -> mixer -> 4-pole ladder -> VCA.
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        kb.reset(); tones.reset(); poly.reset(); noise.prepare (2.0f * fs); lfo.prepare (fs);
        contour.reset(); ladder.reset(); dec.reset();
        vGlide = 0.0f; gateHold = 0; keyTrigPrev = false;
        vcaGain = 0.0f; dcZ = dcIn = 0.0f; outHp = outHpIn = 0.0f;
        bend = 0.0f; wheel = 0.0f; chunkPhase = 0;
        dcCoef = std::exp (-kTwoPi * 5.0f / (2.0f * fs));
        gainCoef = 1.0f - std::exp (-1.0f / (0.001f * fs));
        for (int i = 0; i < 4; ++i) { driftState[i] = 0; driftRng[i].seed (0x1234u + (uint32_t) i * 977u); driftFixed[i] = driftRng[i].bi(); }
        control (true);
    }

    void setParams (const Params& p) { P = p; tones.setDuty (p.service.squareDuty); }
    void noteOn (int note, int velocity) { kb.noteOn (note, (float) velocity / 127.0f); }
    void noteOff (int note) { kb.noteOff (note); }
    void allNotesOff() { for (int n = kLowNote; n <= kHighNote; ++n) kb.noteOff (n); }
    void setPitchBend (float b) { bend = clampf (b, -1.0f, 1.0f); }
    void setModWheel (float w) { wheel = clampf (w, 0.0f, 1.0f); }

    bool lfoLed() const { return lfo.squareHigh(); }
    float contourVolts() const { return contour.volts(); }
    float currentVoltage() const { return vGlide; }
    float filterCutoffHz() const { return fcHz; }
    float polyFrequency (int key) const { return poly.frequency (key, 2.0f * fs); }
    float ts1Frequency() const { return inc1 * 2.0f * fs; }
    float ts2Frequency() const { return inc2 * 2.0f * fs; }

    void process (float* out, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (chunkPhase == 0) control (false);
            chunkPhase = (chunkPhase + 1) % kChunk;
            out[i] = tickSample();
        }
    }

    // --- helpers exposed for tests ---
    static float keyVoltage (int note, const Service& s)
    {
        return s.lowEnd + (s.hiEnd - s.lowEnd) * (float) (note - kLowNote) / (float) (kNumKeys - 1);
    }

private:
    void control (bool first)
    {
        const Service& sv = P.service;
        // ---- trigger ----
        const bool anyKey = kb.anyHeld();
        if (anyKey) gateHold = (int) (0.05f * fs); else if (gateHold > 0) gateHold -= kChunk;
        const bool keyTrig = anyKey || gateHold > 0;
        trig = P.autoTrigger ? lfo.squareHigh() : keyTrig;

        // ---- keyboard voltage + glide (RC on the pitch voltage, track-and-hold) ----
        const float vTarget = keyVoltage (kLowNote + kb.priorityKey(), sv);
        const float t90 = 0.005f + (2.3f - 0.005f) * audioTaper (P.glide);
        const float tau = t90 / 2.302585f;
        if (first) vGlide = vTarget;
        else vGlide += (vTarget - vGlide) * (1.0f - std::exp (-(float) kChunk / (tau * fs)));

        // ---- LFO ----
        lfo.advance (P.lfoRate, P.lfoWave, kChunk);
        const float u = lfo.value();

        // ---- age / drift (new unit = 1981, 2026 = fully aged) ----
        const float age = clampf ((P.ageYear - 1981.0f) / 45.0f, 0.0f, 1.0f);
        for (int i = 0; i < 4; ++i)
            driftState[i] += (driftRng[i].bi() * 0.02f - driftState[i] * 0.0004f) * 1.0f * ((float) kChunk / 48000.0f) * 20.0f;
        auto drift = [&] (int i, float maxCents) { return age * maxCents * (0.6f * driftFixed[i] + 0.4f * clampf (driftState[i], -1.0f, 1.0f)) / 1200.0f; };

        // ---- oscillator pitch (octaves relative to reference) ----
        const float bendOct = bend * P.bendRangeSt / 12.0f;
        const float masterOct = P.masterTuneCents / 1200.0f;
        const float modSt = P.tsMod * 18.0f * u + (P.modWheelPitchSt * wheel) * u;
        const float tuneOct = P.tsTune * 3.0f / 12.0f;
        const float common = bendOct + masterOct + tuneOct + modSt / 12.0f;
        auto hf = [&] (float cents) { return (cents / 1200.0f) * std::max (0.0f, vGlide) / 4.0f; };
        const float oct1 = (float) (0 - P.ts1Oct) + 2.0f;   // idx 0,1,2 -> 0,-1,-2 ; ref is octave -2
        const float oct2 = (float) (1 - P.ts2Oct) + 1.0f;   // idx 0,1,2 -> +1,0,-1 ; ref is octave -1
        const float detRange = P.sync ? 12.0f : 7.0f;
        const float f1 = sv.ts1Ref * std::exp2 (oct1 + sv.ts1Scale * vGlide + hf (sv.ts1HiFreq) + common + drift (0, 10.0f));
        const float f2 = sv.ts2Ref * std::exp2 (oct2 + sv.ts2Scale * vGlide + hf (sv.ts2HiFreq) + common + P.detune * detRange / 12.0f + drift (1, 10.0f));
        inc1 = clampf (f1 / (2.0f * fs), 1.0e-6f, 0.45f);   // sources run at 2x the host rate
        inc2 = clampf (f2 / (2.0f * fs), 1.0e-6f, 0.45f);

        // ---- poly bank (not affected by glide / tone-source tuning / LFO) ----
        const float polyOct = P.polyTune * 2.5f / 12.0f + bendOct + masterOct + drift (2, 8.0f);
        poly.setBase (sv.polyA / 440.0f * 87.30706f * std::exp2 (polyOct), 2.0f * fs);
        for (int k = 0; k < kNumKeys; ++k) keysDown[k] = kb.isHeld (k);

        // ---- contour ----
        contour.setTimes (P.rise, P.fall, fs);

        // ---- mixer gains (H7) ----
        auto dB = [] (float d) { return std::pow (10.0f, d / 20.0f); };
        gTone1 = P.mixTone1 * (P.ts1Wave == 0 ? 1.0f : dB (5.0f));
        gTone2 = P.mixTone2 * (P.ts2Wave == 0 ? 1.0f : dB (-3.0f));
        gNoise = P.mixNoise; gBell = P.mixBell * dB (10.0f); gPoly = P.mixPoly;

        // ---- filter ----
        const float cv = (P.cutoff - 0.5f) * 11.0f
                       + (P.tracking == 0 ? 0.0f : (P.tracking == 1 ? 0.5f : 1.0f)) * sv.filterScale * (vGlide - 11.0f / 12.0f)
                       + P.contouredCutoff * 7.0f * (contour.volts() / 6.0f)
                       + (P.filterMod * 5.0f + P.modWheelFilterOct * wheel) * u
                       + drift (3, 120.0f);
        fcHz = clampf (sv.filterCentreHz * std::exp2 (cv), 14.0f, 0.45f * 2.0f * fs);
        fcHz = std::min (fcHz, 40000.0f);
        kFb = sv.emphasisKmax * audioTaper (P.peakEmph);
        ladder.setCoeffs (fcHz, kFb, 2.0f * fs);

        // ---- VCA target ----
        const float cn = contour.volts() / 6.0f;
        float tgt = 1.0f;
        if (P.vcaMode == 0) tgt = cn;
        else if (P.vcaMode == 1) tgt = trig ? 1.0f : 0.0f;
        vcaTarget = tgt;
        const float velG = 1.0f - P.velocityAmount * (1.0f - kb.velocity());
        velGain = velG;
        masterGain = 2.0f * P.masterVolume * P.masterVolume;
    }

    // One host-rate sample = two sub-samples at 2x: sources, mixer and ladder all run oversampled
    // (so polyBLEP aliasing and the tanh non-linearity are both handled), then one half-band decimation.
    float tickSample()
    {
        contour.tick (trig, P.sustainIn);          // per host sample: accurate fast rises
        if (P.vcaMode == 0) vcaTarget = contour.volts() / 6.0f;

        float sub[2];
        for (int j = 0; j < 2; ++j)
        {
            const ToneSources::Out t = tones.tick (inc1, inc2, P.sync);
            const float w1 = P.ts1Wave == 0 ? t.ts1Saw : t.ts1Sq;
            const float w2 = P.ts2Wave == 0 ? t.ts2Saw : t.ts2Pulse;
            float mix = gTone1 * w1 + gTone2 * w2 + gBell * t.bell + gNoise * noise.tick();
            mix += gPoly * poly.tick (keysDown);
            mix *= 0.25f;
            const float hp = mix - dcIn + dcCoef * dcZ; dcIn = mix; dcZ = hp;   // AC coupling
            sub[j] = ladder.process (hp + 1.0e-6f * noise.white());              // tiny seed lets self-oscillation start
        }
        const float y = dec.push2 (sub[0], sub[1]);
        vcaGain += (vcaTarget - vcaGain) * gainCoef;
        const float o = (y + P.service.vcaBalance) * vcaGain * velGain * masterGain * 1.5f;
        const float ohp = o - outHpIn + 0.9993f * outHp; outHpIn = o; outHp = ohp;
        const float a = std::fabs (ohp);
        return a < 0.9f ? ohp : (ohp < 0 ? -1.0f : 1.0f) * (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f));
    }

    float fs = 48000.0f;
    Params P;
    Keyboard kb; ToneSources tones; PolyBank poly; PinkNoise noise; Lfo lfo; Contour contour;
    Ladder ladder; Decimator2x dec;
    bool keysDown[kNumKeys] = {};
    float vGlide = 0, inc1 = 0.001f, inc2 = 0.001f, fcHz = 660, kFb = 0;
    float gTone1 = 0, gTone2 = 0, gNoise = 0, gBell = 0, gPoly = 0;
    float vcaTarget = 0, vcaGain = 0, velGain = 1, masterGain = 1, gainCoef = 0.02f;
    float dcZ = 0, dcIn = 0, dcCoef = 0.999f, outHp = 0, outHpIn = 0;
    float bend = 0, wheel = 0;
    int gateHold = 0, chunkPhase = 0; bool keyTrigPrev = false, trig = false;
    float driftState[4] = {}, driftFixed[4] = {}; Rng driftRng[4];
};
} // namespace mg
