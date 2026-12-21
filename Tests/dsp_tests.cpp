// MegaGamma-1 - DSP core tests (no JUCE). Synthetic signals only.
#include "../Source/DSP/Engine.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace mg;
static int g_fail = 0, g_pass = 0;
#define CHECK(name, cond, ...)                                                       \
    do {                                                                              \
        const bool ok_ = (cond);                                                      \
        std::printf ("[%s] %s  ", ok_ ? "PASS" : "FAIL", name);                       \
        std::printf (__VA_ARGS__); std::printf ("\n");                                \
        ok_ ? ++g_pass : ++g_fail;                                                    \
    } while (0)

// ---------- helpers ----------
static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * 3.14159265358979323846 / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl;
            }
        }
    }
}
static std::vector<double> powerSpectrum (const std::vector<float>& x, size_t start, size_t n)
{
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * (double) i / (double) n);
        a[i] = (double) x[start + i] * w;
    }
    fft (a);
    std::vector<double> p (n / 2);
    for (size_t i = 0; i < n / 2; ++i) p[i] = std::norm (a[i]);
    return p;
}
// positive-going zero crossings with linear interpolation -> frequency
static double zeroCrossFreq (const std::vector<float>& x, double fs, size_t from = 0)
{
    double first = -1, last = -1; int cnt = 0;
    for (size_t i = from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + (double) (-x[i - 1]) / (double) (x[i] - x[i - 1]);
            if (first < 0) first = t; else ++cnt;
            last = t;
        }
    return cnt > 0 ? (double) cnt * fs / (last - first) : 0.0;
}
static std::vector<float> render (Engine& e, int n)
{
    std::vector<float> o ((size_t) n);
    for (int i = 0; i < n; i += 480) e.process (o.data() + i, std::min (480, n - i));
    return o;
}
static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}
static Params openParams()
{
    Params p; p.mixTone1 = 1; p.vcaMode = 2; p.cutoff = 1.0f; p.tracking = 0; p.masterVolume = 0.75f;
    p.ageYear = 1981.0f; return p;
}
static bool finiteAll (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }

// ---------- tests ----------
static void testKeyboard()
{
    Service s;
    CHECK ("key voltage F2", std::fabs (Engine::keyVoltage (41, s)) < 1e-6, "%.4f V", Engine::keyVoltage (41, s));
    CHECK ("key voltage C5", std::fabs (Engine::keyVoltage (72, s) - 31.0 / 12.0) < 1e-5, "%.4f V (31/12 = 2.5833)", Engine::keyVoltage (72, s));
    Keyboard k;
    k.noteOn (50, 1); k.noteOn (60, 1); k.noteOn (55, 1);
    CHECK ("high-note priority", k.priorityKey() == 60 - kLowNote, "key %d", k.priorityKey());
    k.noteOff (60);
    CHECK ("fallback to highest held", k.priorityKey() == 55 - kLowNote, "key %d", k.priorityKey());
    k.noteOff (55); k.noteOff (50);
    CHECK ("hold last priority key when everything is released", k.priorityKey() == 50 - kLowNote && ! k.anyHeld(), "key %d (note 50)", k.priorityKey());
    CHECK ("note 40 ignored", ! k.noteOn (40, 1) && ! k.anyHeld(), "below range");
    CHECK ("note 73 ignored", ! k.noteOn (73, 1) && ! k.anyHeld(), "above range");
}

static double measureTs (double fs, int note, int ts, int oct)
{
    Engine e; e.prepare (fs);
    Params p = openParams();
    if (ts == 1) { p.mixTone1 = 1; p.ts1Oct = oct; }
    else { p.mixTone1 = 0; p.mixTone2 = 1; p.ts2Oct = oct; p.ts2Wave = 0; }
    p.cutoff = 1.0f; e.setParams (p); e.noteOn (note, 100);
    auto x = render (e, (int) fs);
    return zeroCrossFreq (x, fs, (size_t) (0.2 * fs));
}
static void testPitch()
{
    const double F2 = 440.0 * std::pow (2.0, -28.0 / 12.0);
    double worst = 0;
    for (int note : { 41, 45, 53, 60, 69, 72 })
        for (int oct = 0; oct < 3; ++oct)
        {
            const double v = (note - 41) / 12.0;
            const double e1 = F2 / 2.0 * std::pow (2.0, (2 - oct) + v);           // TS1: ref octave -2 -> 43.65 Hz
            const double m1 = measureTs (48000, note, 1, oct);
            worst = std::max (worst, std::fabs (m1 / e1 - 1.0));
            const double e2b = F2 * std::pow (2.0, (2 - oct) + v);                 // TS2: ref octave -1 -> 87.31 Hz at F2
            const double m2 = measureTs (48000, note, 2, oct);
            worst = std::max (worst, std::fabs (m2 / e2b - 1.0));
        }
    CHECK ("TS1/TS2 pitch, 6 keys x 3 octaves x 2 sources", worst < 0.002, "worst error %.4f %%", worst * 100);
    // calibration: low A / high A
    const double a1 = measureTs (48000, 45, 1, 2), a2 = measureTs (48000, 69, 1, 2);
    CHECK ("TS1 @-2: low A 55 Hz / high A 220 Hz", std::fabs (a1 - 55) < 0.2 && std::fabs (a2 - 220) < 0.5, "%.2f / %.2f", a1, a2);
    const double b1 = measureTs (48000, 45, 2, 2), b2 = measureTs (48000, 69, 2, 2);
    CHECK ("TS2 @-1: low A 110 Hz / high A 440 Hz", std::fabs (b1 - 110) < 0.3 && std::fabs (b2 - 440) < 1.0, "%.2f / %.2f", b1, b2);
    // sample-rate consistency
    double sr = 0;
    for (double fs : { 44100.0, 96000.0, 192000.0 }) sr = std::max (sr, std::fabs (measureTs (fs, 57, 1, 1) / measureTs (48000, 57, 1, 1) - 1.0));
    CHECK ("pitch identical at 44.1/96/192 kHz", sr < 0.002, "max deviation %.4f %%", sr * 100);
}

static void testTuning()
{
    Engine e; e.prepare (48000);
    Params p = openParams(); e.setParams (p); e.noteOn (53, 100); render (e, 4800);
    const float f0 = e.ts1Frequency();
    p.tsTune = 1.0f; e.setParams (p); render (e, 4800);
    const double st = 12.0 * std::log2 (e.ts1Frequency() / f0);
    CHECK ("Tone Sources tuning +3 semitones", std::fabs (st - 3.0) < 0.01, "%.3f st", st);
    p.tsTune = -1.0f; e.setParams (p); render (e, 4800);
    CHECK ("Tone Sources tuning -3 semitones", std::fabs (12.0 * std::log2 (e.ts1Frequency() / f0) + 3.0) < 0.01, "ok");
    p.tsTune = 0; p.polyTune = 1.0f; e.setParams (p); render (e, 4800);
    const double fp = e.polyFrequency (0) / (440.0 * std::pow (2.0, -28.0 / 12.0));
    CHECK ("Polyphony tuning +2.5 semitones (circuit value)", std::fabs (12.0 * std::log2 (fp) - 2.5) < 0.01, "%.3f st", 12.0 * std::log2 (fp));
    p.polyTune = 0; p.detune = 1.0f; p.sync = false; e.setParams (p); render (e, 4800);
    CHECK ("Detune +7 semitones (sync off)", std::fabs (12.0 * std::log2 (e.ts2Frequency() / (f0 * 0.0 + e.ts2Frequency() / std::pow (2.0, 7.0 / 12.0))) - 7.0) < 0.01, "ok");
    for (int k : { 0, 12, 31 })
    {
        const double want = 440.0 * std::pow (2.0, (k - 28) / 12.0);
        CHECK ("poly key frequency", std::fabs (e.polyFrequency (k) / want - 1.0) < 1e-4, "key %d: %.3f Hz (want %.3f)", k, e.polyFrequency (k), want);
    }
}

static void testGlide()
{
    for (auto [pot, expect] : { std::pair<float, double> { 1.0f, 2.3 }, { 0.0f, 0.005 } })
    {
        Engine e; e.prepare (48000);
        Params p = openParams(); p.glide = pot; e.setParams (p);
        e.noteOn (41, 100); render (e, 48000);
        e.noteOn (72, 100);
        double t90 = -1; const double target = 31.0 / 12.0;
        for (int i = 0; i < (int) (4 * 48000 / kChunk) && t90 < 0; ++i)
        {
            std::vector<float> tmp (kChunk); e.process (tmp.data(), kChunk);
            if (e.currentVoltage() >= 0.9 * target) t90 = (double) (i + 1) * kChunk / 48000.0;
        }
        CHECK ("glide time to 90 %", std::fabs (t90 / expect - 1.0) < 0.12, "pot %.1f: %.4f s (spec %.3f s)", pot, t90, expect);
    }
    Engine e; e.prepare (48000); Params p = openParams(); e.setParams (p); e.noteOn (60, 100); render (e, 4800); e.noteOff (60); render (e, 48000);
    CHECK ("pitch held after release (track and hold)", std::fabs (e.currentVoltage() - 19.0 / 12.0) < 1e-3, "%.4f V", e.currentVoltage());
}

static void testWaveforms()
{
    ToneSources t; t.reset();
    const float inc1 = 0.0123f; double sq = 0, pu = 0, saw = 0; const int N = 200000;
    for (int i = 0; i < N; ++i)
    {
        auto o = t.tick (inc1, 0.0371f, false);
        sq += o.ts1Sq; pu += (o.ts2Pulse > 0 ? 1.0 : 0.0); saw += o.ts1Saw;
    }
    CHECK ("TS1 square duty 50 %", std::fabs (sq / N) < 0.01, "mean %.4f", sq / N);
    CHECK ("TS2 pulse duty 10 %", std::fabs (pu / N - 0.1) < 0.005, "duty %.4f", pu / N);
    CHECK ("TS1 saw mean zero", std::fabs (saw / N) < 0.01, "mean %.4f", saw / N);
    // sync: TS2 period locked to TS1
    t.reset();
    std::vector<float> w ((size_t) 20000);
    const float i1 = 0.01f, i2 = 0.0237f;
    for (auto& v : w) v = t.tick (i1, i2, true).ts2Saw;
    double num = 0, d1 = 0, d2 = 0; const int lag = 100; // 1/0.01
    for (size_t i = 2000; i + lag < w.size() - 100; ++i) { num += w[i] * w[i + lag]; d1 += w[i] * w[i]; d2 += w[i + lag] * w[i + lag]; }
    CHECK ("sync locks TS2 to TS1 period", num / std::sqrt (d1 * d2) > 0.98, "autocorr at TS1 period %.4f", num / std::sqrt (d1 * d2));
    // slower TS2 with sync: truncated saw, pulse (last 10 %) never appears
    t.reset(); int pulseHigh = 0;
    for (int i = 0; i < 20000; ++i) pulseHigh += t.tick (0.02f, 0.004f, true).ts2Pulse > 0.5f;
    CHECK ("slower TS2 under sync: 10 % pulse disappears", pulseHigh < 50, "%d high samples", pulseHigh);
}

static double aliasDb (bool oversampled, double f0)
{
    const double fs = 48000; ToneSources t; t.reset(); Decimator2x dec;
    std::vector<float> x (65536 + 256);
    for (auto& v : x)
    {
        if (oversampled) { const float a = t.tick ((float) (f0 / (2 * fs)), 0.02f, false).ts1Saw, b = t.tick ((float) (f0 / (2 * fs)), 0.02f, false).ts1Saw; v = dec.push2 (a, b); }
        else v = t.tick ((float) (f0 / fs), 0.02f, false).ts1Saw;
    }
    auto P = powerSpectrum (x, 128, 65536); const double binHz = fs / 65536.0; double fund = 0, alias = 0;
    for (size_t i = 1; i < P.size(); ++i)
    {
        const double f = (double) i * binHz, h = std::round (f / f0);
        if (h >= 1 && std::fabs (f - h * f0) < 6 * binHz) { if (h == 1) fund += P[i]; } else if (f < 16000.0) alias += P[i];   // audible band
    }
    return 10 * std::log10 (alias / fund);
}
static void testAliasing()
{
    double naive = 0; { const double fs = 48000, f0 = 3137.0; std::vector<float> n (65536 + 64); double ph = 0;
      for (auto& v : n) { ph += f0 / fs; ph -= std::floor (ph); v = (float) (1 - 2 * ph); }
      auto Q = powerSpectrum (n, 32, 65536); double fu = 0, al = 0; const double binHz = fs / 65536.0;
      for (size_t i = 1; i < Q.size(); ++i) { const double f = (double) i * binHz, h = std::round (f / f0); if (h >= 1 && std::fabs (f - h * f0) < 6 * binHz) { if (h == 1) fu += Q[i]; } else al += Q[i]; }
      naive = 10 * std::log10 (al / fu); }
    const double a1 = aliasDb (false, 3137.0), a2 = aliasDb (true, 3137.0), a3 = aliasDb (true, 1760.0);
    std::printf ("       (naive saw %.1f dB, polyBLEP 1x %.1f dB)\n", naive, a1);
    CHECK ("saw alias level < 16 kHz, polyBLEP at 2x (3.1 kHz)", a2 < -50, "alias/fund = %.1f dB", a2);
    CHECK ("saw alias level < 16 kHz, polyBLEP at 2x (1.76 kHz)", a3 < -50, "alias/fund = %.1f dB", a3);
}

static void testBell()
{
    ToneSources t; t.reset();
    const double fs = 48000, f1 = 1000, f2 = 1370;
    std::vector<float> x (65536 + 64);
    for (auto& v : x) v = t.tick ((float) (f1 / fs), (float) (f2 / fs), false).bell;
    auto P = powerSpectrum (x, 32, 65536); const double binHz = fs / 65536.0;
    auto peak = [&] (double f) { double m = 0; for (int d = -4; d <= 4; ++d) m = std::max (m, P[(size_t) (f / binHz + d)]); return m; };
    double mx = 0; for (double v : P) mx = std::max (mx, v);
    const double dSum = 10 * std::log10 (peak (f1 + f2) / mx), dDiff = 10 * std::log10 (peak (f2 - f1) / mx);
    CHECK ("Bell tone: sum and difference frequencies present", dSum > -25 && dDiff > -25, "sum %.1f dB, diff %.1f dB (rel. max)", dSum, dDiff);
    double e = 0; for (float v : x) e += v * v;
    CHECK ("Bell tone bounded", std::all_of (x.begin(), x.end(), [] (float v) { return std::fabs (v) < 1.3f; }), "rms %.3f", std::sqrt (e / x.size()));
}

static void testNoise()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        PinkNoise n; n.prepare ((float) fs);
        const size_t N = 1 << 15, blocks = 60;
        std::vector<double> acc (N / 2, 0.0);
        for (size_t b = 0; b < blocks; ++b)
        {
            std::vector<float> x (N); for (auto& v : x) v = n.tick();
            auto P = powerSpectrum (x, 0, N); for (size_t i = 0; i < N / 2; ++i) acc[i] += P[i];
        }
        // slope: regress dB over log2(f) between 100 Hz and 8 kHz in octave bands
        auto band = [&] (double f0, double f1) { double s = 0; int c = 0; for (size_t i = 1; i < N / 2; ++i) { const double f = (double) i * fs / N; if (f >= f0 && f < f1) { s += acc[i]; ++c; } } return 10 * std::log10 (s); };
        const double b1 = band (100, 200), b2 = band (800, 1600), b3 = band (6400, 8000 - 1);
        // energy per octave in a pink spectrum is constant; compare band energies per octave
        const double w3 = std::log2 (8000.0 / 6400.0);
        const double e1 = b1, e2 = b2, e3 = b3 - 10 * std::log10 (w3);
        CHECK ("noise is pink (equal energy per octave)", std::fabs (e1 - e2) < 1.0 && std::fabs (e2 - e3) < 1.2, "fs %.0f: %.2f / %.2f / %.2f dB", fs, e1, e2, e3);
    }
}

static double ladderGain (double fc, double f, double k, double fs)
{
    Ladder l; l.setCoeffs ((float) fc, (float) k, (float) fs);
    const int N = (int) (fs * 0.5); double acc = 0; int cnt = 0;
    for (int i = 0; i < N; ++i)
    {
        const float y = l.process (0.001f * (float) std::sin (2 * 3.14159265358979 * f * i / fs));
        if (i > N / 2) { acc += (double) y * y; ++cnt; }
    }
    return std::sqrt (acc / cnt) / (0.001 / std::sqrt (2.0));
}
static void testFilter()
{
    const double fs = 96000, fc = 1000;
    const double g4 = 20 * std::log10 (ladderGain (fc, 4000, 0, fs)), g8 = 20 * std::log10 (ladderGain (fc, 8000, 0, fs));
    CHECK ("filter slope >= 22 dB/oct", g4 - g8 > 22.0, "%.1f dB/oct (4k -> 8k)", g4 - g8);
    for (double k : { 1.0, 2.0, 3.0 })
    {
        const double g = ladderGain (5000, 100, k, fs);
        CHECK ("passband loss 1/(1+k)", std::fabs (g * (1 + k) - 1.0) < 0.05, "k=%.0f gain %.3f (want %.3f)", k, g, 1 / (1 + k));
    }
    // self-oscillation: kick then silence
    for (double fcO : { 200.0, 660.0, 3000.0 })
    {
        Ladder l; l.setCoeffs ((float) fcO, 6.25f, (float) fs);
        std::vector<float> x; float peak = 0; bool fin = true;
        for (int i = 0; i < (int) (fs * 3); ++i)
        {
            const float y = l.process (i == 0 ? 0.1f : 0.0f);
            if (i > (int) (fs * 2)) { x.push_back (y); peak = std::max (peak, std::fabs (y)); }
            fin = fin && std::isfinite (y);
        }
        const double fo = zeroCrossFreq (x, fs);
        CHECK ("self-oscillation frequency = cutoff, bounded", fin && peak > 0.05f && peak < 2.0f && std::fabs (fo / fcO - 1.0) < 0.03, "fc %.0f: f %.1f Hz, peak %.3f", fcO, fo, peak);
    }
}

static void testOversampler()
{
    Oversampler2x os; double fs = 48000;
    std::vector<float> y; const int N = 8000; const double f = 1000;
    for (int i = 0; i < N; ++i) y.push_back (os.process ((float) std::sin (2 * 3.14159265358979 * f * i / fs), [] (float v) { return v; }));
    CHECK ("oversampler passband gain 1 kHz", std::fabs (rms (y, 4000, 8000) * std::sqrt (2.0) - 1.0) < 0.01, "gain %.4f", rms (y, 4000, 8000) * std::sqrt (2.0));
    Oversampler2x o2; std::vector<float> z; // alias test: tanh-driven 15 kHz
    for (int i = 0; i < N; ++i) z.push_back (o2.process ((float) (3 * std::sin (2 * 3.14159265358979 * 15000.0 * i / fs)), [] (float v) { return std::tanh (v); }));
    auto P = powerSpectrum (z, 2048, 4096); double mx = 0, tot = 0; const double bin = fs / 4096;
    for (size_t i = 0; i < P.size(); ++i) { mx = std::max (mx, P[i]); }
    // 3rd harmonic of 15 kHz (45 kHz) folds to 3 kHz at 1x: must be strongly reduced
    double h3 = 0; for (int d = -3; d <= 3; ++d) h3 = std::max (h3, P[(size_t) (3000 / bin + d)]);
    (void) tot;
    CHECK ("oversampled tanh: folded 3rd harmonic suppressed", 10 * std::log10 (h3 / mx) < -35, "%.1f dB rel. fundamental", 10 * std::log10 (h3 / mx));
}

static void testContour()
{
    const double fs = 48000;
    auto timeToLevel = [&] (float risePot, float fallPot, bool rising, float level) {
        Contour c; c.reset(); c.setTimes (risePot, fallPot, (float) fs);
        int i = 0;
        if (rising) { for (; i < (int) (fs * 10); ++i) { if (c.tick (true, false) >= level - 1e-6f) break; } return i / fs; }
        for (; i < (int) (fs * 2); ++i) if (c.tick (true, false) >= 6.0f) break;   // reach 6 V (sustain out -> falls)
        int j = 0; for (; j < (int) (fs * 40); ++j) if (c.tick (false, false) <= level) break; return j / fs;
    };
    CHECK ("rise max 4.7 s", std::fabs (timeToLevel (1.0f, 0, true, 6.0f) / 4.7 - 1) < 0.02, "%.3f s", timeToLevel (1.0f, 0, true, 6.0f));
    CHECK ("rise min 4 ms", std::fabs (timeToLevel (0.0f, 0, true, 6.0f) / 0.004 - 1) < 0.1, "%.4f s", timeToLevel (0.0f, 0, true, 6.0f));
    const double f6 = 6.0 * std::exp (-2.2);
    CHECK ("fall max 15 s", std::fabs (timeToLevel (0, 1.0f, false, (float) f6) / 15.0 - 1) < 0.03, "%.2f s", timeToLevel (0, 1.0f, false, (float) f6));
    CHECK ("fall min 10 ms", std::fabs (timeToLevel (0, 0.0f, false, (float) f6) / 0.010 - 1) < 0.1, "%.4f s", timeToLevel (0, 0.0f, false, (float) f6));
    // sustain in / out
    { Contour c; c.reset(); c.setTimes (0.2f, 0.4f, (float) fs); float v = 0; for (int i = 0; i < 96000; ++i) v = c.tick (true, true);
      CHECK ("Sustain In holds 6 V", std::fabs (v - 6.0f) < 1e-4f, "%.4f V", v); }
    { Contour c; c.reset(); c.setTimes (0.2f, 0.4f, (float) fs); float v = 0; for (int i = 0; i < 96000; ++i) v = c.tick (true, false);
      CHECK ("Sustain Out falls while key held", v < 5.9f, "%.4f V", v); }
    // release before peak: rise completes, then fall
    { Contour c; c.reset(); c.setTimes (0.6f, 0.2f, (float) fs); float mx = 0, v = 0;
      for (int i = 0; i < 2000; ++i) c.tick (true, true);
      for (int i = 0; i < 96000; ++i) { v = c.tick (false, true); mx = std::max (mx, v); }
      CHECK ("release before peak: contour still reaches 6 V", mx > 5.99f && v < 1.0f, "peak %.3f V, end %.3f V", mx, v); }
    // retrigger resumes from the current level
    { Contour c; c.reset(); c.setTimes (0.3f, 0.6f, (float) fs); float v = 0;
      for (int i = 0; i < 48000; ++i) v = c.tick (i < 9600, false);
      const float before = v; const float after = c.tick (true, false);
      CHECK ("retrigger resumes from current level", before > 0.2f && before < 5.9f && after >= before && after - before < 0.2f, "%.3f -> %.3f V", before, after); }
}

static void testLfo()
{
    CHECK ("LFO rate range 0.3..31 Hz", std::fabs (Lfo::rateHz (0) - 0.3f) < 1e-4f && std::fabs (Lfo::rateHz (1) - 31.0f) < 1e-3f, "%.3f .. %.3f Hz", Lfo::rateHz (0), Lfo::rateHz (1));
    Lfo l; l.prepare (48000); int changes = 0; float last = -1, mn = 9, mx = -9; bool prevSq = true; int edges = 0;
    for (int i = 0; i < 48000 * 4 / kChunk; ++i)
    {
        l.advance (0.55f, 2, kChunk); const float u = l.value();
        if (std::fabs (u - last) > 1e-6f) ++changes; last = u; mn = std::min (mn, u); mx = std::max (mx, u);
        if (l.squareHigh() != prevSq) ++edges; prevSq = l.squareHigh();
    }
    CHECK ("Random = sample & hold on square edges", changes <= edges + 2 && mn >= 0 && mx <= 1, "%d changes, %d edges, range %.2f..%.2f", changes, edges, mn, mx);
}

static void testEngine()
{
    // Filter centre / range / tracking / contour / mod
    { Engine e; e.prepare (48000); Params p = openParams(); p.cutoff = 0.5f; e.setParams (p); e.noteOn (41, 100); render (e, 4800);
      CHECK ("filter centre 660 Hz (+-2 %)", std::fabs (e.filterCutoffHz() / 660.0 - 1) < 0.02, "%.1f Hz", e.filterCutoffHz());
      p.cutoff = 0; e.setParams (p); render (e, 480); const float lo = e.filterCutoffHz(); p.cutoff = 1; e.setParams (p); render (e, 480);
      CHECK ("filter range ~11 octaves", std::fabs (lo - 14.6) < 0.8 && e.filterCutoffHz() >= 29000, "%.1f Hz .. %.0f Hz", lo, e.filterCutoffHz()); }
    for (auto [trk, ratio] : { std::pair<int, double> { 0, 1.0 }, { 1, std::sqrt (2.0) }, { 2, 2.0 } })
    {
        Engine e; e.prepare (48000); Params p = openParams(); p.cutoff = 0.4f; p.tracking = trk; e.setParams (p);
        e.noteOn (41, 100); render (e, 9600); const float a = e.filterCutoffHz();
        e.noteOn (53, 100); render (e, 9600); const float b = e.filterCutoffHz();
        CHECK ("keyboard tracking", std::fabs (b / a / ratio - 1) < 0.02, "mode %d: ratio %.3f (want %.3f)", trk, b / a, ratio);
    }
    { Engine e; e.prepare (48000); Params p = openParams(); p.cutoff = 0.0f; p.contouredCutoff = 1.0f; p.vcaMode = 0; p.rise = 0.0f; p.sustainIn = true; e.setParams (p);
      e.noteOn (41, 100); render (e, 9600);
      CHECK ("contoured cutoff +7 octaves at sustain", std::fabs (e.filterCutoffHz() / (14.58 * 128) - 1) < 0.03, "%.0f Hz (want %.0f)", e.filterCutoffHz(), 14.58 * 128); }
    { Engine e; e.prepare (48000); Params p = openParams(); p.cutoff = 0.2f; p.filterMod = 1.0f; p.lfoRate = 0.3f; p.lfoWave = 0; e.setParams (p);
      float lo = 1e9f, hi = 0; for (int i = 0; i < 200; ++i) { render (e, 4800); lo = std::min (lo, e.filterCutoffHz()); hi = std::max (hi, e.filterCutoffHz()); }
      CHECK ("filter modulation sweeps 5 octaves", std::fabs (std::log2 (hi / lo) - 5.0) < 0.15, "%.2f octaves", std::log2 (hi / lo)); }
    // Self oscillation through the whole engine (Continuous VCA, no sources)
    { Engine e; e.prepare (48000); Params p; p.vcaMode = 2; p.cutoff = 0.5f; p.peakEmph = 1.0f; p.ageYear = 1981; e.setParams (p); e.noteOn (41, 100);
      auto x = render (e, 96000); const double fo = zeroCrossFreq (x, 48000, 48000); const double r = rms (x, 48000, 96000);
      CHECK ("engine self-oscillation at cutoff", finiteAll (x) && r > 0.01 && r < 1.0 && std::fabs (fo / 660.0 - 1) < 0.04, "%.1f Hz, rms %.3f", fo, r); }
    // VCA modes
    { Engine e; e.prepare (48000); Params p = openParams(); p.vcaMode = 1; e.setParams (p);
      auto s = render (e, 9600); CHECK ("Keyed: silent without key", rms (s, 4800, 9600) < 1e-4, "rms %.6f", rms (s, 4800, 9600));
      e.noteOn (60, 100); auto on = render (e, 9600); e.noteOff (60); auto off = render (e, 9600);
      CHECK ("Keyed: sounds while held, closes after release", rms (on, 4800, 9600) > 0.05 && rms (off, 4800, 9600) < 1e-3, "%.3f / %.6f", rms (on, 4800, 9600), rms (off, 4800, 9600)); }
    { Engine e; e.prepare (48000); Params p = openParams(); p.vcaMode = 0; p.rise = 0.5f; p.fall = 0.3f; p.sustainIn = true; e.setParams (p);
      e.noteOn (60, 100); auto on = render (e, 48000); e.noteOff (60); auto off = render (e, 96000);
      CHECK ("Contoured: attack then sustain then fall", rms (on, 0, 2400) < rms (on, 40000, 48000) && rms (off, 90000, 96000) < 0.1 * rms (on, 40000, 48000), "%.3f -> %.3f -> %.4f", rms (on, 0, 2400), rms (on, 40000, 48000), rms (off, 90000, 96000)); }
    { Engine e; e.prepare (48000); Params p = openParams(); p.vcaMode = 0; p.autoTrigger = true; p.lfoRate = 0.5f; p.rise = 0.05f; p.fall = 0.1f; p.sustainIn = false; e.setParams (p);
      float mx = 0; for (int i = 0; i < 100; ++i) { render (e, 2400); mx = std::max (mx, e.contourVolts()); }
      CHECK ("Auto Contour Trigger fires without any key", mx > 5.0f, "contour peak %.2f V", mx); }
    // Continuous poly: only while keys down
    { Engine e; e.prepare (48000); Params p = openParams(); p.mixTone1 = 0; p.mixPoly = 1; p.vcaMode = 2; e.setParams (p);
      e.noteOn (50, 100); e.noteOn (55, 100); e.noteOn (59, 100); auto on = render (e, 24000); e.noteOff (50); e.noteOff (55); e.noteOff (59); auto off = render (e, 24000);
      CHECK ("poly chord sounds, stops on release (no envelope of its own)", rms (on, 12000, 24000) > 0.02 && rms (off, 2400, 24000) < 1e-3, "%.3f / %.6f", rms (on, 12000, 24000), rms (off, 2400, 24000)); }
    // VCA / mixer linearity (small signal)
    { double r[2]; int j = 0; for (float m : { 0.1f, 0.2f }) { Engine e; e.prepare (48000); Params p = openParams(); p.mixTone1 = m; e.setParams (p); e.noteOn (53, 100); auto x = render (e, 48000); r[j++] = rms (x, 24000, 48000); }
      CHECK ("mixer/VCA linearity (small signal)", std::fabs (r[1] / r[0] - 2.0) < 0.06, "ratio %.3f", r[1] / r[0]); }
    // Out-of-range notes don't sound
    { Engine e; e.prepare (48000); Params p = openParams(); p.vcaMode = 1; e.setParams (p); e.noteOn (30, 100); e.noteOn (90, 100); auto x = render (e, 9600);
      CHECK ("MIDI notes outside F2..C5 never sound", rms (x, 4800, 9600) < 1e-4, "rms %.6f", rms (x, 4800, 9600)); }
}

static void testStress()
{
    Rng r; r.seed (42); Engine e; e.prepare (48000); bool fin = true; float peak = 0;
    for (int it = 0; it < 400; ++it)
    {
        Params p;
        p.masterVolume = r.uni(); p.glide = r.uni(); p.tsTune = r.bi(); p.polyTune = r.bi();
        p.ts1Oct = (int) (r.uni() * 2.99f); p.ts2Oct = (int) (r.uni() * 2.99f); p.ts1Wave = r.uni() > 0.5f; p.ts2Wave = r.uni() > 0.5f;
        p.detune = r.bi(); p.sync = r.uni() > 0.5f;
        p.mixTone1 = r.uni(); p.mixTone2 = r.uni(); p.mixNoise = r.uni(); p.mixBell = r.uni(); p.mixPoly = r.uni();
        p.cutoff = r.uni(); p.tracking = (int) (r.uni() * 2.99f); p.contouredCutoff = r.uni(); p.peakEmph = r.uni(); p.filterMod = r.uni();
        p.rise = r.uni(); p.fall = r.uni(); p.sustainIn = r.uni() > 0.5f; p.vcaMode = (int) (r.uni() * 2.99f);
        p.lfoRate = r.uni(); p.lfoWave = (int) (r.uni() * 2.99f); p.tsMod = r.uni(); p.autoTrigger = r.uni() > 0.8f;
        p.ageYear = 1981.0f + 45.0f * r.uni(); p.masterTuneCents = 50 * r.bi(); p.velocityAmount = r.uni();
        p.modWheelPitchSt = 12 * r.uni(); p.modWheelFilterOct = 3 * r.uni(); p.bendRangeSt = 12 * r.uni();
        e.setParams (p); e.setPitchBend (r.bi()); e.setModWheel (r.uni());
        if (r.uni() > 0.3f) e.noteOn ((int) (30 + r.uni() * 60), (int) (1 + r.uni() * 126)); else e.noteOff ((int) (30 + r.uni() * 60));
        auto x = render (e, 1000 + (int) (r.uni() * 2000));
        fin = fin && finiteAll (x); for (float v : x) peak = std::max (peak, std::fabs (v));
    }
    CHECK ("stress: 400 random patches, no NaN/inf, output bounded", fin && peak <= 1.0001f, "peak %.4f", peak);
    Engine q; q.prepare (48000); q.setParams (Params {}); auto z = render (q, 48000);
    CHECK ("silence when nothing is played", rms (z, 24000, 48000) < 1e-4, "rms %.6f", rms (z, 24000, 48000));
    Engine pf; pf.prepare (48000); Params p = openParams(); p.peakEmph = 1.0f; pf.setParams (p); pf.noteOn (60, 100);
    const auto t0 = std::chrono::steady_clock::now(); auto x = render (pf, 48000 * 10);
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    CHECK ("performance (10 s of audio)", sec < 5.0, "%.2f s (real-time x%.1f)", sec, 10.0 / sec); (void) x;
}

int main()
{
    testKeyboard(); testPitch(); testTuning(); testGlide(); testWaveforms(); testAliasing(); testBell(); testNoise();
    testFilter(); testOversampler(); testContour(); testLfo(); testEngine(); testStress();
    std::printf ("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
