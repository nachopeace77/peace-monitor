// Peace Monitor - Peace Audio inc.
// True-peak detection by polyphase oversampling (ITU-R BS.1770-4, Annex 2).
//
// Oversampling factor: x4 up to 48 kHz, x2 up to 96 kHz, x1 above (as recommended).
// The interpolator is a 48-taps-per-phase Kaiser windowed-sinc (passband within +/-0.005 dB up to
// 0.9 x the original Nyquist, ~70 dB stopband), each phase normalised to unity DC gain so the
// meter never over-reads steady signals.
#pragma once

#include "Filters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pm
{
class TruePeakMeter
{
public:
    static constexpr int kTapsPerPhase = 48;
    static constexpr int kMaxChannels = 2;

    void prepare (double fs)
    {
        factor = fs <= 50000.0 ? 4 : (fs <= 100000.0 ? 2 : 1);
        designFilter();
        reset();
    }

    void reset() noexcept
    {
        for (auto& h : history) h.fill (0.0f);
        writePos = 0;
    }

    int getOversamplingFactor() const noexcept { return factor; }

    /** Returns the linear true-peak (absolute) of each channel for this block in peaksOut. */
    void process (const float* const* channels, int numChannels, int numSamples, float* peaksOut) noexcept
    {
        numChannels = std::min (numChannels, kMaxChannels);
        for (int c = 0; c < numChannels; ++c)
        {
            float peak = 0.0f;
            auto& h = history[(size_t) c];
            int pos = writePos;
            const float* x = channels[c];

            for (int i = 0; i < numSamples; ++i)
            {
                // Double-length circular buffer -> contiguous read window.
                h[(size_t) pos] = h[(size_t) (pos + kTapsPerPhase)] = x[i];
                pos = (pos + 1) % kTapsPerPhase;
                const float* w = h.data() + pos; // oldest .. newest

                if (factor == 1)
                {
                    peak = std::max (peak, std::abs (x[i]));
                    continue;
                }
                for (int p = 0; p < factor; ++p)
                {
                    const float* k = coeffs[(size_t) p].data();
                    float acc = 0.0f;
                    for (int t = 0; t < kTapsPerPhase; ++t)
                        acc += w[t] * k[t];
                    peak = std::max (peak, std::abs (acc));
                }
            }
            peaksOut[c] = peak;
            if (c == numChannels - 1) writePos = pos;
        }
    }

private:
    static double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 50; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1e-12 * sum) break;
        }
        return sum;
    }

    void designFilter()
    {
        const int L = factor;
        const int N = L * kTapsPerPhase;
        const double beta = 7.0;                  // ~70 dB Kaiser
        // Centre on an exact input sample so the L phases sit at offsets 0, 1/L, 2/L ...
        const double centre = (double) (L * (kTapsPerPhase / 2));
        const double halfLen = centre + 1.0;
        std::vector<double> proto ((size_t) N);
        for (int n = 0; n < N; ++n)
        {
            const double t = ((double) n - centre) / (double) L;   // in original-rate samples
            const double sinc = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t);
            const double r = ((double) n - centre) / halfLen;
            const double win = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            proto[(size_t) n] = sinc * win;
        }
        for (int p = 0; p < L; ++p)
        {
            double dc = 0.0;
            for (int t = 0; t < kTapsPerPhase; ++t) dc += proto[(size_t) (t * L + p)];
            // History window is oldest..newest, so reverse the taps (convolution).
            for (int t = 0; t < kTapsPerPhase; ++t)
                coeffs[(size_t) p][(size_t) (kTapsPerPhase - 1 - t)] = (float) (proto[(size_t) (t * L + p)] / dc);
        }
    }

    int factor = 4;
    std::array<std::array<float, kTapsPerPhase>, 4> coeffs {};
    std::array<std::array<float, kTapsPerPhase * 2>, kMaxChannels> history {};
    int writePos = 0;
};
} // namespace pm
