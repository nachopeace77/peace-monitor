// Peace Monitor - Peace Audio inc.
// Loudness measurement according to ITU-R BS.1770-4 / EBU R128 / EBU Tech 3341 & 3342.
//
//  - Momentary  : 400 ms sliding rectangular window, updated every 100 ms
//  - Short-term : 3 s sliding rectangular window, updated every 100 ms
//  - Integrated : gated (absolute -70 LUFS, relative -10 LU), 400 ms blocks, 75 % overlap
//  - LRA        : EBU Tech 3342 (short-term values, -70 LUFS / -20 LU gates, 10th-95th percentile)
//
// The gating uses fine histograms (0.01 LU resolution) holding the exact summed energy of
// every block, so the integrated value stays accurate for sessions of any length with a
// fixed, real-time safe memory footprint (no allocations while processing).
#pragma once

#include "Filters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace pm
{
class LoudnessMeter
{
public:
    static constexpr double kMinLufs = -70.0;   // absolute gate
    static constexpr double kMaxLufs = 10.0;
    static constexpr double kBinWidth = 0.01;   // LU
    static constexpr int    kNumBins = (int) ((kMaxLufs - kMinLufs) / kBinWidth) + 1;
    static constexpr int    kMaxChannels = 2;

    static float silence() noexcept { return -std::numeric_limits<float>::infinity(); }

    static double energyToLufs (double e) noexcept
    {
        return e > 0.0 ? -0.691 + 10.0 * std::log10 (e) : -std::numeric_limits<double>::infinity();
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        subBlockLength = std::max (1, (int) std::lround (fs * 0.1));
        for (auto& k : kw) k.prepare (fs);
        gateEnergy.assign (kNumBins, 0.0);
        gateCount.assign (kNumBins, 0u);
        lraCount.assign (kNumBins, 0u);
        reset();
    }

    void reset() noexcept
    {
        for (auto& k : kw) k.reset();
        subBlocks.fill (0.0);
        subBlockAccum = 0.0;
        subBlockPos = 0;
        subBlocksWritten = 0;
        std::fill (gateEnergy.begin(), gateEnergy.end(), 0.0);
        std::fill (gateCount.begin(), gateCount.end(), 0u);
        std::fill (lraCount.begin(), lraCount.end(), 0u);
        gateTotalEnergy = 0.0; gateTotalCount = 0;
        lraTotalEnergy = 0.0;  lraTotalCount = 0;
        momentary = shortTerm = integrated = -std::numeric_limits<double>::infinity();
        maxMomentary = maxShortTerm = -std::numeric_limits<double>::infinity();
        lra = 0.0;
    }

    /** channels: array of numChannels pointers (1 or 2). Channel weights are 1.0 (L/R/C). */
    void process (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        numChannels = std::min (numChannels, kMaxChannels);
        for (int i = 0; i < numSamples; ++i)
        {
            double sum = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                const double y = kw[(size_t) c].process ((double) channels[c][i]);
                sum += y * y;
            }
            // A mono signal is reproduced on both speakers -> counts twice (BS.1770 dual mono convention).
            if (numChannels == 1) sum *= 2.0;

            subBlockAccum += sum;
            if (++subBlockPos >= subBlockLength)
                finishSubBlock();
        }
    }

    double getMomentary() const noexcept    { return momentary; }
    double getShortTerm() const noexcept    { return shortTerm; }
    double getIntegrated() const noexcept   { return integrated; }
    double getMaxMomentary() const noexcept { return maxMomentary; }
    double getMaxShortTerm() const noexcept { return maxShortTerm; }
    double getLoudnessRange() const noexcept { return lra; }

private:
    static int binIndex (double lufs) noexcept
    {
        const int b = (int) std::floor ((lufs - kMinLufs) / kBinWidth);
        return b < 0 ? 0 : (b >= kNumBins ? kNumBins - 1 : b);
    }

    double meanOfLast (int count) const noexcept
    {
        double s = 0.0;
        for (int k = 0; k < count; ++k)
            s += subBlocks[(size_t) ((ringPos - 1 - k + kRing) % kRing)];
        return s / (double) count;
    }

    void finishSubBlock() noexcept
    {
        subBlocks[(size_t) ringPos] = subBlockAccum / (double) subBlockLength;
        ringPos = (ringPos + 1) % kRing;
        subBlockAccum = 0.0;
        subBlockPos = 0;
        ++subBlocksWritten;

        // ---- Momentary (400 ms) and integrated gating block
        if (subBlocksWritten >= 4)
        {
            const double eM = meanOfLast (4);
            momentary = energyToLufs (eM);
            if (momentary > maxMomentary) maxMomentary = momentary;

            if (momentary > kMinLufs)
            {
                const int b = binIndex (momentary);
                gateEnergy[(size_t) b] += eM;
                gateCount[(size_t) b] += 1u;
                gateTotalEnergy += eM;
                ++gateTotalCount;
                updateIntegrated();
            }
        }

        // ---- Short-term (3 s). Shown progressively during the first 3 s.
        if (subBlocksWritten >= 4)
        {
            const int n = (int) std::min<int64_t> (subBlocksWritten, 30);
            const double eS = meanOfLast (n);
            shortTerm = energyToLufs (eS);

            if (subBlocksWritten >= 30)
            {
                if (shortTerm > maxShortTerm) maxShortTerm = shortTerm;
                if (shortTerm > kMinLufs)
                {
                    lraCount[(size_t) binIndex (shortTerm)] += 1u;
                    lraTotalEnergy += eS;
                    ++lraTotalCount;
                    updateLRA();
                }
            }
        }
    }

    void updateIntegrated() noexcept
    {
        if (gateTotalCount == 0) return;
        const double relGate = energyToLufs (gateTotalEnergy / (double) gateTotalCount) - 10.0;
        const int start = binIndex (relGate);
        double e = 0.0; uint64_t n = 0;
        for (int b = start; b < kNumBins; ++b)
        {
            e += gateEnergy[(size_t) b];
            n += gateCount[(size_t) b];
        }
        integrated = n > 0 ? energyToLufs (e / (double) n) : -std::numeric_limits<double>::infinity();
    }

    void updateLRA() noexcept
    {
        if (lraTotalCount == 0) return;
        const double relGate = energyToLufs (lraTotalEnergy / (double) lraTotalCount) - 20.0;
        const int start = binIndex (relGate);
        uint64_t total = 0;
        for (int b = start; b < kNumBins; ++b) total += lraCount[(size_t) b];
        if (total < 2) { lra = 0.0; return; }

        const auto percentile = [&] (double p)
        {
            const uint64_t target = (uint64_t) std::floor ((double) (total - 1) * p);
            uint64_t acc = 0;
            for (int b = start; b < kNumBins; ++b)
            {
                acc += lraCount[(size_t) b];
                if (acc > target) return kMinLufs + ((double) b + 0.5) * kBinWidth;
            }
            return kMaxLufs;
        };
        lra = std::max (0.0, percentile (0.95) - percentile (0.10));
    }

    static constexpr int kRing = 32;   // >= 30 sub-blocks of 100 ms

    double fs = 48000.0;
    int subBlockLength = 4800;
    std::array<KWeighting, kMaxChannels> kw;
    std::array<double, kRing> subBlocks {};
    int ringPos = 0;
    double subBlockAccum = 0.0;
    int subBlockPos = 0;
    int64_t subBlocksWritten = 0;

    std::vector<double>   gateEnergy;
    std::vector<uint32_t> gateCount;
    std::vector<uint32_t> lraCount;
    double gateTotalEnergy = 0.0; uint64_t gateTotalCount = 0;
    double lraTotalEnergy = 0.0;  uint64_t lraTotalCount = 0;

    double momentary = 0, shortTerm = 0, integrated = 0, maxMomentary = 0, maxShortTerm = 0, lra = 0;
};
} // namespace pm
