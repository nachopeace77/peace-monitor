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

    bool isPeakHoldOn() const noexcept { return peakHoldParam->load() > 0.5f; }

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
};
