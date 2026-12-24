// Peace Monitor - DSP verification against EBU Tech 3341 / 3342 style test signals.
// Build: c++ -std=c++17 -O2 -I../Source Tests/DspTests.cpp -o dsp_tests && ./dsp_tests
#include "dsp/MeterEngine.h"
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace pm;

static int failures = 0;

static void check (const char* name, double value, double expected, double tol)
{
    const bool ok = std::abs (value - expected) <= tol;
    if (! ok) ++failures;
    std::printf ("[%s] %-58s %9.3f  (expected %7.3f +/- %.2f)\n", ok ? " OK " : "FAIL", name, value, expected, tol);
}

using Gen = std::function<void (int64_t n, float& l, float& r)>;

static void run (MeterEngine& e, double fs, double seconds, const Gen& g, int block = 512)
{
    std::vector<float> l ((size_t) block), r ((size_t) block);
    const int64_t total = (int64_t) (seconds * fs);
    static int64_t t = 0;
    for (int64_t pos = 0; pos < total; pos += block)
    {
        const int n = (int) std::min<int64_t> (block, total - pos);
        for (int i = 0; i < n; ++i) g (t++, l[(size_t) i], r[(size_t) i]);
        const float* ch[2] = { l.data(), r.data() };
        e.process (ch, 2, n);
    }
}

static Gen sine (double fs, double freq, double dbfs, double phase = 0.0, bool inverseR = false)
{
    const double a = std::pow (10.0, dbfs / 20.0);
    return [=] (int64_t n, float& l, float& r)
    {
        const float v = (float) (a * std::sin (2.0 * kPi * freq * (double) n / fs + phase));
        l = v; r = inverseR ? -v : v;
    };
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("\n==== Sample rate %.0f Hz ====\n", fs);
        MeterEngine e;
        e.prepare (fs);

        // EBU Tech 3341 case 1: stereo 1 kHz sine at -23 dBFS -> M, S, I = -23.0 LUFS
        run (e, fs, 20.0, sine (fs, 1000.0, -23.0));
        check ("1 kHz -23 dBFS stereo: Integrated (LUFS)", e.readings.integrated, -23.0, 0.1);
        check ("1 kHz -23 dBFS stereo: Short-term (LUFS)", e.readings.shortTerm, -23.0, 0.1);
        check ("1 kHz -23 dBFS stereo: Momentary (LUFS)", e.readings.momentary, -23.0, 0.1);
        check ("1 kHz -23 dBFS: RMS L (dBFS, no +3 dB comp.)", e.readings.rmsDb[0], -26.01, 0.05);
        check ("1 kHz -23 dBFS: Sample peak (dBFS)", gainToDb (e.readings.peakMax[0]), -23.0, 0.05);
        e.readings.truePeakPending[0].exchange (0.f);   // ignore the onset (Gibbs) overshoot
        run (e, fs, 1.0, sine (fs, 1000.0, -23.0));
        check ("1 kHz -23 dBFS: True peak (dBTP)", gainToDb (e.readings.truePeakPending[0].load()), -23.0, 0.05);
        check ("Identical L/R: correlation", e.readings.correlation, 1.0, 0.01);
        check ("Identical L/R: width (%)", e.readings.width, 0.0, 0.5);
        check ("Identical L/R: band 2 correlation (120-500 Hz)", e.readings.bandCorrelation[1], 1.0, 0.02);

        // RMS ballistics (bx_meter): ~0.45 s energy average -> after 1 s of silence about 9.65 dB lower;
        // clearRms drops it to silence at once.
        run (e, fs, 1.0, [] (int64_t, float& l, float& r) { l = r = 0.0f; });
        check ("RMS falls ~9.65 dB in 1 s of silence (bx ballistics)", e.readings.rmsDb[0] - (-26.01f), -9.65, 0.4);
        e.clearRms();
        check ("clearRms: RMS back to silence", e.readings.rmsDb[0] < -140.f ? 1.0 : 0.0, 1.0, 0.0);

        // EBU Tech 3341 case 2: -33 dBFS -> -33 LUFS
        e.reset();
        run (e, fs, 20.0, sine (fs, 1000.0, -33.0));
        check ("1 kHz -33 dBFS stereo: Integrated (LUFS)", e.readings.integrated, -33.0, 0.1);

        // Case 3 (gating): 10 s @ -36, 60 s @ -23, 10 s @ -36 -> I = -23.0
        e.reset();
        run (e, fs, 10.0, sine (fs, 1000.0, -36.0));
        run (e, fs, 60.0, sine (fs, 1000.0, -23.0));
        run (e, fs, 10.0, sine (fs, 1000.0, -36.0));
        check ("Tech 3341 case 3 (relative gate): Integrated", e.readings.integrated, -23.0, 0.1);

        // Case 5-like: 20 s @ -26, 20.1 s @ -20, 20 s @ -26 -> I = -23.0
        e.reset();
        run (e, fs, 20.0, sine (fs, 1000.0, -26.0));
        run (e, fs, 20.1, sine (fs, 1000.0, -20.0));
        run (e, fs, 20.0, sine (fs, 1000.0, -26.0));
        check ("Tech 3341 case 5: Integrated", e.readings.integrated, -23.0, 0.1);

        // Tech 3342 case 1: 20 s @ -20 then 20 s @ -30 -> LRA = 10 LU
        e.reset();
        run (e, fs, 20.0, sine (fs, 1000.0, -20.0));
        run (e, fs, 20.0, sine (fs, 1000.0, -30.0));
        check ("Tech 3342 case 1: Loudness range (LU)", e.readings.loudnessRange, 10.0, 0.1);

        // Absolute gate: silence must not move the integrated value
        e.reset();
        run (e, fs, 10.0, sine (fs, 1000.0, -23.0));
        run (e, fs, 30.0, [] (int64_t, float& l, float& r) { l = r = 0.f; });
        // The three 400 ms blocks overlapping the fade into silence are legitimately counted by BS.1770.
        check ("Silence after programme ignored by gate: Integrated", e.readings.integrated, -23.1, 0.1);

        // True peak: fs/4 sine, 45 deg phase -> samples at 0.707, true peak at 1.0 (0 dBTP)
        if (fs <= 50000.0)
        {
            e.reset();
            auto g = sine (fs, fs / 4.0, 0.0, kPi / 4.0);
            run (e, fs, 0.5, g);                               // let the onset transient pass
            e.readings.peakPending[0].exchange (0.f);
            e.readings.truePeakPending[0].exchange (0.f);
            run (e, fs, 2.0, g);
            check ("fs/4 sine @45deg: Sample peak (dBFS)", gainToDb (e.readings.peakPending[0].load()), -3.01, 0.05);
            check ("fs/4 sine @45deg: True peak (dBTP)", gainToDb (e.readings.truePeakPending[0].load()), 0.0, 0.05);
        }

        // Phase inverted R -> correlation -1, width 200 %
        e.reset();
        run (e, fs, 3.0, sine (fs, 300.0, -12.0, 0.0, true));
        check ("Polarity-inverted R: correlation", e.readings.correlation, -1.0, 0.01);
        check ("Polarity-inverted R: width (%)", e.readings.width, 200.0, 0.5);
        check ("Polarity-inverted R: band 2 correlation", e.readings.bandCorrelation[1], -1.0, 0.02);
        check ("Polarity-inverted R: Mid RMS (dBFS) very low", e.readings.midRmsDb < -100 ? 1.0 : 0.0, 1.0, 0.0);

        // Uncorrelated noise -> correlation ~0, width ~100 %
        e.reset();
        std::mt19937 rng (1);
        std::normal_distribution<float> nd (0.f, 0.1f);
        run (e, fs, 10.0, [&] (int64_t, float& l, float& r) { l = nd (rng); r = nd (rng); });
        check ("Uncorrelated noise: correlation", e.readings.correlation, 0.0, 0.08);
        check ("Uncorrelated noise: width (%)", e.readings.width, 100.0, 5.0);
        check ("Uncorrelated noise: band 4 correlation (2-20 kHz)", e.readings.bandCorrelation[3], 0.0, 0.08);

        // Mono-compatible low end + inverted highs: band separation
        e.reset();
        {
            auto lo = sine (fs, 60.0, -12.0);
            auto hi = sine (fs, 6000.0, -12.0, 0.0, true);
            run (e, fs, 4.0, [&] (int64_t n, float& l, float& r)
            {
                float l1, r1, l2, r2; lo (n, l1, r1); hi (n, l2, r2);
                l = l1 + l2; r = r1 + r2;
            });
        }
        check ("Bands: 60 Hz in phase -> Low band", e.readings.bandCorrelation[0], 1.0, 0.05);
        check ("Bands: 6 kHz inverted -> High band", e.readings.bandCorrelation[3], -1.0, 0.05);

        // Correlation 0.5 noise: classic (analog) meter reads (2/pi)*asin(0.5) = 0.333, energy reads 0.5
        {
            std::mt19937 rng2 (2);
            std::normal_distribution<float> n2 (0.f, 0.1f);
            auto gen = [&] (int64_t, float& l, float& r) { const float a = n2 (rng2), b = n2 (rng2); l = a; r = 0.5f * a + 0.8660254f * b; };
            e.reset(); e.setClassicCorrelation (true);
            run (e, fs, 10.0, gen);
            check ("Noise rho=0.5: classic correlation (bx_meter calibration)", e.readings.correlation, 0.44, 0.06);
            e.reset(); e.setClassicCorrelation (false);
            run (e, fs, 10.0, gen);
            check ("Noise rho=0.5: energy correlation", e.readings.correlation, 0.5, 0.06);

            // Loud in-phase / quiet inverted, alternating every 200 ms
            auto alt = [&] (int64_t n, float& l, float& r)
            {
                const bool loud = ((n / (int64_t) (0.2 * fs)) % 2) == 0;
                const float a = n2 (rng2) * (loud ? 2.0f : 0.02f);
                l = a; r = loud ? a : -a;
            };
            double sumC = 0, sumE = 0; int cnt = 0;
            e.reset(); e.setClassicCorrelation (true);
            run (e, fs, 2.0, alt);
            for (int k = 0; k < 40; ++k) { run (e, fs, 0.05, alt); sumC += e.readings.correlation; ++cnt; }
            e.reset(); e.setClassicCorrelation (false);
            run (e, fs, 2.0, alt);
            for (int k = 0; k < 40; ++k) { run (e, fs, 0.05, alt); sumE += e.readings.correlation; }
            check ("Loud mono / quiet inverted: classic average (60% level-free, 40% energy)", sumC / cnt, 0.45, 0.1);
            check ("Loud mono / quiet inverted: energy average", sumE / cnt, 0.98, 0.03);
            e.setClassicCorrelation (true);
        }
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
