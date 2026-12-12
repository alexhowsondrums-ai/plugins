// Tape and tube saturation. Plain C++ so it can be measured. The shapes are generic textbook
// ones (tanh curves, head bump, high-frequency pre-emphasis), not copies of any product.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace toast {
constexpr double pi = 3.14159265358979323846;

struct Filter {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double B0, double B1, double B2, double A0, double A1, double A2) { b0=B0/A0; b1=B1/A0; b2=B2/A0; a1=A1/A0; a2=A2/A0; }
    void highPass1 (double f, double fs) { const double k = std::tan (pi*f/fs); set (1,-1,0,1+k,k-1,0); }
    void lowPass2 (double f, double fs) {
        const double w=2*pi*f/fs,c=std::cos(w),al=std::sin(w)/(2*0.7071);
        set ((1-c)/2,1-c,(1-c)/2,1+al,-2*c,1-al);
    }
    void bell (double f, double q, double dB, double fs) {
        const double A=std::pow(10.0,dB/40),w=2*pi*f/fs,c=std::cos(w),al=std::sin(w)/(2*q);
        set (1+al*A,-2*c,1-al*A,1+al/A,-2*c,1-al/A);
    }
    void shelf (bool high, double f, double dB, double fs) {
        const double A=std::pow(10.0,dB/40),w=2*pi*f/fs,c=std::cos(w),k=std::sin(w)*std::sqrt(2*A),s=high?1.0:-1.0;
        set (A*((A+1)+s*(A-1)*c+k), -2*s*A*((A-1)+s*(A+1)*c), A*((A+1)+s*(A-1)*c-k),
             (A+1)-s*(A-1)*c+k, 2*s*((A-1)-s*(A+1)*c), (A+1)-s*(A-1)*c-k);
    }
    double run (double x) { const double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; }
};

// Magnetic hysteresis (Jiles-Atherton), written from the published equations. Settings chosen so
// level is flat when quiet and compresses when pushed.

struct Params { double Ms = 1.0, a = 0.4, k = 0.01, c = 0.8, alpha = 0.01; };
struct Hysteresis {
    Params p; double M = 0, Hprev = 0, Hd = 0, fs = 192000;
    static double L (double q) { return std::abs (q) < 1e-3 ? q / 3 : 1.0 / std::tanh (q) - 1.0 / q; }
    static double Lp (double q) { if (std::abs (q) < 1e-3) return 1.0 / 3; const double s = std::sinh (q); return 1.0 / (q * q) - 1.0 / (s * s); }
    double slope (double Mc, double H, double Hdot) const {
        const double he = H + p.alpha * Mc, q = he / p.a;
        const double Man = p.Ms * L (q), dMan = p.Ms / p.a * Lp (q);
        const double del = Hdot >= 0 ? 1.0 : -1.0;
        const double Mirr = (Mc - p.c * Man) / (1 - p.c);
        const double dm = (del * (Man - Mirr) > 0) ? 1.0 : 0.0; // irreversible part moves only toward Man
        const double A1 = dm * (Man - Mirr) / (p.k * del);
        double S = (1 - p.c) * A1 + p.c * dMan;
        if (S < 0) S = 0;
        const double d = 1 - p.alpha * S;
        return S / std::max (d, 0.05);
    }
    double chi0() const { const double s = p.c * p.Ms / (3 * p.a); return s / (1 - p.alpha * s); }
    double process (double H) {
        Hd = (H - Hprev) * fs;
        const double h = 1.0 / fs, Hm = 0.5 * (H + Hprev);
        auto f = [&] (double Mc, double Hx) { return slope (Mc, Hx, Hd) * Hd; };
        const double k1 = f (M, Hprev), k2 = f (M + 0.5*h*k1, Hm), k3 = f (M + 0.5*h*k2, Hm), k4 = f (M + h*k3, H);
        M += h / 6 * (k1 + 2*k2 + 2*k3 + k4);
        if (! std::isfinite (M)) M = 0;
        M = std::fmax (-1.5 * p.Ms, std::fmin (1.5 * p.Ms, M));
        Hprev = H; return M;
    }
};

struct Settings {
    bool tapeOn = true, tubeOn = true, fast = false; // fast = 30 ips
    double drive = 3, bias = 5, wow = 0, hiss = 0, triode = 0, pentode = 0, iron = 0; // 0..10
};

class Saturator {
public:
    static constexpr int baseDelay = 48; // samples, set in prepare
    void prepare (double rate) {
        fs = rate; delayLen = (int) (0.006 * fs) + 8;
        for (auto& c : ch) {
            c = {}; c.hyst.fs = fs; c.line.assign ((size_t) delayLen, 0.0);
            c.dc.highPass1 (10, fs); c.dc2.highPass1 (10, fs); c.hissHp.highPass1 (2000, fs);
        }
        centre = 0.002 * fs; set (s);
    }
    int latency() const { return (int) std::round (centre); }
    void set (const Settings& n) {
        s = n;
        for (auto& c : ch) {
            c.preEmph.shelf (true, 5000, 6, fs);  c.deEmph.shelf (true, 5000, -6, fs);
            c.bump.bell (s.fast ? 55 : 85, 0.9, s.fast ? 1.5 : 2.2, fs);
            c.top.lowPass2 (s.fast ? 20000 : 15000, fs);
            c.ironPre.shelf (false, 120, 6, fs);  c.ironPost.shelf (false, 120, -6, fs);
        }
    }
    void process (double* x, int channels) {
        // wow and flutter share one wobble so both channels stay together
        phWow += 2*pi*0.7/fs;  phFlut += 2*pi*9.3/fs;  phDrift += 2*pi*0.13/fs;
        if (phWow > 2*pi) phWow -= 2*pi; if (phFlut > 2*pi) phFlut -= 2*pi; if (phDrift > 2*pi) phDrift -= 2*pi;
        const double amt = s.wow / 10.0;
        const double wobble = amt * (0.0004 * fs * (std::sin (phWow) + 0.4 * std::sin (phDrift)) + 0.00008 * fs * std::sin (phFlut));
        seed = seed * 1664525u + 1013904223u;
        const double noise = ((seed >> 8) / 8388608.0 - 1.0);
        for (int i = 0; i < channels; ++i) {
            auto& c = ch[i];
            double y = x[i];
            if (s.tubeOn) {
                if (s.triode > 0) { // lopsided curve: second harmonic, soft
                    const double d = 1 + s.triode * 0.3, b = 0.4, t = std::tanh (b);
                    y = (std::tanh (d * y + b) - t) / (d * (1 - t * t)) * std::pow (d, 0.45);
                    y = c.dc.run (y);
                }
                if (s.pentode > 0) { // harder, odd-leaning clip
                    const double d = 1 + s.pentode * 0.6;
                    y = std::tanh (d * y * 1.2) / d * std::pow (d, 0.45);
                }
                if (s.iron > 0) { // transformer: lows saturate first
                    const double d = 1 + s.iron * 0.25;
                    y = c.ironPost.run (std::tanh (d * c.ironPre.run (y)) / d * std::pow (d, 0.5));
                }
            }
            if (s.tapeOn) {
                const double d = 0.8 + s.drive * 0.5, hb = (s.bias - 5) * 0.08;
                double t = c.preEmph.run (y);
                t = c.hyst.process (d * t + hb) / (c.hyst.chi0() * d);
                t = c.dc2.run (t);
                t = c.deEmph.run (t);
                t = c.top.run (c.bump.run (t));
                if (s.hiss > 0) t += c.hissHp.run (noise * (i ? 0.9 : 1.0)) * std::pow (10.0, (s.hiss - 10) * 3.0 / 10 * 2) * 0.05;
                y = t;
            }
            // delay line for the wobble (fixed delay when wow is zero)
            c.line[(size_t) c.pos] = y;
            double rd = (double) c.pos - (centre + wobble); while (rd < 0) rd += delayLen;
            const int i0 = (int) rd, i1 = (i0 + 1) % delayLen; const double fr = rd - i0;
            y = c.line[(size_t) (i0 % delayLen)] * (1 - fr) + c.line[(size_t) i1] * fr;
            c.pos = (c.pos + 1) % delayLen;
            x[i] = y;
        }
    }
private:
    struct Channel { Hysteresis hyst; Filter preEmph, deEmph, bump, top, ironPre, ironPost, dc, dc2, hissHp; std::vector<double> line; int pos = 0; } ch[2];
    Settings s; double fs = 96000, centre = 0, phWow = 0, phFlut = 0, phDrift = 0; int delayLen = 600; unsigned seed = 1;
};
} // namespace toast
