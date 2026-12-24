// Peace Monitor - Peace Audio inc.
// Complete analysis engine. Runs on the audio thread, never touches the audio itself
// and publishes its results through lock-free atomics read by the GUI.
#pragma once

#include "LoudnessMeter.h"
#include "TruePeakMeter.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace pm
{
inline float gainToDb (double g, float floorDb = -150.0f) noexcept
{
    return g > 0.0 ? std::max (floorDb, (float) (20.0 * std::log10 (g))) : floorDb;
}

inline void atomicMax (std::atomic<float>& a, float v) noexcept
{
    float cur = a.load (std::memory_order_relaxed);
    while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
}

inline void atomicMin (std::atomic<float>& a, float v) noexcept
{
    float cur = a.load (std::memory_order_relaxed);
    while (v < cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
}

/** Everything the GUI can read. All values are written by the audio thread only,
    except the "pending" peaks that the GUI consumes with exchange(0). */
struct MeterReadings
{
    std::atomic<float> momentary { -150.f }, shortTerm { -150.f }, integrated { -150.f };
    std::atomic<float> maxMomentary { -150.f }, maxShortTerm { -150.f }, loudnessRange { 0.f };

    std::array<std::atomic<float>, 2> rmsDb {};          // L / R, dBFS, bx_meter ballistics (~0.45 s), no +3 dB compensation
    std::atomic<float> rmsStereoDb { -150.f };
    std::atomic<float> midRmsDb { -150.f }, sideRmsDb { -150.f };

    std::array<std::atomic<float>, 2> peakPending {};    // linear, max since last GUI read
    std::array<std::atomic<float>, 2> truePeakPending {};
    // Dynamic-peak calibration (test builds): quasi-peak detectors (rectified signal, attack time
    // constant 0.5 / 1 / 2 / 5 / 10 ms, release 20 dB/s), max since last GUI read, L and R
    static constexpr int kShortWins = 5;
    std::array<std::array<std::atomic<float>, 2>, kShortWins> shortPeakPending {};
    std::array<std::atomic<float>, 2> peakMax {};        // linear, since reset
    std::array<std::atomic<float>, 2> truePeakMax {};

    std::atomic<float> correlation { 0.f }, minCorrelation { 1.f }, width { 0.f };
    std::array<std::atomic<float>, 4> bandCorrelation {};
    std::array<std::atomic<float>, 4> bandMinCorrelation {};

    std::atomic<int> truePeakFactor { 4 };
    std::atomic<int> resetCounter { 0 };                 // increments on every analysis reset

    MeterReadings()
    {
        for (auto& v : rmsDb) v = -150.f;
        for (auto& v : peakPending) v = 0.f;
        for (auto& v : truePeakPending) v = 0.f;
        for (auto& w : shortPeakPending) for (auto& v : w) v = 0.f;
        for (auto& v : peakMax) v = 0.f;
        for (auto& v : truePeakMax) v = 0.f;
        for (auto& v : bandCorrelation) v = 0.f;
        for (auto& v : bandMinCorrelation) v = 1.f;
    }
};

class MeterEngine
{
public:
    static constexpr int kBands = 4;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        loudness.prepare (fs);
        truePeak.prepare (fs);
        rmsSubLength = std::max (1, (int) std::lround (fs * 0.01));     // 10 ms
        {
            const double ms[MeterReadings::kShortWins] = { 0.5, 1.0, 2.0, 5.0, 10.0 };
            for (int w = 0; w < MeterReadings::kShortWins; ++w)
            {
                qpAtt[(size_t) w] = 1.0 - std::exp (-1.0 / (fs * ms[w] * 0.001));
                qp[(size_t) w] = { 0.0, 0.0 };
            }
            qpRel = std::pow (10.0, -20.0 / 20.0 / fs);
        }
        // RMS ballistics measured against bx_meter: one-pole average of the signal energy with a
        // ~0.45 s time constant (falls about 9.6 dB/s when the music stops, settles in ~1.3 s).
        rmsAlpha = 1.0 - std::exp (-((double) rmsSubLength / fs) / kRmsTimeConstant);
        corrAlpha = 1.0 - std::exp (-1.0 / (0.25 * fs));                  // 250 ms
        readings.truePeakFactor = truePeak.getOversamplingFactor();
        designCrossovers();
        reset();
    }

    /** RMS back to silence at once (used when the host transport stops, like bx_meter). */
    void clearRms() noexcept
    {
        clearRmsState();
        for (auto& v : readings.rmsDb) v = -150.f;
        readings.rmsStereoDb = readings.midRmsDb = readings.sideRmsDb = -150.f;
    }

    void reset() noexcept
    {
        loudness.reset();
        truePeak.reset();
        clearRmsState();
        corr = {};
        mid2 = side2 = 0.0;
        for (auto& b : bandStats) b = {};
        for (auto& ch : xover) for (auto& f : ch) f.reset();

        readings.momentary = readings.shortTerm = readings.integrated = -150.f;
        readings.maxMomentary = readings.maxShortTerm = -150.f;
        readings.loudnessRange = 0.f;
        for (auto& v : readings.rmsDb) v = -150.f;
        readings.rmsStereoDb = readings.midRmsDb = readings.sideRmsDb = -150.f;
        for (auto& v : readings.peakMax) v = 0.f;
        for (auto& v : readings.truePeakMax) v = 0.f;
        readings.correlation = 0.f; readings.width = 0.f; readings.minCorrelation = 1.f;
        for (auto& v : readings.bandCorrelation) v = 0.f;
        for (auto& v : readings.bandMinCorrelation) v = 1.f;
        readings.resetCounter.fetch_add (1);
    }

    /** true: classic analog-style correlation (sign(L) x sign(R), level independent, like bx_meter
        and hardware correlation meters). false: energy-weighted Pearson correlation. */
    void setClassicCorrelation (bool classic) noexcept { classicCorrelation = classic; }

    /** Sets the three crossover frequencies of the 4-band correlation meter (Hz). */
    void setCrossovers (float f1, float f2, float f3) noexcept
    {
        // keep the bands ordered whatever the user sets
        if (f1 > f2) std::swap (f1, f2);
        if (f2 > f3) std::swap (f2, f3);
        if (f1 > f2) std::swap (f1, f2);
        if (std::abs (f1 - xf[0]) < 0.01f && std::abs (f2 - xf[1]) < 0.01f && std::abs (f3 - xf[2]) < 0.01f) return;
        xf = { f1, f2, f3 };
        const double nyq = fs * 0.45;
        for (auto& ch : xover)
        {
            ch[0].retuneLowPass (fs, std::min<double> (xf[0], nyq));
            ch[1].retuneHighPass (fs, std::min<double> (xf[0], nyq));
            ch[2].retuneLowPass (fs, std::min<double> (xf[1], nyq));
            ch[3].retuneHighPass (fs, std::min<double> (xf[1], nyq));
            ch[4].retuneLowPass (fs, std::min<double> (xf[2], nyq));
            ch[5].retuneHighPass (fs, std::min<double> (xf[2], nyq));
        }
    }

    void process (const float* const* ch, int numChannels, int numSamples) noexcept
    {
        if (numSamples <= 0 || numChannels <= 0) return;

        const float* l = ch[0];
        const float* r = numChannels > 1 ? ch[1] : ch[0];

        // ---------- Loudness
        loudness.process (ch, std::min (numChannels, 2), numSamples);

        // ---------- True peak
        float tp[2] = { 0.f, 0.f };
        const float* lr[2] = { l, r };
        truePeak.process (lr, 2, numSamples, tp);

        // ---------- Per-sample statistics
        float pk[2] = { 0.f, 0.f };
        for (int i = 0; i < numSamples; ++i)
        {
            const double xl = l[i], xr = r[i];
            {
                const double ax[2] = { std::abs (xl), std::abs (xr) };
                for (int w = 0; w < MeterReadings::kShortWins; ++w)
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        auto& q = qp[(size_t) w][(size_t) ch];
                        q = ax[ch] > q ? q + qpAtt[(size_t) w] * (ax[ch] - q) : q * qpRel;
                        qpMax[(size_t) w][(size_t) ch] = std::max (qpMax[(size_t) w][(size_t) ch], q);
                    }
            }
            pk[0] = std::max (pk[0], (float) std::abs (xl));
            pk[1] = std::max (pk[1], (float) std::abs (xr));

            const double m = 0.5 * (xl + xr), s = 0.5 * (xl - xr);

            // RMS: 10 ms sub-blocks into a one-pole energy average (bx_meter ballistics)
            rmsAccum[0] += xl * xl; rmsAccum[1] += xr * xr;
            rmsAccum[2] += m * m;   rmsAccum[3] += s * s;
            if (++rmsPos >= rmsSubLength)
            {
                for (int k = 0; k < 4; ++k)
                {
                    const double sub = rmsAccum[(size_t) k] / (double) rmsSubLength;
                    // first block after a reset starts from the signal itself (no slow climb from silence)
                    rmsEnergy[(size_t) k] = rmsFilled == 0 ? sub : rmsEnergy[(size_t) k] + rmsAlpha * (sub - rmsEnergy[(size_t) k]);
                    rmsAccum[(size_t) k] = 0.0;
                }
                rmsFilled = 1;
                rmsPos = 0;
            }

            // Global correlation + width
            corr.update (xl, xr, corrAlpha);
            mid2 += corrAlpha * (m * m - mid2);
            side2 += corrAlpha * (s * s - side2);

            // 4-band correlation (identical LR4 trees for L and R)
            double bl[kBands], br[kBands];
            split (0, xl, bl);
            split (1, xr, br);
            for (int b = 0; b < kBands; ++b)
                bandStats[(size_t) b].update (bl[b], br[b], corrAlpha);
        }

        // ---------- Publish
        for (int c = 0; c < 2; ++c)
        {
            atomicMax (readings.peakPending[(size_t) c], pk[c]);
            for (int w = 0; w < MeterReadings::kShortWins; ++w)
            {
                atomicMax (readings.shortPeakPending[(size_t) w][(size_t) c], (float) qpMax[(size_t) w][(size_t) c]);
                qpMax[(size_t) w][(size_t) c] = 0.0;
            }
            atomicMax (readings.truePeakPending[(size_t) c], tp[c]);
            atomicMax (readings.peakMax[(size_t) c], pk[c]);
            atomicMax (readings.truePeakMax[(size_t) c], tp[c]);
        }

        readings.momentary     = toDisplay (loudness.getMomentary());
        readings.shortTerm     = toDisplay (loudness.getShortTerm());
        readings.integrated    = toDisplay (loudness.getIntegrated());
        readings.maxMomentary  = toDisplay (loudness.getMaxMomentary());
        readings.maxShortTerm  = toDisplay (loudness.getMaxShortTerm());
        readings.loudnessRange = (float) loudness.getLoudnessRange();

        if (rmsFilled > 0)
        {
            const double e[4] = { rmsEnergy[0], rmsEnergy[1], rmsEnergy[2], rmsEnergy[3] };
            readings.rmsDb[0] = gainToDb (std::sqrt (e[0]));
            readings.rmsDb[1] = gainToDb (std::sqrt (e[1]));
            readings.rmsStereoDb = gainToDb (std::sqrt (0.5 * (e[0] + e[1])));
            readings.midRmsDb = gainToDb (std::sqrt (e[2]));
            readings.sideRmsDb = gainToDb (std::sqrt (e[3]));
        }

        const bool audible = corr.ll + corr.rr > 1.0e-9;   // ~ -90 dBFS
        const float c = (float) corr.value (classicCorrelation);
        readings.correlation = c;
        if (audible) atomicMin (readings.minCorrelation, c);

        const double ms = std::sqrt (std::max (0.0, mid2)), ss = std::sqrt (std::max (0.0, side2));
        readings.width = (ms + ss) > 1.0e-6 ? (float) (200.0 * ss / (ms + ss)) : 0.0f;

        for (int b = 0; b < kBands; ++b)
        {
            const auto& st = bandStats[(size_t) b];
            const float v = (float) st.value (classicCorrelation);
            readings.bandCorrelation[(size_t) b] = v;
            if (st.ll + st.rr > 1.0e-9) atomicMin (readings.bandMinCorrelation[(size_t) b], v);
        }
    }

    MeterReadings readings;

private:
    struct CorrStats
    {
        double ll = 0, rr = 0, lr = 0;
        double sg = 0;   // classic (analog-style) correlation: average of sign(L) * sign(R)
        inline void update (double l, double r, double a) noexcept
        {
            ll += a * (l * l - ll);
            rr += a * (r * r - rr);
            lr += a * (l * r - lr);
            // Classic meters hard-limit both channels and multiply them, so every sample counts
            // the same whatever its level (quiet tails and fades included, like bx_meter).
            // Only exact digital silence leaves the reading untouched.
            if (l != 0.0 && r != 0.0)
                sg += a * (((l > 0.0) == (r > 0.0) ? 1.0 : -1.0) - sg);
        }
        double value (bool classic) const noexcept
        {
            if (classic) return std::max (-1.0, std::min (1.0, sg));
            const double d = std::sqrt (ll * rr);
            if (d < 1.0e-12) return 0.0;
            return std::max (-1.0, std::min (1.0, lr / d));
        }
    };

    static float toDisplay (double lufs) noexcept
    {
        return std::isfinite (lufs) ? (float) std::max (-150.0, lufs) : -150.f;
    }

    void designCrossovers()
    {
        const float f[3] = { xf[0], xf[1], xf[2] };
        xf = { -1.f, -1.f, -1.f };
        for (auto& c : xover)
        {
            c[0].makeLowPass (fs, 100); c[1].makeHighPass (fs, 100);
            c[2].makeLowPass (fs, 100); c[3].makeHighPass (fs, 100);
            c[4].makeLowPass (fs, 100); c[5].makeHighPass (fs, 100);
        }
        setCrossovers (f[0], f[1], f[2]);
    }

    inline void split (int c, double x, double* out) noexcept
    {
        auto& f = xover[(size_t) c];
        out[0] = f[0].process (x);
        const double h1 = f[1].process (x);
        out[1] = f[2].process (h1);
        const double h2 = f[3].process (h1);
        out[2] = f[4].process (h2);
        out[3] = f[5].process (h2);
    }

    static constexpr double kRmsTimeConstant = 0.45;  // seconds (measured against bx_meter)
    double rmsAlpha = 0.016;
    std::array<double, 4> rmsEnergy {};
    void clearRmsState() noexcept { rmsEnergy.fill (0.0); rmsAccum.fill (0.0); rmsPos = 0; rmsFilled = 0; }

    double fs = 48000.0;
    LoudnessMeter loudness;
    TruePeakMeter truePeak;

    int rmsSubLength = 480, rmsPos = 0, rmsFilled = 0;
    std::array<double, MeterReadings::kShortWins> qpAtt {};
    std::array<std::array<double, 2>, MeterReadings::kShortWins> qp {}, qpMax {};
    double qpRel = 0.9999;
    std::array<double, 4> rmsAccum {};

    double corrAlpha = 0.0001;
    bool classicCorrelation = true;
    CorrStats corr;
    double mid2 = 0.0, side2 = 0.0;

    std::array<float, 3> xf { 120.f, 500.f, 2000.f };
    std::array<std::array<LR4, 6>, 2> xover {};
    std::array<CorrStats, kBands> bandStats {};
};
} // namespace pm
