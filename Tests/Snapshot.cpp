// Peace Monitor - development tool: renders every page of the editor to PNG files
// while feeding the processor with a synthetic "mastered mix" test signal.
// Usage: PeaceMonitorSnapshot <output-folder>
#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <random>

namespace
{
struct TestMix
{
    double fs = 48000.0;
    int64_t n = 0;
    std::mt19937 rng { 7 };
    std::normal_distribution<float> noise { 0.0f, 1.0f };
    float pinkL[3] {}, pinkR[3] {}, hpL = 0, hpR = 0, lastNL = 0, lastNR = 0;
    float gain = 1.0f, kickGain = 1.0f;   // used by the video render to make the mix breathe
    bool ditherOnly = false;              // transport stopped: only dither noise (about -80 dB RMS)

    float pink (float* s, float w)
    {
        s[0] = 0.99765f * s[0] + w * 0.0990460f;
        s[1] = 0.96300f * s[1] + w * 0.2965164f;
        s[2] = 0.57000f * s[2] + w * 1.0526913f;
        return (s[0] + s[1] + s[2] + w * 0.1848f) * 0.18f;
    }

    void next (float& l, float& r)
    {
        const double t = (double) n++ / fs;
        if (ditherOnly)
        {
            l = noise (rng) * 7.0e-5f;
            r = noise (rng) * 7.0e-5f;
            return;
        }
        const double twoPi = juce::MathConstants<double>::twoPi;

        // kick: pitch sweep every 0.5 s
        const double kt = std::fmod (t, 0.5);
        const double kf = 48.0 + 90.0 * std::exp (-kt * 30.0);
        static double kphase = 0.0;
        kphase += twoPi * kf / fs;
        const float kick = (float) (std::sin (kphase) * std::exp (-kt * 7.0)) * 0.55f;

        // sub bass line
        const float bass = (float) std::sin (twoPi * 55.0 * t) * 0.16f;

        // chord pad with slight L/R detune (stereo width)
        float padL = 0.0f, padR = 0.0f;
        for (double f : { 220.0, 277.18, 329.63, 440.0 })
            for (int h = 1; h <= 8; ++h)
            {
                const float a = 0.06f / (float) (h * h);
                padL += a * (float) std::sin (twoPi * f * h * t);
                padR += a * (float) std::sin (twoPi * (f * 1.003) * h * t + 0.6);
            }

        // hats: high-passed noise bursts every 0.25 s
        const double ht = std::fmod (t + 0.125, 0.25);
        const float henv = (float) std::exp (-ht * 45.0);
        const float nl = noise (rng), nr = noise (rng);
        const float hatL = (nl - lastNL) * henv * 0.10f, hatR = (nr - lastNR) * henv * 0.10f;
        lastNL = nl; lastNR = nr;

        // air / room: decorrelated pink noise
        const float airL = pink (pinkL, noise (rng)) * 0.05f;
        const float airR = pink (pinkR, noise (rng)) * 0.05f;

        l = (kick * kickGain + bass + padL + hatL + airL) * gain;
        r = (kick * kickGain + bass + padR + hatR * 0.7f + airR) * gain;
        const float drive = 1.6f;   // gentle "mastering" saturation
        l = std::tanh (l * drive) * 0.86f;
        r = std::tanh (r * drive) * 0.86f;
    }
};
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                      : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();

    constexpr double fs = 48000.0;
    constexpr int block = 512;
    PeaceMonitorProcessor proc;
    proc.setPlayConfigDetails (2, 2, fs, block);
    proc.prepareToPlay (fs, block);

    std::unique_ptr<PeaceMonitorEditor> editor (dynamic_cast<PeaceMonitorEditor*> (proc.createEditor()));
    editor->setSize (1280, 720);
    if (auto* sz = std::getenv ("PEACE_SIZE"))   // e.g. "1920x900"
    {
        auto p = juce::StringArray::fromTokens (sz, "x", {});
        if (p.size() == 2) editor->setSize (p[0].getIntValue(), p[1].getIntValue());
    }

    TestMix mix;
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    int sinceTick = 0;

    auto run = [&] (double seconds)
    {
        const int blocks = (int) (seconds * fs / block);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                float l, r;
                mix.next (l, r);
                buffer.setSample (0, i, l);
                buffer.setSample (1, i, r);
            }
            proc.processBlock (buffer, midi);
            sinceTick += block;
            if (sinceTick >= (int) (fs / 30.0))
            {
                sinceTick = 0;
                editor->tick (1.0 / 30.0);
            }
        }
    };

    run (14.0);

    const char* names[] = { "main", "spectrum", "tonal", "stereo", "settings" };
    for (int p = 0; p < 5; ++p)
    {
        editor->showPage (p);
        run (0.5);
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (outDir.getChildFile (juce::String ("peace_monitor_") + names[p] + ".png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    // High-DPI render of the main page
    editor->showPage (0);
    run (0.2);
    {
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os (outDir.getChildFile ("peace_monitor_main@2x.png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    // Guided tour, one image per step (PEACE_TUTORIAL=1)
    if (std::getenv ("PEACE_TUTORIAL") != nullptr)
    {
        for (int s = 0; s < editor->getTutorialSteps(); ++s)
        {
            editor->startTutorial (s);
            run (0.1);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile ("tutorial_" + juce::String (s + 1).paddedLeft ('0', 2) + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }

    // Open the "show in this panel" popup menu (embedded as a child component, so it is
    // captured as part of the editor's own snapshot) to check its look.
    if (auto* sm = std::getenv ("PEACE_MENU"))
    {
        editor->showPage (0);
        run (0.2);
        editor->debugShowSlotMenu (juce::String (sm).getIntValue());
        run (0.2);
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (outDir.getChildFile ("peace_monitor_menu.png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    // Single big meter views (PEACE_SOLO=1): integrated, short-term, momentary and RMS.
    if (std::getenv ("PEACE_SOLO") != nullptr)
    {
        const char* soloNames[] = { "lufs", "rms", "truepeak" };
        const int soloKinds[] = { 0, 3, 4 };
        for (int k = 0; k < 3; ++k)
        {
            editor->showSolo (soloKinds[k]);
            run (0.4);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile (juce::String ("peace_monitor_solo_") + soloNames[k] + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        editor->showSolo (-1);
    }

    // Video frames (PEACE_VIDEO=1): main page and the single RMS meter while the music changes,
    // stops (dither only) and starts again. Frames: video_main_NNNN.png / video_solo_NNNN.png
    if (std::getenv ("PEACE_VIDEO") != nullptr)
    {
        if (std::getenv ("PEACE_VIDEO48") != nullptr)
            proc.getState().getParameter (ParamIDs::rmsScale)->setValueNotifyingHost (1.0f);
        auto film = [&] (const juce::String& prefix, bool soloView)
        {
            editor->showSolo (soloView ? 3 : -1);
            editor->showPage (0);
            const int fps = 30, frames = fps * 12;
            for (int f = 0; f < frames; ++f)
            {
                const double t = (double) f / fps;
                mix.ditherOnly = t >= 6.0 && t < 8.5;                        // "stop" for 2.5 s
                mix.gain = (float) (0.55 + 0.45 * (0.5 + 0.5 * std::sin (t * 1.7)));   // verse / chorus swell
                mix.kickGain = (float) (0.6 + 0.8 * (0.5 + 0.5 * std::sin (t * 4.3 + 1.0)));
                run (1.0 / fps);
                auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream os (outDir.getChildFile (prefix + juce::String (f).paddedLeft ('0', 4) + ".png"));
                os.setPosition (0); os.truncate();
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
        };
        film ("video_main_", false);
        film ("video_solo_", true);
        editor->showSolo (-1);
        mix.ditherOnly = false; mix.gain = 1.0f; mix.kickGain = 1.0f;
    }

    // Toggle demo (PEACE_TOGGLE=1): full view -> RMS alone (bx_meter size) -> full view again.
    // Frames toggle_NNNN.png at the real window size of each moment.
    if (std::getenv ("PEACE_TOGGLE") != nullptr)
    {
        const int fps = 30, frames = fps * 12;
        for (int f = 0; f < frames; ++f)
        {
            const double t = (double) f / fps;
            // LUFS window (2 s - 5 s), back, then True Peak window (7 s - 10 s), back
            if (f == fps * 2)     editor->showSolo (0);
            if (f == fps * 5)     editor->showSolo (-1);
            if (f == fps * 7)     editor->showSolo (4);
            if (f == fps * 10)    editor->showSolo (-1);
            mix.gain = (float) (0.55 + 0.45 * (0.5 + 0.5 * std::sin (t * 1.7)));
            mix.kickGain = (float) (0.6 + 0.8 * (0.5 + 0.5 * std::sin (t * 4.3 + 1.0)));
            run (1.0 / fps);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile ("toggle_" + juce::String (f).paddedLeft ('0', 4) + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        mix.gain = 1.0f; mix.kickGain = 1.0f; mix.ditherOnly = false;
    }

    // Big RMS with Float off (PEACE_FLOAT_OFF=1)
    if (std::getenv ("PEACE_FLOAT_OFF") != nullptr)
    {
        proc.dynFloat = false;
        proc.rmsTargetLine = false;
        editor->showSolo (3);
        run (0.5);
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (outDir.getChildFile ("peace_monitor_solo_rms_float_off.png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        editor->showSolo (-1);
        proc.dynFloat = true;
        proc.rmsTargetLine = true;
    }

    // RMS scale 0 to -48 (PEACE_RMS48=1): big RMS and the main page
    if (std::getenv ("PEACE_RMS48") != nullptr)
    {
        auto* p = proc.getState().getParameter (ParamIDs::rmsScale);
        p->setValueNotifyingHost (1.0f);
        editor->showSolo (3);
        run (0.5);
        {
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile ("peace_monitor_solo_rms_48.png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        editor->showSolo (-1);
        editor->showPage (0);
        run (0.3);
        {
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile ("peace_monitor_main_rms48.png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        p->setValueNotifyingHost (0.0f);
    }

    // Icon check (PEACE_ICONS=1): press each meter's little window icon, report what opened,
    // capture it, then press the "back" icon.
    if (std::getenv ("PEACE_ICONS") != nullptr)
    {
        const char* names[] = { "integrated", "shortterm", "momentary", "rms", "truepeak" };
        for (int k = 0; k < 5; ++k)
        {
            editor->showSolo (-1);
            editor->showPage (0);
            run (0.2);
            const bool clicked = editor->debugClickMeterIcon (k);
            run (0.3);
            std::printf ("icon %-10s clicked=%d -> window kind %d, size %dx%d\n", names[k], (int) clicked,
                         editor->debugSoloKind(), editor->getWidth(), editor->getHeight());
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile (juce::String ("icon_") + names[k] + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        editor->showSolo (-1);
        std::printf ("back -> window kind %d, size %dx%d\n", editor->debugSoloKind(), editor->getWidth(), editor->getHeight());
    }

    // All gold target / limit lines off (PEACE_NOLINES=1): main page + settings
    if (std::getenv ("PEACE_NOLINES") != nullptr)
    {
        proc.lufsTargetLine = false; proc.rmsTargetLine = false; proc.tpLimitLine = false;
        for (int pg : { 0, 4 })
        {
            editor->showPage (pg);
            run (0.3);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (outDir.getChildFile (pg == 0 ? "nolines_main.png" : "nolines_settings.png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        proc.lufsTargetLine = true; proc.rmsTargetLine = true; proc.tpLimitLine = true;
        editor->showPage (0);
    }

    auto& rd = proc.getReadings();
    std::printf ("I %.2f  S %.2f  M %.2f  LRA %.2f  RMS %.2f  TP %.2f/%.2f  corr %.2f  width %.1f\n",
                 rd.integrated.load(), rd.shortTerm.load(), rd.momentary.load(), rd.loudnessRange.load(), rd.rmsStereoDb.load(),
                 pm::gainToDb (rd.truePeakMax[0].load()), pm::gainToDb (rd.truePeakMax[1].load()), rd.correlation.load(), rd.width.load());
    editor = nullptr;
    return 0;
}
