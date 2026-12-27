#pragma once
#include <array>
#include <cmath>
#include <cstdint>
namespace mk5audio {
// The Williams A-14733 sound board (MK1) from its chips to the speaker: each one's active low-pass filter, the DAC's coupling
// capacitor and the summing amplifier. Corners, Q and gains follow the board's schematic parts (their list: MAME, PR 17161, whose
// chip levels were estimated from recordings of the board). Runs at 192 kHz, out at 48 kHz.
class A14733 {
public:
    static constexpr uint32_t kRate = 192000;
private:
    struct Second { double b0, b1, b2, a1, a2; };   // digital sections by the bilinear transform, the corner in its place
    static constexpr double kPi = 3.14159265358979323846;
    static Second LowPass(double corner, double q) {
        const double k = 2.0 * kRate, w = k * std::tan(kPi * corner / kRate), a0 = k * k + w * k / q + w * w;
        return {w * w / a0, 2 * w * w / a0, w * w / a0, 2 * (w * w - k * k) / a0, (k * k - w * k / q + w * w) / a0};
    }
    static Second HighPass(double corner) { const double w = std::tan(kPi * corner / kRate); return {1 / (1 + w), -1 / (1 + w), 0, (w - 1) / (w + 1), 0}; }
    static constexpr int kTaps = 81;   // to 48 kHz: a Kaiser window (5.0), a quarter of the band
    struct Parts { std::array<Second, 5> section; std::array<double, kTaps> taps; };
    static const Parts& Board() {
        static const Parts parts = [] {
            Parts p{{LowPass(19369, .9088), HighPass(.318), LowPass(14288, .6971), LowPass(3442, 3.541), LowPass(1791, .7795)}, {}};   // FM; DAC, two; ADPCM, two
            const auto bessel = [](double x) { double sum = 1, term = 1; for (int k = 1; k < 30; ++k) { term *= x / 2 / k; sum += term * term; } return sum; };
            double all = 0;
            for (int n = 0; n < kTaps; ++n) {
                const double t = n - kTaps / 2, u = 2.0 * n / (kTaps - 1) - 1;
                all += p.taps[size_t(n)] = (t == 0 ? .25 : std::sin(kPi * t / 4) / (kPi * t)) * bessel(5 * std::sqrt(1 - u * u));
            }
            for (auto& t : p.taps) t /= all;
            return p;
        }();
        return parts;
    }
    std::array<std::array<double, 2>, 5> held{};
    std::array<double, kTaps> line{};
    uint64_t ticks = 0;
    template <class A> friend void Fields(A& a, A14733& f) { a(f.held, f.line, f.ticks); }
    double Run(size_t n, double x) {
        const Second& s = Board().section[n]; auto& z = held[n]; const double y = s.b0 * x + z[0];
        z[0] = s.b1 * x - s.a1 * y + z[1]; z[1] = s.b2 * x - s.a2 * y; return y;
    }
public:
    // One step of the three chips, in 16-bit units: the FM's two channels added, the DAC around its middle, the ADPCM halved.
    void Push(double fm, double dac, double oki) {
        if (!ticks) held[1][0] = -Board().section[1].b0 * dac;   // the coupling capacitor starts charged: no thump
        line[size_t(ticks++ % kTaps)] = Run(0, fm) * .156 + Run(2, Run(1, dac)) * .135 - Run(4, Run(3, oki)) * .150;   // the ADPCM's two stages do not invert, the others' do
    }
    double Sample() const {
        double sum = 0; const auto& taps = Board().taps;
        for (size_t n = 0; n < kTaps; ++n) sum += taps[n] * line[size_t((ticks + n) % kTaps)];
        return sum;
    }
};
}
