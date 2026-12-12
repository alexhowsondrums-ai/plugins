// Filters and EQ. Plain C++ so it can be measured without a DAW.
#pragma once
#include <algorithm>
#include <cmath>

namespace strip {

constexpr double pi = 3.14159265358979323846;

struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

struct State {
    double z1 = 0, z2 = 0;
    double run (const Coeffs& c, double x) {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

inline Coeffs norm (double b0, double b1, double b2, double a0, double a1, double a2) {
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}
inline double safe (double f, double fs) { return std::min (f, fs * 0.47); }

inline Coeffs highPass (double f, double q, double fs) {
    const double w = 2 * pi * safe (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    return norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
inline Coeffs lowPass (double f, double q, double fs) {
    const double w = 2 * pi * safe (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
    return norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
inline Coeffs firstOrderHighPass (double f, double fs) {
    const double k = std::tan (pi * safe (f, fs) / fs);
    return norm (1, -1, 0, 1 + k, k - 1, 0);
}
inline Coeffs bell (double f, double q, double dB, double fs) {
    const double A = std::pow (10.0, dB / 40), w = 2 * pi * safe (f, fs) / fs;
    const double c = std::cos (w), al = std::sin (w) / (2 * q);
    return norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
// slope 1 = no overshoot (E curves); above 1 the shelf overshoots near its corner (G curves)
inline Coeffs shelf (bool high, double f, double dB, double fs, double slope = 1.0) {
    const double A = std::pow (10.0, dB / 40), w = 2 * pi * safe (f, fs) / fs;
    const double c = std::cos (w), k = std::sqrt (A) * std::sin (w) * std::sqrt (std::max (0.01, (A + 1 / A) * (1 / slope - 1) + 2));
    const double s = high ? 1.0 : -1.0;
    return norm (A * ((A + 1) + s * (A - 1) * c + k),
                 -2 * s * A * ((A - 1) + s * (A + 1) * c),
                 A * ((A + 1) + s * (A - 1) * c - k),
                 (A + 1) - s * (A - 1) * c + k,
                 2 * s * ((A - 1) - s * (A + 1) * c),
                 (A + 1) - s * (A - 1) * c - k);
}

struct Settings {
    bool hpOn = false, lpOn = false, eqOn = true, lfBell = false, hfBell = false, eMode = true;
    double hpFreq = 80, lpFreq = 18000;
    double lfGain = 0, lfFreq = 100;
    double lmGain = 0, lmFreq = 600, lmQ = 1.2;
    double hmGain = 0, hmFreq = 3000, hmQ = 1.2;
    double hfGain = 0, hfFreq = 8000;
};

// Order: high-pass (2 stages), low-pass, LF, LMF, HMF, HF
struct Chain {
    static constexpr int stages = 7;
    Coeffs c[stages];
    State s[2][stages];

    void update (const Settings& p, double fs) {
        for (auto& x : c) x = {};
        if (p.hpOn) { c[0] = firstOrderHighPass (p.hpFreq, fs); c[1] = highPass (p.hpFreq, 1.0, fs); } // 18 dB/oct
        if (p.lpOn) c[2] = lowPass (p.lpFreq, 0.70710678, fs);                                         // 12 dB/oct
        if (p.eqOn) {
            // G curves: shelves overshoot and the mid bands narrow as gain grows. E curves: neither.
            const double sl = p.eMode ? 1.0 : 1.6;
            auto q = [&p] (double base, double gain) { return p.eMode ? base : base * (1 + std::abs (gain) * 0.04); };
            c[3] = p.lfBell ? bell (p.lfFreq, 0.9, p.lfGain, fs) : shelf (false, p.lfFreq, p.lfGain, fs, sl);
            c[4] = bell (p.lmFreq, q (p.lmQ, p.lmGain), p.lmGain, fs);
            c[5] = bell (p.hmFreq, q (p.hmQ, p.hmGain), p.hmGain, fs);
            c[6] = p.hfBell ? bell (p.hfFreq, 0.9, p.hfGain, fs) : shelf (true, p.hfFreq, p.hfGain, fs, sl);
        }
    }
    double run (int ch, double x) {
        for (int i = 0; i < stages; ++i) x = s[ch][i].run (c[i], x);
        return x;
    }
    void reset() { for (auto& ch : s) for (auto& st : ch) st = {}; }
};

} // namespace strip
