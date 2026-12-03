// Peace Monitor - Peace Audio inc.
// Loudness targets per platform and tonal-balance / loudness references per genre.
#pragma once

#include <array>

namespace pm
{
struct PlatformTarget
{
    const char* name;
    float lufs;        // integrated target
    float truePeak;    // dBTP ceiling
};

// Commonly published normalisation / delivery references (2026). "Custom" uses the user values.
inline constexpr std::array<PlatformTarget, 11> kPlatforms {{
    { "Spotify",            -14.0f, -1.0f },
    { "Apple Music",        -16.0f, -1.0f },
    { "YouTube",            -14.0f, -1.0f },
    { "Amazon Music",       -14.0f, -1.0f },
    { "TIDAL",              -14.0f, -1.0f },
    { "Deezer",             -15.0f, -1.0f },
    { "Podcast",            -16.0f, -1.0f },
    { "EBU R128 Broadcast", -23.0f, -1.0f },
    { "ATSC A/85",          -24.0f, -2.0f },
    { "Club / CD Loud",      -9.0f, -0.3f },
    { "Custom",             -14.0f, -1.0f },
}};
inline constexpr int kCustomPlatformIndex = 10;

/** Tonal balance target, expressed on a spectrum tilted +4.5 dB/oct around 1 kHz
    (which makes a typical commercial master look roughly flat) and normalised so the
    200 Hz - 5 kHz region averages 0 dB. Values are practical, approximate references
    derived from typical commercial masters of each style - not absolute rules. */
inline constexpr std::array<float, 11> kTonalFreqs { 20.f, 40.f, 80.f, 160.f, 320.f, 640.f, 1250.f, 2500.f, 5000.f, 10000.f, 20000.f };
inline constexpr std::array<float, 11> kTonalTolerance { 6.f, 4.5f, 3.5f, 3.f, 3.f, 3.f, 3.f, 3.f, 3.f, 3.5f, 6.f };

struct GenreReference
{
    const char* name;
    std::array<float, 11> curve;
    float lufsLow, lufsHigh;   // typical integrated loudness of released masters
    float lraLow, lraHigh;     // typical loudness range
};

inline constexpr std::array<GenreReference, 8> kGenres {{
    { "Pop",               { -12.f, -2.f,  1.0f, 0.0f, -1.0f, -1.0f,  0.0f,  0.0f,  0.0f, -1.5f,  -8.f }, -10.f, -7.f, 4.f,  8.f },
    { "Hip-Hop / Trap",    {  -6.f,  3.f,  4.0f, 1.0f, -1.0f, -2.0f, -1.0f, -0.5f,  0.0f, -1.5f,  -8.f },  -9.f, -6.f, 3.f,  7.f },
    { "EDM / Electronic",  {  -8.f,  2.f,  3.0f, 0.5f, -1.0f, -1.5f, -1.0f,  0.0f,  0.5f,  0.0f,  -6.f },  -8.f, -5.f, 3.f,  6.f },
    { "Rock / Metal",      { -16.f, -5.f, -1.0f, 0.5f,  0.0f,  0.0f,  0.5f,  0.5f,  0.0f, -2.0f, -10.f },  -9.f, -6.f, 3.f,  7.f },
    { "Reggaeton / Latin", {  -9.f,  2.f,  3.0f, 0.5f, -1.0f, -1.5f, -0.5f,  0.0f,  0.0f, -1.0f,  -8.f },  -8.f, -5.f, 3.f,  6.f },
    { "R&B / Soul",        { -11.f,  0.f,  2.0f, 0.5f, -0.5f, -1.0f, -0.5f, -0.5f, -0.5f, -2.0f,  -9.f }, -11.f, -8.f, 4.f,  8.f },
    { "Acoustic / Jazz",   { -18.f, -7.f, -2.0f, 0.0f,  0.5f,  0.5f,  0.0f, -0.5f, -1.0f, -3.0f, -11.f }, -16.f,-11.f, 6.f, 12.f },
    { "Orchestral / Film", { -16.f, -6.f, -2.0f, 0.0f,  0.5f,  0.5f,  0.0f, -1.0f, -2.0f, -4.0f, -12.f }, -20.f,-14.f, 8.f, 18.f },
}};
} // namespace pm
