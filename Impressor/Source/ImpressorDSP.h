// Compressor core, plain C++ so it can be measured. Control ranges follow the published
// Distressor figures; knee widths, drive amounts and release shapes are our own estimates.
#pragma once
#include <algorithm>
#include <cmath>

namespace impressor {
constexpr double pi = 3.14159265358979323846;
constexpr double thresholdDb = -18.0; // fixed: the input knob pushes the signal into it

struct Curve { double ratio, knee; };
//                       1:1       2:1      3:1      4:1      6:1     10 opto   20:1      smash
inline const Curve curves[] = { {1,0}, {2,30}, {3,20}, {4,12}, {6,6}, {10,8}, {20,3}, {1000,1} };
constexpr int opto = 5, smash = 7;

// How many dB to turn down for a given level (positive number)
// ks widens or narrows the knee: on the gentle ratios, slower attack and release give a longer knee.
inline double reduction (double levelDb, int ratio, double ks = 1.0) {
    auto c = curves[ratio];
    c.knee *= ks;
    const double over = levelDb - thresholdDb, slope = 1.0 - 1.0 / c.ratio;
    if (c.knee > 0 && std::abs (over) < c.knee / 2) return slope * std::pow (over + c.knee / 2, 2) / (2 * c.knee);
    return over > 0 ? slope * over : 0.0;
}
inline double attackMs (double knob)  { return 0.05 * std::pow (30.0 / 0.05, knob / 10); }   // 50 us to 30 ms
inline double releaseMs (double knob) { return 50.0 * std::pow (3500.0 / 50.0, knob / 10); } // 50 ms to 3.5 s

struct Filter { // one biquad
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void highPass1 (double f, double fs) { const double k = std::tan (pi * f / fs); set (1, -1, 0, 1 + k, k - 1, 0); }
    void highPass2 (double f, double q, double fs) {
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bell (double f, double q, double dB, double fs) {
        const double A = std::pow (10.0, dB / 40), w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    double run (double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Settings {
    int ratio = 4;
    double attack = 5, release = 5;
    bool detHp = false, detBand = false, audioHp = false, warm2 = false, warm3 = false;
};

class Compressor {
public:
    void prepare (double rate) {
        fs = rate; fast = slow = 0;
        for (auto& c : ch) {
            c = {};
            c.detHp.highPass1 (100, fs);                // 6 dB/oct at 100 Hz
            c.detBand.bell (6000, 1.0, 8, fs);          // push the detector at 6 kHz
            c.hp1.highPass1 (80 / 1.3227, fs);          // 18 dB/oct Bessel, 80 Hz
            c.hp2.highPass2 (80 / 1.4476, 0.691, fs);
            c.dc.highPass1 (8, fs);
        }
        set (s);
    }
    void set (const Settings& n) {
        s = n;
        auto k = [this] (double ms) { return std::exp (-1.0 / (ms * 0.001 * fs)); };
        const bool o = s.ratio == opto;
        aCo = k (attackMs (s.attack) * (o ? 3 : 1));
        rCo = k (releaseMs (s.release));
        slowUp = k (o ? 600 : 250);
        slowDown = k (o ? 1500 + 1850 * s.release : releaseMs (s.release) * 3); // opto tail up to 20 s
    }
    // Processes one stereo (or mono) frame in place. Both channels share one gain.
    void process (double* x, int channels) {
        double level = 0;
        for (int i = 0; i < channels; ++i) {
            double d = x[i];
            if (s.detHp)   d = ch[i].detHp.run (d);
            if (s.detBand) d = ch[i].detBand.run (d);
            level = std::max (level, std::abs (d));
        }
        const double ks = s.ratio <= 3 ? 1.0 + 0.1 * ((s.attack + s.release) / 2 - 5) : 1.0;
        const double want = reduction (20 * std::log10 (level + 1e-9), s.ratio, ks);
        const double co = want > fast ? aCo : rCo;
        fast = co * fast + (1 - co) * want;
        // a second, slower store that fills on long squashes and empties lazily
        const double sc = fast > slow ? slowUp : slowDown;
        slow = sc * slow + (1 - sc) * fast;
        gr = (s.ratio == opto || s.ratio == smash) ? std::max (fast, 0.8 * slow) : fast;
        const double g = std::pow (10.0, -gr / 20);

        for (int i = 0; i < channels; ++i) {
            double y = x[i] * g;
            if (s.audioHp) y = ch[i].hp2.run (ch[i].hp1.run (y));
            if (s.warm2 || s.warm3) {
                // Small polynomial, scaled so distortion lands in the manual's published ranges:
                // Dist 2 about 0.05% to 3%, Dist 3 about 0.1% to 20%. It grows as gain reduction deepens.
                const double g = std::min (gr, 20.0);
                const double a2 = s.warm3 ? 0.5 * (0.01 + 0.0073 * g) : (0.01 + 0.0073 * g);
                const double a3 = s.warm3 ? 0.4 + 0.6 * g : 0.0;
                const double v = a2 * y * y + a3 * y * y * y, L = 0.5;
                y += L * std::tanh (v / L);
                y = ch[i].dc.run (y);
            }
            x[i] = y;
        }
    }
    double gainReduction() const { return gr; }
private:
    struct Channel { Filter detHp, detBand, hp1, hp2, dc; } ch[2];
    Settings s;
    double fs = 96000, aCo = 0, rCo = 0, slowUp = 0, slowDown = 0, fast = 0, slow = 0, gr = 0;
};
} // namespace impressor
