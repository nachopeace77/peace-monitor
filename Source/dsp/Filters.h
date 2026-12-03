// Peace Monitor - Peace Audio inc.
// Basic IIR building blocks used by the metering engine.
#pragma once

#include <cmath>

namespace pm
{
constexpr double kPi = 3.14159265358979323846;

/** Transposed direct form II biquad, double precision. */
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }

    void setCoefficients (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    /** RBJ cookbook 2nd order low-pass. */
    void makeLowPass (double fs, double f0, double q) noexcept
    {
        const double w0 = 2.0 * kPi * f0 / fs, c = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        setCoefficients ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
    }

    /** RBJ cookbook 2nd order high-pass. */
    void makeHighPass (double fs, double f0, double q) noexcept
    {
        const double w0 = 2.0 * kPi * f0 / fs, c = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        setCoefficients ((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
    }
};

/** 4th order Linkwitz-Riley section (two cascaded Butterworth biquads). */
struct LR4
{
    Biquad s1, s2;

    void makeLowPass (double fs, double f0) noexcept  { s1.makeLowPass (fs, f0, 0.70710678118654752); s2 = s1; reset(); }
    void makeHighPass (double fs, double f0) noexcept { s1.makeHighPass (fs, f0, 0.70710678118654752); s2 = s1; reset(); }

    /** Updates the coefficients but keeps the filter state (glitch-free retune). */
    void retuneLowPass (double fs, double f0) noexcept  { auto a = s1.z1, b = s1.z2, c = s2.z1, d = s2.z2; makeLowPass (fs, f0);  s1.z1 = a; s1.z2 = b; s2.z1 = c; s2.z2 = d; }
    void retuneHighPass (double fs, double f0) noexcept { auto a = s1.z1, b = s1.z2, c = s2.z1, d = s2.z2; makeHighPass (fs, f0); s1.z1 = a; s1.z2 = b; s2.z1 = c; s2.z2 = d; }

    inline double process (double x) noexcept { return s2.process (s1.process (x)); }
    void reset() noexcept { s1.reset(); s2.reset(); }
};

/** ITU-R BS.1770-4 K-weighting filter (pre-filter + RLB) for any sample rate.
    Coefficients are derived analytically so they match the 48 kHz values of the
    recommendation exactly and stay correct at 44.1, 88.2, 96, 192 kHz, etc. */
struct KWeighting
{
    Biquad shelf, highPass;

    void prepare (double fs) noexcept
    {
        {   // Stage 1: high shelf (+4 dB) modelling the acoustic effect of the head
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K  = std::tan (kPi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.setCoefficients (Vh + Vb * K / Q + K * K, 2.0 * (K * K - Vh), Vh - Vb * K / Q + K * K,
                                   a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
        }
        {   // Stage 2: RLB high-pass
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K  = std::tan (kPi * f0 / fs);
            highPass.setCoefficients (1.0, -2.0, 1.0, 1.0 + K / Q + K * K, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
        }
        reset();
    }

    inline double process (double x) noexcept { return highPass.process (shelf.process (x)); }
    void reset() noexcept { shelf.reset(); highPass.reset(); }
};
} // namespace pm
