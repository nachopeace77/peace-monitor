// Peace Monitor - Peace Audio inc.
#include "AnalysisHub.h"

AnalysisHub::AnalysisHub (PeaceMonitorProcessor& p)
    : processor (p), readings (p.getReadings())
{
    window.resize (fftSize);
    double sumW = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) fftSize);
        sumW += window[(size_t) i];
    }
    windowGain = (float) (2.0 / sumW);   // full-scale sine -> 0 dBFS

    fftBufL.assign (fftSize * 2, 0.0f);
    fftBufR.assign (fftSize * 2, 0.0f);
    ringL.assign (ringSize, 0.0f);
    ringR.assign (ringSize, 0.0f);
    tmpL.assign (ringSize, 0.0f);
    tmpR.assign (ringSize, 0.0f);
    for (auto& pw : power) pw.assign (numBins, 1.0e-15f);
    longTerm.assign (numBins, 1.0e-15f);
    scopeL.assign (scopePoints, 0.0f);
    scopeR.assign (scopePoints, 0.0f);

    for (auto& v : momentaryHistory) v = -150.f;
    for (auto& v : correlationHistory) v = 0.f;
    for (auto& v : widthHistory) v = 0.f;

    auto& st = p.getState();
    peakHoldParam = st.getRawParameterValue (ParamIDs::peakHold);
    speedParam    = st.getRawParameterValue (ParamIDs::specSpeed);
    autoGainParam = st.getRawParameterValue (ParamIDs::scopeAutoGain);
}

void AnalysisHub::clearAll()
{
    for (auto& pw : power) std::fill (pw.begin(), pw.end(), 1.0e-15f);
    std::fill (longTerm.begin(), longTerm.end(), 1.0e-15f);
    longTermWeight = 0.0;
    for (auto& b : peak) b = {};
    for (auto& b : truePeak) b = {};
    for (auto& v : momentaryHistory) v = -150.f;
    for (auto& v : correlationHistory) v = 0.f;
    for (auto& v : widthHistory) v = 0.f;
}

void AnalysisHub::update (double dt)
{
    sampleRate = processor.getCurrentSampleRate();

    const int rc = readings.resetCounter.load();
    if (rc != lastResetCounter)
    {
        if (lastResetCounter >= 0) clearAll();
        lastResetCounter = rc;
    }

    pullAudio();
    computeSpectra (dt);
    updateBars (dt);

    historyPos = (historyPos + 1) % historyLength;
    momentaryHistory[historyPos] = readings.momentary.load();
    correlationHistory[historyPos] = readings.correlation.load();
    widthHistory[historyPos] = readings.width.load();
}

void AnalysisHub::pullAudio()
{
    const int n = processor.getFifo().pop (tmpL.data(), tmpR.data(), ringSize);
    for (int i = 0; i < n; ++i)
    {
        ringL[(size_t) ringWrite] = tmpL[(size_t) i];
        ringR[(size_t) ringWrite] = tmpR[(size_t) i];
        ringWrite = (ringWrite + 1) & (ringSize - 1);
    }
    totalPulled += n;

    // Vectorscope: the most recent frames (at least the ones that arrived this frame).
    scopeCount = scopePoints;
    double energy = 0.0;
    for (int i = 0; i < scopePoints; ++i)
    {
        const int idx = (ringWrite - scopePoints + i) & (ringSize - 1);
        scopeL[(size_t) i] = ringL[(size_t) idx];
        scopeR[(size_t) i] = ringR[(size_t) idx];
        energy += 0.5 * (ringL[(size_t) idx] * ringL[(size_t) idx] + ringR[(size_t) idx] * ringR[(size_t) idx]);
    }

    if (autoGainParam->load() > 0.5f)
    {
        const float rms = (float) std::sqrt (energy / scopePoints);
        const float target = rms > 1.0e-4f ? juce::jlimit (1.0f, 12.0f, 0.24f / rms) : scopeGain;
        scopeGain += 0.12f * (target - scopeGain);
    }
    else
    {
        scopeGain = 1.0f;
    }
}

void AnalysisHub::computeSpectra (double dt)
{
    for (int i = 0; i < fftSize; ++i)
    {
        const int idx = (ringWrite - fftSize + i) & (ringSize - 1);
        fftBufL[(size_t) i] = ringL[(size_t) idx] * window[(size_t) i];
        fftBufR[(size_t) i] = ringR[(size_t) idx] * window[(size_t) i];
    }
    std::fill (fftBufL.begin() + fftSize, fftBufL.end(), 0.0f);
    std::fill (fftBufR.begin() + fftSize, fftBufR.end(), 0.0f);

    fft.performRealOnlyForwardTransform (fftBufL.data(), true);
    fft.performRealOnlyForwardTransform (fftBufR.data(), true);

    // Temporal averaging (power domain)
    static constexpr float speedTau[] = { 0.06f, 0.18f, 0.6f };
    const int speed = juce::jlimit (0, 2, (int) speedParam->load());
    const float a = (float) (1.0 - std::exp (-dt / speedTau[speed]));

    // Long-term (tonal balance) average: ~4 s, frozen during silence
    const bool audible = readings.momentary.load() > -60.0f;
    const double lw = audible ? (1.0 - std::exp (-dt / 4.0)) : 0.0;
    if (audible) longTermWeight = juce::jmin (1.0, longTermWeight + dt / 2.0);

    const float g2 = windowGain * windowGain;
    for (int k = 0; k < numBins; ++k)
    {
        const float lr = fftBufL[(size_t) (2 * k)], li = fftBufL[(size_t) (2 * k + 1)];
        const float rr = fftBufR[(size_t) (2 * k)], ri = fftBufR[(size_t) (2 * k + 1)];
        const float mr = 0.5f * (lr + rr), mi = 0.5f * (li + ri);
        const float sr = 0.5f * (lr - rr), si = 0.5f * (li - ri);

        const float pl = (lr * lr + li * li) * g2;
        const float pr = (rr * rr + ri * ri) * g2;
        const float pm = (mr * mr + mi * mi) * g2;
        const float ps = (sr * sr + si * si) * g2;
        const float pAvg = 0.5f * (pl + pr);

        const float cur[numCurves] = { pl, pr, pm, ps, pAvg };
        for (int c = 0; c < numCurves; ++c)
        {
            auto& v = power[(size_t) c][(size_t) k];
            v += a * (cur[c] - v);
        }

        if (lw > 0.0)
        {
            auto& t = longTerm[(size_t) k];
            t += (float) lw * (pAvg - t);
        }
    }
}

float AnalysisHub::bandLevelDb (const std::vector<float>& pwr, double sr, double f, double octaveFraction)
{
    const double binHz = sr / (double) fftSize;
    double lo = f, hi = f;
    if (octaveFraction > 0.0)
    {
        const double half = std::pow (2.0, 0.5 * octaveFraction);
        lo = f / half; hi = f * half;
    }
    int k0 = (int) std::floor (lo / binHz), k1 = (int) std::ceil (hi / binHz);
    k0 = juce::jlimit (1, numBins - 1, k0);
    k1 = juce::jlimit (k0, numBins - 1, k1);

    double e;
    if (k1 - k0 <= 1)
    {
        // Narrower than a bin: interpolate between neighbouring bins.
        const double pos = juce::jlimit (1.0, (double) numBins - 2.0, f / binHz);
        const int k = (int) pos;
        const double frac = pos - k;
        e = pwr[(size_t) k] * (1.0 - frac) + pwr[(size_t) (k + 1)] * frac;
    }
    else
    {
        e = 0.0;
        for (int k = k0; k <= k1; ++k) e += pwr[(size_t) k];
        e /= (double) (k1 - k0 + 1);
    }
    return (float) (10.0 * std::log10 (juce::jmax (1.0e-15, e)));
}

void AnalysisHub::updateBars (double dt)
{
    const bool holdForever = isPeakHoldOn();
    const float fall = (float) (dt * 20.0);   // 20 dB/s release

    auto updateBar = [&] (Bar& b, float lin, float maxLin)
    {
        const float db = pm::gainToDb (lin);
        b.level = db >= b.level ? db : juce::jmax (db, b.level - fall);

        if (holdForever)
        {
            b.hold = pm::gainToDb (maxLin);
        }
        else
        {
            if (db >= b.hold) { b.hold = db; b.holdTime = 0.0; }
            else
            {
                b.holdTime += dt;
                if (b.holdTime > 2.0) b.hold = juce::jmax (b.level, b.hold - fall);
            }
        }
    };

    for (int c = 0; c < 2; ++c)
    {
        updateBar (peak[c], readings.peakPending[(size_t) c].exchange (0.0f), readings.peakMax[(size_t) c].load());
        updateBar (truePeak[c], readings.truePeakPending[(size_t) c].exchange (0.0f), readings.truePeakMax[(size_t) c].load());
    }
}
