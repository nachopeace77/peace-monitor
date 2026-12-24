// Peace Monitor - Peace Audio inc.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "References.h"

using APVTS = juce::AudioProcessorValueTreeState;

PeaceMonitorProcessor::PeaceMonitorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PeaceMonitorState", createLayout())
{
    monoParam       = apvts.getRawParameterValue (ParamIDs::mono);
    x1Param         = apvts.getRawParameterValue (ParamIDs::xover1);
    x2Param         = apvts.getRawParameterValue (ParamIDs::xover2);
    x3Param         = apvts.getRawParameterValue (ParamIDs::xover3);
    autoResetParam  = apvts.getRawParameterValue (ParamIDs::autoReset);
    platformParam   = apvts.getRawParameterValue (ParamIDs::platform);
    customLufsParam = apvts.getRawParameterValue (ParamIDs::customLufs);
    customTpParam   = apvts.getRawParameterValue (ParamIDs::customTp);
    rmsTargetParam  = apvts.getRawParameterValue (ParamIDs::rmsTarget);
    corrModeParam   = apvts.getRawParameterValue (ParamIDs::corrMode);
}

APVTS::ParameterLayout PeaceMonitorProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout layout;

    auto hz = [] (float v, int) { return v >= 1000.f ? String (v / 1000.f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    auto freqRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    StringArray platforms;
    for (auto& p : pm::kPlatforms) platforms.add (p.name);
    StringArray genres;
    for (auto& g : pm::kGenres) genres.add (g.name);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::mono, 1 }, "Mono", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::peakHold, 1 }, "Peak Hold", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::platform, 1 }, "Target", platforms, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::customLufs, 1 }, "Custom Loudness Target",
                                                       NormalisableRange<float> (-36.f, -5.f, 0.1f), -14.f,
                                                       AudioParameterFloatAttributes().withLabel ("LUFS")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::customTp, 1 }, "Custom True Peak Limit",
                                                       NormalisableRange<float> (-6.f, 0.f, 0.1f), -1.f,
                                                       AudioParameterFloatAttributes().withLabel ("dBTP")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::genre, 1 }, "Genre Reference", genres, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::xover1, 1 }, "Crossover Low / Low Mid",
                                                       freqRange (40.f, 400.f, 120.f), 120.f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::xover2, 1 }, "Crossover Low Mid / High Mid",
                                                       freqRange (200.f, 2000.f, 500.f), 500.f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::xover3, 1 }, "Crossover High Mid / High",
                                                       freqRange (1000.f, 10000.f, 2000.f), 2000.f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::specMode, 1 }, "Spectrum Mode",
                                                        StringArray { "Left / Right", "Mid / Side", "Stereo Sum" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::specSlope, 1 }, "Spectrum Slope",
                                                       NormalisableRange<float> (0.f, 6.f, 0.5f), 4.5f,
                                                       AudioParameterFloatAttributes().withLabel ("dB/oct")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::specSpeed, 1 }, "Spectrum Speed",
                                                        StringArray { "Fast", "Medium", "Slow" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::specSmoothing, 1 }, "Spectrum Smoothing",
                                                        StringArray { "Off", "1/12 Octave", "1/6 Octave", "1/3 Octave" }, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::corrAlert, 1 }, "Correlation Alert Threshold",
                                                       NormalisableRange<float> (-1.f, 0.5f, 0.05f), 0.f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::scopeAutoGain, 1 }, "Vectorscope Auto Gain", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::autoReset, 1 }, "Reset On Playback Start", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::rmsMode, 1 }, "RMS Calibration",
                                                        StringArray { "AES17 (sine = peak)", "Pure (no compensation)" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::numRefresh, 1 }, "Number Refresh",
                                                        StringArray { "Fast (10 / s)", "Normal (4 / s)", "Slow (2 / s)" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::corrMode, 1 }, "Correlation Mode",
                                                        StringArray { "Classic (analog / bx style)", "Energy (Pearson)" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::rmsTarget, 1 }, "RMS Target",
                                                       NormalisableRange<float> (-30.f, 0.f, 0.1f), -10.f,
                                                       AudioParameterFloatAttributes().withLabel ("dB RMS")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::rmsScale, 1 }, "RMS Meter Scale",
                                                        StringArray { "0 to -24 dB", "0 to -48 dB" }, 0,
                                                        AudioParameterChoiceAttributes().withAutomatable (false)));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::dynPeak, 1 }, "Dynamic Peak (test)",
                                                        StringArray { "Sample peak", "QP 0.5 ms", "QP 1 ms", "QP 2 ms", "QP 5 ms", "QP 10 ms" }, 0,
                                                        AudioParameterChoiceAttributes().withAutomatable (false)));
    return layout;
}

bool PeaceMonitorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void PeaceMonitorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    engine.prepare (sampleRate);
    engine.setCrossovers (x1Param->load(), x2Param->load(), x3Param->load());
    floatScratch.setSize (2, juce::jmax (512, samplesPerBlock), false, true, false);
    monoRamp = monoParam->load() > 0.5f ? 1.0f : 0.0f;
}

float PeaceMonitorProcessor::getTargetLufs() const noexcept
{
    const int p = juce::jlimit (0, (int) pm::kPlatforms.size() - 1, (int) platformParam->load());
    return p == pm::kCustomPlatformIndex ? customLufsParam->load() : pm::kPlatforms[(size_t) p].lufs;
}

float PeaceMonitorProcessor::getTruePeakLimit() const noexcept
{
    const int p = juce::jlimit (0, (int) pm::kPlatforms.size() - 1, (int) platformParam->load());
    return p == pm::kCustomPlatformIndex ? customTpParam->load() : pm::kPlatforms[(size_t) p].truePeak;
}

template <typename SampleType>
void PeaceMonitorProcessor::processInternal (juce::AudioBuffer<SampleType>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int c = numIn; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    if (numSamples == 0 || numIn == 0) return;

    // ---- Transport: optional reset when playback starts. When it stops, the meters fall with
    //      their own ballistics (RMS ~7 dB/s), like bx_meter.
    if (autoResetParam->load() > 0.5f)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                const bool playing = pos->getIsPlaying();
                if (playing && ! wasPlaying) resetRequested.store (true);
                wasPlaying = playing;
            }

    if (resetRequested.exchange (false))
        engine.reset();

    engine.setCrossovers (x1Param->load(), x2Param->load(), x3Param->load());
    engine.setClassicCorrelation (corrModeParam->load() < 0.5f);

    // ---- Analysis (input signal, before the mono monitor control)
    auto analyse = [this] (const float* l, const float* r, int ch, int n)
    {
        const float* chans[2] = { l, r };
        engine.process (chans, ch, n);
        fifo.push (l, r, n);
    };

    if constexpr (std::is_same_v<SampleType, float>)
    {
        const float* l = buffer.getReadPointer (0);
        const float* r = numIn > 1 ? buffer.getReadPointer (1) : l;
        analyse (l, r, juce::jmin (numIn, 2), numSamples);
    }
    else
    {
        const int chunk = floatScratch.getNumSamples();
        for (int start = 0; start < numSamples; start += chunk)
        {
            const int n = juce::jmin (chunk, numSamples - start);
            for (int c = 0; c < juce::jmin (numIn, 2); ++c)
            {
                auto* dst = floatScratch.getWritePointer (c);
                auto* src = buffer.getReadPointer (c, start);
                for (int i = 0; i < n; ++i) dst[i] = (float) src[i];
            }
            const float* l = floatScratch.getReadPointer (0);
            const float* r = numIn > 1 ? floatScratch.getReadPointer (1) : l;
            analyse (l, r, juce::jmin (numIn, 2), n);
        }
    }

    // ---- Mono monitor control (20 ms crossfade, bit-transparent when off)
    const bool monoOn = monoParam->load() > 0.5f;
    const float monoTarget = monoOn ? 1.0f : 0.0f;
    if (numIn < 2 || (! monoOn && monoRamp <= 0.0f))
        return;

    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    const float step = (float) (1.0 / (0.02 * currentSampleRate.load()));
    for (int i = 0; i < numSamples; ++i)
    {
        if (monoRamp < monoTarget)      monoRamp = juce::jmin (monoTarget, monoRamp + step);
        else if (monoRamp > monoTarget) monoRamp = juce::jmax (monoTarget, monoRamp - step);

        const auto m = (SampleType) 0.5 * (l[i] + r[i]);
        l[i] = l[i] + (SampleType) monoRamp * (m - l[i]);
        r[i] = r[i] + (SampleType) monoRamp * (m - r[i]);
    }
}

void PeaceMonitorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    processInternal (buffer);
}

void PeaceMonitorProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer&)
{
    processInternal (buffer);
}

juce::AudioProcessorEditor* PeaceMonitorProcessor::createEditor()
{
    return new PeaceMonitorEditor (*this);
}

void PeaceMonitorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    state.setProperty ("editorHeight", editorHeight.load(), nullptr);
    state.setProperty ("page", lastPage.load(), nullptr);
    state.setProperty ("slotA", slotA.load(), nullptr);
    state.setProperty ("slotB", slotB.load(), nullptr);
    state.setProperty ("soloMeter", soloMeter.load(), nullptr);
    for (int i = 0; i < 3; ++i)
    {
        state.setProperty ("soloW" + juce::String (i), soloW[i].load(), nullptr);
        state.setProperty ("soloH" + juce::String (i), soloH[i].load(), nullptr);
    }
    state.setProperty ("lufsScale48", lufsScale48.load(), nullptr);
    state.setProperty ("tpScale48", tpScale48.load(), nullptr);
    state.setProperty ("lufsTargetLine", lufsTargetLine.load(), nullptr);
    state.setProperty ("tpLimitLine", tpLimitLine.load(), nullptr);
    state.setProperty ("dynFloat", dynFloat.load(), nullptr);
    state.setProperty ("rmsTargetLine", rmsTargetLine.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PeaceMonitorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            editorWidth = (int) state.getProperty ("editorWidth", 1280);
            editorHeight = (int) state.getProperty ("editorHeight", 720);
            lastPage = (int) state.getProperty ("page", 0);
            slotA = (int) state.getProperty ("slotA", 0);
            slotB = (int) state.getProperty ("slotB", 1);
            soloMeter = (int) state.getProperty ("soloMeter", -1);
            static const int defW[3] = { 340, 232, 232 };
            for (int i = 0; i < 3; ++i)
            {
                soloW[i] = (int) state.getProperty ("soloW" + juce::String (i), defW[i]);
                soloH[i] = (int) state.getProperty ("soloH" + juce::String (i), 800);
            }
            lufsScale48 = (bool) state.getProperty ("lufsScale48", false);
            tpScale48 = (bool) state.getProperty ("tpScale48", false);
            lufsTargetLine = (bool) state.getProperty ("lufsTargetLine", true);
            tpLimitLine = (bool) state.getProperty ("tpLimitLine", true);
            dynFloat = (bool) state.getProperty ("dynFloat", true);
            rmsTargetLine = (bool) state.getProperty ("rmsTargetLine", true);
            apvts.replaceState (state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PeaceMonitorProcessor();
}
