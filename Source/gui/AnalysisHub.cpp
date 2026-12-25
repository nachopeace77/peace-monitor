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
    rmsModeParam  = st.getRawParameterValue (ParamIDs::rmsMode);
    refreshParam  = st.getRawParameterValue (ParamIDs::numRefresh);
}

void AnalysisHub::clearAll()
{
    std::fill (std::begin (shortTermHistory), std::end (shortTermHistory), -150.f);
    std::fill (std::begin (momentaryHistory10), std::end (momentaryHistory10), -150.f);
    loudHistoryPos = loudHistoryCount = 0;
    loudHistoryAcc = 0.0;
    analysedSeconds = 0.0;
    truePeakOvers = digitalClips = 0;
    lastOverAt = -1.0;
    wasOverTp = wasClipping = false;
    for (auto& pw : power) std::fill (pw.begin(), pw.end(), 1.0e-15f);
    std::fill (longTerm.begin(), longTerm.end(), 1.0e-15f);
    longTermWeight = 0.0;
    rmsLufsSum = rmsLufsWeight = 0.0;
    rmsStereoMaxRaw = -150.f;
    rmsHold[0] = rmsHold[1] = -150.f;
    for (auto& b : peak) b = {};
    for (auto& b : truePeak) b = {};
    dynamic[0] = dynamic[1] = 0.f;
    dynTop[0] = dynTop[1] = -150.f;
    bxPeak[0] = bxPeak[1] = -150.f;
    stripPeak[0] = stripPeak[1] = -150.f;
    bxPeakLin[0] = bxPeakLin[1] = bxPeakRef[0] = bxPeakRef[1] = 0.f;
    dynActive[0] = dynActive[1] = false;
    corrSmooth = widthSmooth = 0.f;
    for (auto& v : bandSmooth) v = 0.f;
    balanceSmooth = 0.f;
    display = {};
    displayTimer = 1.0;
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
    updateDisplay (dt);
    updateVu (dt);

    {
        // RMS - loudness offset of this mix, measured while there is real programme material
        const float m = readings.momentary.load(), r = rmsStereoDb();
        if (m > -50.f && r > -99.f)
        {
            rmsLufsSum += (double) (r - m) * dt;
            rmsLufsWeight += dt;
        }
    }

    {
        const float m = readings.momentary.load();
        const bool audible = m > -70.f;
        if (audible) analysedSeconds += dt;

        loudHistoryAcc += dt;
        if (loudHistoryAcc >= 0.1 && (audible || loudHistoryCount > 0))
        {
            loudHistoryAcc = 0.0;
            loudHistoryPos = (loudHistoryPos + 1) % loudHistoryLength;
            shortTermHistory[loudHistoryPos] = readings.shortTerm.load();
            momentaryHistory10[loudHistoryPos] = m;
            loudHistoryCount = juce::jmin (loudHistoryCount + 1, loudHistoryLength);
        }

        const float tp = juce::jmax (truePeak[0].level, truePeak[1].level);
        const bool over = tp > processor.getTruePeakLimit();
        if (over && ! wasOverTp) { ++truePeakOvers; lastOverAt = analysedSeconds; }
        wasOverTp = over;
        const bool clip = juce::jmax (peak[0].level, peak[1].level) >= -0.001f;
        if (clip && ! wasClipping) { ++digitalClips; lastOverAt = analysedSeconds; }
        wasClipping = clip;
    }

    historyPos = (historyPos + 1) % historyLength;
    momentaryHistory[historyPos] = readings.momentary.load();
    correlationHistory[historyPos] = corrSmooth;
    widthHistory[historyPos] = widthSmooth;
}

void AnalysisHub::updateVu (double dt)
{
    // Classic VU (IEC 60268-17): 300 ms to 99 % of a step, ~1.5 % overshoot. Moving-coil model on
    // the average level, integrated in 1 ms steps. Calibration: a sine whose peak is at the
    // reference level (dBFS) reads 0 VU.
    const float n = readings.vuSamples.exchange (0.0f);
    const float e[2] = { readings.vuEnergy[0].exchange (0.0f), readings.vuEnergy[1].exchange (0.0f) };
    const float refLin = juce::Decibels::decibelsToGain (processor.vuReference.load());
    for (int c = 0; c < 2; ++c)
        if (n > 0.5f) vuInput[c] = std::sqrt (2.0f * e[c] / n) / refLin;   // AES17 RMS, 1.0 = 0 VU
    const float zeta = 0.81f, omega = 13.4f;   // 99 % at 0.30 s, 1.3 % overshoot
    int steps = juce::jlimit (1, 200, (int) std::ceil (dt * 1000.0));
    const float h = (float) dt / (float) steps;
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < steps; ++s)
        {
            const float acc = omega * omega * (vuInput[c] - vuNeedle[c]) - 2.0f * zeta * omega * vuVelocity[c];
            vuVelocity[c] += acc * h;
            vuNeedle[c] = juce::jlimit (0.0f, 1.6f, vuNeedle[c] + vuVelocity[c] * h);
        }
    for (int c = 0; c < 2; ++c)
    {
        vuPeakAge[c] += dt;
        if (peak[c].level > -1.0f) vuPeakAge[c] = 0.0;                    // peak LED: above -1 dBFS, held 1 s
    }
}

void AnalysisHub::updateDisplay (double dt)
{
    // Smooth the correlation family (bars + numbers) so it is readable but still live.
    const float a = (float) (1.0 - std::exp (-dt / 0.35));
    corrSmooth  += a * (readings.correlation.load() - corrSmooth);
    widthSmooth += a * (readings.width.load() - widthSmooth);
    for (int b = 0; b < 4; ++b)
        bandSmooth[b] += a * (readings.bandCorrelation[(size_t) b].load() - bandSmooth[b]);
    {
        const float l = readings.rmsDb[0].load(), r = readings.rmsDb[1].load();
        if (l > -99.f || r > -99.f)
            balanceSmooth += a * (juce::jlimit (-24.f, 24.f, juce::jmax (l, -99.f) - juce::jmax (r, -99.f)) - balanceSmooth);
    }

    // Numbers: refreshed 10, 4 or 2 times per second.
    static constexpr double intervals[] = { 0.1, 0.25, 0.5 };
    const double interval = intervals[juce::jlimit (0, 2, (int) refreshParam->load())];
    // RMS / Dynamic numbers refresh fast (about 10 / s), like bx_meter's, whatever the setting
    fastTimer += dt;
    if (fastTimer >= 0.1)
    {
        fastTimer = 0.0;
        display.rmsL = rmsDb (0);
        display.rmsR = rmsDb (1);
        display.dynL = dynamic[0];
        display.dynR = dynamic[1];
        display.dynOnL = dynActive[0];
        display.dynOnR = dynActive[1];
    }
    displayTimer += dt;
    if (displayTimer < interval) return;
    displayTimer = 0.0;

    display.momentary  = readings.momentary.load();
    display.shortTerm  = readings.shortTerm.load();
    display.integrated = readings.integrated.load();
    display.rmsStereo  = rmsStereoDb();
    display.rmsL = rmsDb (0);
    display.rmsR = rmsDb (1);
    display.dynL = dynamic[0];
    display.dynR = dynamic[1];
    display.dynOnL = dynActive[0];
    display.dynOnR = dynActive[1];
    display.corr = corrSmooth;
    display.width = widthSmooth;
    display.mid = midRmsDb();
    display.side = sideRmsDb();
    display.balance = readings.rmsDb[0].load() - readings.rmsDb[1].load();
    for (int b = 0; b < 4; ++b) display.band[b] = bandSmooth[b];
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

    for (int c = 0; c < 2; ++c)   // RMS hold marks
    {
        const float v = rmsDb (c);
        if (v >= rmsHold[c]) { rmsHold[c] = v; rmsHoldAge[c] = 0.0; }
        else if ((rmsHoldAge[c] += dt) > 1.5) rmsHold[c] = juce::jmax (v, rmsHold[c] - (float) (dt * 10.0));
    }
    {
        const float rs = readings.rmsStereoDb.load();   // max RMS (music only, not the noise floor)
        if (rs > -60.f) rmsStereoMaxRaw = juce::jmax (rmsStereoMaxRaw, rs);
    }
    for (int c = 0; c < 2; ++c)
    {
        const float pkLin = readings.peakPending[(size_t) c].exchange (0.0f);
        updateBar (peak[c], pkLin, readings.peakMax[(size_t) c].load());
        {
            // Measured live against bx_meter (Studio Pro clock in every frame, 0.1 s apart, -48 scale):
            //  - peak strip: sample peak, instant attack, short hold, fast fall (follows the music);
            //  - Float scale anchor: follows the peak meter level (about RMS + Dynamic, a few dB under
            //    the sample peaks on limited material), holds ~0.2 s, then falls linearly in amplitude
            //    (~0.45 of the held level per second: 1.6, 2.2, 2.7, 3.3, 4.1, 4.9, 5.9, 7.0 dB ...).
            const float db = pm::gainToDb (pkLin);
            if (db >= stripPeak[c]) { stripPeak[c] = db; stripAge[c] = 0.0; }
            else if ((stripAge[c] += dt) > 0.05) stripPeak[c] = juce::jmax (db, stripPeak[c] - (float) (dt * 40.0));

            // (Float scale anchor is computed below, after the Dynamic value)
        }
        updateBar (truePeak[c], readings.truePeakPending[(size_t) c].exchange (0.0f), readings.truePeakMax[(size_t) c].load());

        // Dynamic, measured frame by frame against bx_meter:
        //  - the number and the band = fast peak (20 dB/s, no hold) - RMS, smoothed ~0.3 s, so on
        //    pause they shrink to 0 by themselves (4.9 -> 3.1 -> 0.6 -> 0.1 in about a second);
        //  - the floating Dynamic scale (its 0) follows the slow peak, independently of the band:
        //    stays up while the music plays, holds 0.3 s on pause and then falls ~13 dB/s.
        // Silence / dither: no band.
        const float rmsAes = readings.rmsDb[(size_t) c].load() + 3.0103f;
        const float raw = peak[c].level - rmsAes;
        const bool active = peak[c].level > -130.f && rmsAes > dynamicGateDb && raw > 0.05f;
        const float target = active ? raw : 0.0f;
        const float k = (float) (1.0 - std::exp (-dt / 0.65));   // test 19: bx shrinks a bit slower late in a cut
        dynamic[c] += k * (target - dynamic[c]);
        // Float scale anchor ("0" of the Dynamic numbers and top of the band). Measured live against
        // bx_meter: rock-steady in loud limited parts (about -1.3 dB while RMS + Dynamic wobbles +-1.5),
        // moving with the music in soft parts, and sliding ~7 dB/s when the music stops. That is an
        // average of the peak level in amplitude (one-pole, ~0.75 s), not of RMS + Dynamic.
        {
            const float inLin = peak[c].level > -140.f ? juce::Decibels::decibelsToGain (peak[c].level) : 0.0f;
            // test 16 -> 17 (measured again): 0.75 s glide (cut slides ~7 dB/s like bx_meter, soft parts
            // follow without lag) and +0.2 dB (test 17 check: loud +0.3, soft +0.4, cut -0.4, -24 within 0.3)
            bxPeakLin[c] += (inLin - bxPeakLin[c]) * (float) (1.0 - std::exp (-dt / 0.68));
            bxPeak[c] = bxPeakLin[c] > 1.0e-6f ? pm::gainToDb (bxPeakLin[c]) + 0.15f : -150.f;   // test 19: cut slide ~10% faster, level trim
        }
        const float ka = (float) (1.0 - std::exp (-dt / 0.1));    // band top follows the number scale (measured: they stay together)
        dynTop[c] = bxPeak[c] < -140.f ? -150.f
                                       : (dynTop[c] < -140.f ? bxPeak[c] : dynTop[c] + ka * (bxPeak[c] - dynTop[c]));
        dynActive[c] = active || dynamic[c] > 0.1f;
    }
}
