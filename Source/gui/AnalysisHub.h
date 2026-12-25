// Peace Monitor - Peace Audio inc.
// GUI-side analysis: pulls audio from the lock-free FIFO, runs the FFTs for the spectrum
// and tonal balance, keeps vectorscope points, histories and meter ballistics.
// Everything here runs on the message thread (driven by the editor's timer).
#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"

class AnalysisHub
{
public:
    static constexpr int fftOrder = 13;
    static constexpr int fftSize = 1 << fftOrder;   // 8192
    static constexpr int numBins = fftSize / 2 + 1;
    static constexpr int ringSize = 1 << 15;
    static constexpr int scopePoints = 3072;
    static constexpr int historyLength = 600;       // 20 s @ 30 Hz

    enum Curve { left = 0, right, mid, side, sum, numCurves };

    explicit AnalysisHub (PeaceMonitorProcessor& p);

    /** Call at the GUI frame rate. */
    void update (double dtSeconds);

    // ------------------------------------------------------------- spectrum
    const std::vector<float>& getPower (Curve c) const noexcept { return power[(size_t) c]; }
    const std::vector<float>& getLongTermPower() const noexcept { return longTerm; }
    bool hasLongTermData() const noexcept { return longTermWeight > 0.5; }
    double getSampleRate() const noexcept { return sampleRate; }

    /** Returns the dB level at frequency f, averaged over a fractional-octave band. */
    static float bandLevelDb (const std::vector<float>& pwr, double sampleRate, double f, double octaveFraction);

    // ------------------------------------------------------------- vectorscope
    const std::vector<float>& getScopeL() const noexcept { return scopeL; }
    const std::vector<float>& getScopeR() const noexcept { return scopeR; }
    int getScopeCount() const noexcept { return scopeCount; }
    float getScopeGain() const noexcept { return scopeGain; }

    // ------------------------------------------------------------- meters (ballistics)
    struct Bar { float level = -150.f, hold = -150.f; double holdTime = 0.0; };
    Bar peak[2], truePeak[2];
    float momentaryHistory[historyLength] {};
    float correlationHistory[historyLength] {};
    float widthHistory[historyLength] {};
    int historyPos = 0;

    // Loudness history (10 points per second, 3 minutes) for the history graph
    static constexpr int loudHistoryLength = 1800;
    float shortTermHistory[loudHistoryLength] {}, momentaryHistory10[loudHistoryLength] {};
    int loudHistoryPos = 0, loudHistoryCount = 0;
    double loudHistoryAcc = 0.0;

    // Peaks & clips log since the last reset
    double analysedSeconds = 0.0;      // time with audio since reset
    int truePeakOvers = 0, digitalClips = 0;
    double lastOverAt = -1.0;          // analysedSeconds at the last over (-1 = none)
    bool wasOverTp = false, wasClipping = false;

    bool isPeakHoldOn() const noexcept { return peakHoldParam->load() > 0.5f; }

    /** +3.01 dB in AES17 mode (a sine reads the same RMS as its peak), 0 in pure mode. */
    float getRmsOffset() const noexcept { return rmsModeParam->load() < 0.5f ? 3.0103f : 0.0f; }
    /** RMS of a channel in the selected calibration (dBFS). */
    float rmsDb (int c) const noexcept { const float v = readings.rmsDb[(size_t) c].load(); return v > -149.f ? v + getRmsOffset() : v; }
    float rmsStereoDb() const noexcept { const float v = readings.rmsStereoDb.load(); return v > -149.f ? v + getRmsOffset() : v; }
    /** Highest stereo RMS since the last reset, in the selected calibration (-150 = none yet). */
    float rmsStereoMaxDb() const noexcept { return rmsStereoMaxRaw > -149.f ? rmsStereoMaxRaw + getRmsOffset() : -150.f; }
    float rmsStereoMaxRaw = -150.f;
    /** Recent maximum of each RMS bar (red mark, like bx_meter): holds 1.5 s, then falls 10 dB/s. */
    float rmsHold[2] { -150.f, -150.f };
    double rmsHoldAge[2] { 0.0, 0.0 };
    float midRmsDb() const noexcept { const float v = readings.midRmsDb.load(); return v > -149.f ? v + getRmsOffset() : v; }
    float sideRmsDb() const noexcept { const float v = readings.sideRmsDb.load(); return v > -149.f ? v + getRmsOffset() : v; }

    /** RMS (meter calibration) a mix like this one needs to reach the given loudness:
        target + average (RMS - momentary loudness) since the last reset. -150 until known. */
    float rmsEquivalentDb (float targetLufs) const noexcept
    {
        return rmsLufsWeight >= 3.0 ? targetLufs + (float) (rmsLufsSum / rmsLufsWeight) : -150.f;
    }
    double rmsLufsSum = 0.0, rmsLufsWeight = 0.0;

    /** Dynamic (crest factor) per channel: peak minus AES17 RMS, in dB (sine = 0). */
    float dynamic[2] { 0.f, 0.f };
    /** Top of the floating dynamic band (smoothed peak, dBFS); the band goes down by dynamic[c]. */
    float dynTop[2] { -150.f, -150.f };
    /** Peak with bx_meter ballistics (hold 0.3 s, fall 13 dB/s): peak strips and the Dynamic. */
    float bxPeak[2] { -150.f, -150.f };
    double bxPeakAge[2] { 0.0, 0.0 };
    float stripPeak[2] { -150.f, -150.f };
    /** VU meter needles: deflection (1.0 = 0 VU, linear like a real moving coil), velocity, peak LED. */
    float vuNeedle[2] { 0.f, 0.f }, vuVelocity[2] { 0.f, 0.f }, vuInput[2] { 0.f, 0.f };
    double vuPeakAge[2] { 9.0, 9.0 };
    double stripAge[2] { 0.0, 0.0 };
    float bxPeakLin[2] { 0.f, 0.f }, bxPeakRef[2] { 0.f, 0.f };
    /** False in silence / dither / noise floor (RMS below dynamicGateDb): no band, readout "--". */
    bool dynActive[2] { false, false };
    static constexpr float dynamicGateDb = -120.0f;   // like bx_meter: noise / dither still shows a Dynamic number

    /** Correlation smoothed for display (~350 ms), used by the correlation bars. */
    float corrSmooth = 0.f, widthSmooth = 0.f;
    float bandSmooth[4] { 0.f, 0.f, 0.f, 0.f };
    /** L/R balance (dB, positive = left louder), smoothed for the balance bar. */
    float balanceSmooth = 0.f;

    /** Numeric readouts, refreshed a few times per second so they can be read comfortably.
        The bars and graphs keep updating in real time. */
    struct Display
    {
        float momentary = -150.f, shortTerm = -150.f, integrated = -150.f;
        float rmsStereo = -150.f, rmsL = -150.f, rmsR = -150.f, dynL = 0.f, dynR = 0.f;
        bool dynOnL = false, dynOnR = false;
        float corr = 0.f, width = 0.f, mid = -150.f, side = -150.f, balance = 0.f;
        float band[4] { 0.f, 0.f, 0.f, 0.f };
    } display;

    PeaceMonitorProcessor& processor;
    pm::MeterReadings& readings;

private:
    void pullAudio();
    void computeSpectra (double dt);
    void updateBars (double dt);
    void clearAll();

    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, fftBufL, fftBufR;
    std::vector<float> ringL, ringR;
    int ringWrite = 0;
    int64_t totalPulled = 0;
    std::vector<float> tmpL, tmpR;

    std::array<std::vector<float>, numCurves> power;
    std::vector<float> longTerm;
    double longTermWeight = 0.0;
    double sampleRate = 48000.0;
    float windowGain = 1.0f;

    std::vector<float> scopeL, scopeR;
    int scopeCount = 0;
    float scopeGain = 1.0f;

    int lastResetCounter = -1;
    std::atomic<float>* peakHoldParam = nullptr;
    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* autoGainParam = nullptr;
    std::atomic<float>* rmsModeParam = nullptr;
    std::atomic<float>* refreshParam = nullptr;
    double fastTimer = 0.0;
    double displayTimer = 1.0;
    void updateDisplay (double dt);
    void updateVu (double dt);
};
