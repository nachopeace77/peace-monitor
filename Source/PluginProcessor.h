// Peace Monitor - Peace Audio inc.
#pragma once

#include <JuceHeader.h>
#include "dsp/MeterEngine.h"
#include "dsp/SampleFifo.h"

namespace ParamIDs
{
    inline constexpr const char* mono          = "mono";
    inline constexpr const char* peakHold      = "peakHold";
    inline constexpr const char* platform      = "platform";
    inline constexpr const char* customLufs    = "customLufs";
    inline constexpr const char* customTp      = "customTp";
    inline constexpr const char* genre         = "genre";
    inline constexpr const char* xover1        = "xover1";
    inline constexpr const char* xover2        = "xover2";
    inline constexpr const char* xover3        = "xover3";
    inline constexpr const char* specMode      = "specMode";
    inline constexpr const char* specSlope     = "specSlope";
    inline constexpr const char* specSpeed     = "specSpeed";
    inline constexpr const char* specSmoothing = "specSmoothing";
    inline constexpr const char* corrAlert     = "corrAlert";
    inline constexpr const char* scopeAutoGain = "scopeAutoGain";
    inline constexpr const char* autoReset     = "autoReset";
    inline constexpr const char* rmsMode       = "rmsMode";
    inline constexpr const char* numRefresh    = "numRefresh";
    inline constexpr const char* corrMode      = "corrMode";
    inline constexpr const char* rmsTarget     = "rmsTarget";
    inline constexpr const char* rmsScale      = "rmsScale";
}

class PeaceMonitorProcessor final : public juce::AudioProcessor
{
public:
    PeaceMonitorProcessor();
    ~PeaceMonitorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Thread-safe: the analysis is cleared at the start of the next audio block. */
    void requestReset() noexcept { resetRequested.store (true); }

    float getTargetLufs() const noexcept;
    float getTruePeakLimit() const noexcept;
    /** RMS target (dB, same calibration as the RMS meter). */
    float getRmsTarget() const noexcept { return rmsTargetParam->load(); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }

    pm::MeterReadings& getReadings() noexcept { return engine.readings; }
    pm::StereoSampleFifo& getFifo() noexcept { return fifo; }
    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }

    // Editor size persistence
    std::atomic<int> editorWidth { 1280 }, editorHeight { 720 };
    // Last selected page (GUI only)
    std::atomic<int> lastPage { 0 };
    /** What the two switchable panels of the main page show (see SwitchableSlot::View). */
    std::atomic<int> slotA { 0 }, slotB { 1 };
    /** Single big meter window shown instead of the full view (-1 = full view, else a meter kind).
        Window size per family: 0 = LUFS (three meters), 1 = RMS, 2 = True Peak. */
    std::atomic<int> soloMeter { -1 };
    std::atomic<int> soloW[3] { 340, 232, 232 }, soloH[3] { 800, 800, 800 };
    /** Scale (false = 0 to -24, true = 0 to -48) and guide line on/off of the LUFS and True Peak meters
        (the RMS scale is the "RMS Meter Scale" parameter). */
    std::atomic<bool> lufsScale48 { false }, tpScale48 { false }, lufsTargetLine { true }, tpLimitLine { true };
    /** Dynamic band: floating between peak and RMS (like bx_meter "Float"), or anchored at 0 dB. */
    std::atomic<bool> dynFloat { true };
    /** Gold RMS target line inside the RMS meter (on / off). */
    std::atomic<bool> rmsTargetLine { true };
    /** Main page: vectorscope closed (the 4-band correlation takes its place). */
    std::atomic<bool> scopeHidden { false };
    /** VU meter calibration: dBFS level (sine peak, AES17) that reads 0 VU. */
    std::atomic<float> vuReference { -18.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    template <typename SampleType>
    void processInternal (juce::AudioBuffer<SampleType>& buffer);

    juce::AudioProcessorValueTreeState apvts;
    pm::MeterEngine engine;
    pm::StereoSampleFifo fifo { 1 << 15 };

    std::atomic<float>* monoParam = nullptr;
    std::atomic<float>* x1Param = nullptr;
    std::atomic<float>* x2Param = nullptr;
    std::atomic<float>* x3Param = nullptr;
    std::atomic<float>* autoResetParam = nullptr;
    std::atomic<float>* platformParam = nullptr;
    std::atomic<float>* customLufsParam = nullptr;
    std::atomic<float>* customTpParam = nullptr;
    std::atomic<float>* rmsTargetParam = nullptr;
    std::atomic<float>* corrModeParam = nullptr;

    std::atomic<bool> resetRequested { false };
    std::atomic<double> currentSampleRate { 48000.0 };
    bool wasPlaying = false;
    bool monoActive = false;
    float monoRamp = 0.0f;

    juce::AudioBuffer<float> floatScratch;   // used for double precision hosts

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeaceMonitorProcessor)
};
