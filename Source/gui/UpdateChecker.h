// Peace Monitor - Peace Audio Labs
// Update notice: asks GitHub (anonymously) which is the latest published release and, if it is
// newer than this build, lets the editor show a "new version available" link to the installer.
// Runs on a background thread owned by the editor and stopped when the editor closes
// (nothing static that would outlive the plugin window).
#pragma once

#include <JuceHeader.h>

namespace updates
{
inline constexpr const char* latestReleaseApi = "https://api.github.com/repos/nachopeace77/peace-monitor/releases/latest";
inline constexpr const char* releasesPage     = "https://github.com/nachopeace77/peace-monitor/releases/latest";

struct Info
{
    bool ok = false;          // the check completed
    bool newer = false;       // latest > this build
    juce::String latest;      // e.g. "1.3.0"
    juce::String url;         // installer for this OS, or the release page
};

/** Compares "1.10.2" style versions (a leading 'v' is ignored). Returns <0, 0 or >0. */
inline int compareVersions (juce::String a, juce::String b)
{
    a = a.trim().trimCharactersAtStart ("vV");
    b = b.trim().trimCharactersAtStart ("vV");
    auto ta = juce::StringArray::fromTokens (a, ".", {});
    auto tb = juce::StringArray::fromTokens (b, ".", {});
    for (int i = 0; i < juce::jmax (ta.size(), tb.size()); ++i)
    {
        const int x = i < ta.size() ? ta[i].getIntValue() : 0;
        const int y = i < tb.size() ? tb[i].getIntValue() : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

/** Per-user settings shared by every Peace Monitor instance. */
inline juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName     = "Peace Monitor";
    o.folderName          = "Peace Audio Labs";
    o.filenameSuffix      = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

/** File name ending of the installer for the platform this build runs on. */
inline juce::String installerSuffix()
{
   #if JUCE_MAC
    return "-macOS-Installer.pkg";
   #elif JUCE_WINDOWS
    return "-Windows-Installer.exe";
   #else
    return {};
   #endif
}

class Checker final : private juce::Thread
{
public:
    Checker() : juce::Thread ("Peace Monitor update check") {}
    ~Checker() override { stopThread (8000); }

    /** Starts a check; the callback is called later on the message thread. */
    void check (std::function<void (Info)> onDone)
    {
        if (isThreadRunning()) return;
        callback = std::move (onDone);
        startThread (juce::Thread::Priority::low);
    }

private:
    void run() override
    {
        Info info;
        const juce::String headers = juce::String ("Accept: application/vnd.github+json\r\nUser-Agent: PeaceMonitor/")
                                     + JucePlugin_VersionString;
        auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                           .withConnectionTimeoutMs (5000)
                           .withExtraHeaders (headers);

        if (auto stream = juce::URL (latestReleaseApi).createInputStream (options))
        {
            const auto text = stream->readEntireStreamAsString();
            if (threadShouldExit()) return;

            const auto json = juce::JSON::parse (text);
            const auto tag = json.getProperty ("tag_name", {}).toString();
            if (tag.isNotEmpty())
            {
                info.ok = true;
                info.latest = tag.trimCharactersAtStart ("vV");
                info.newer = compareVersions (info.latest, JucePlugin_VersionString) > 0;
                info.url = json.getProperty ("html_url", releasesPage).toString();

                const auto suffix = installerSuffix();
                if (auto* assets = json.getProperty ("assets", {}).getArray(); assets != nullptr && suffix.isNotEmpty())
                    for (auto& a : *assets)
                        if (a.getProperty ("name", {}).toString().endsWithIgnoreCase (suffix))
                            info.url = a.getProperty ("browser_download_url", info.url).toString();
            }
        }

        if (threadShouldExit()) return;
        juce::MessageManager::callAsync ([cb = callback, info] { if (cb) cb (info); });
    }

    std::function<void (Info)> callback;
};
} // namespace updates
