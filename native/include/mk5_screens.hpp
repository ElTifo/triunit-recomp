#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>
// The Remastered's screens between the fights that had no look of their own (01/01/2027, the user's picks): a painted
// background under the arcade's own letters and pictures. The window paints them as one more stage (mk5_stage_gpu.hpp's
// DrawScreen, mk5_screens_shader.hpp); without a GPU the arcade's own shows. Presentation only, not state.
namespace mk5screens {
inline constexpr unsigned kArena2 = 34, kArena3 = 35;   // after every stage: MK2's screens, MK3's
enum Screen : unsigned { kNone, kPresents, kKontinues, kSound, kInitials, kFilm };   // the shader's numbers
inline constexpr bool Is(unsigned arena) { return arena == kArena2 || arena == kArena3; }

// The emblem of MK2's own attract (mk2select::kEmblem), its dark parts, as the program draws it.
inline constexpr unsigned kShapeWide = 276, kShapeHigh = 240;
struct Shape { std::vector<uint8_t> dark = std::vector<uint8_t>(size_t(kShapeWide) * kShapeHigh); };

// The noise of the approved sheets, number for number: PCG64 seeded as numpy's default_rng (SeedSequence), so the clouds
// and the marble's veins fall where the user saw them.
class Random {
    struct Wide { uint64_t high, low; };
    Wide state_{}, step_{};
    static Wide Add(Wide a, Wide b) { const uint64_t low = a.low + b.low; return {a.high + b.high + (low < a.low), low}; }
    static Wide Times(Wide a, Wide b) {
        const uint64_t a0 = a.low & 0xffffffff, a1 = a.low >> 32, b0 = b.low & 0xffffffff, b1 = b.low >> 32;
        const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, mid = (p00 >> 32) + (p01 & 0xffffffff) + (p10 & 0xffffffff);
        return {a1 * b1 + (p01 >> 32) + (p10 >> 32) + (mid >> 32) + a.high * b.low + a.low * b.high, a.low * b.low};
    }
    void Step() { state_ = Add(Times(state_, {0x2360ED051FC65DA4ull, 0x4385DF649FCCF645ull}), step_); }
public:
    explicit Random(uint32_t seed) {
        uint32_t hash = 0x43b0d7e5; std::array<uint32_t, 4> pool{};
        const auto mixed = [&](uint32_t v) { v ^= hash; hash *= 0x931e8875; v *= hash; return v ^ v >> 16; };
        for (unsigned i = 0; i < 4; ++i) pool[i] = mixed(i ? 0 : seed);
        for (unsigned from = 0; from < 4; ++from) for (unsigned to = 0; to < 4; ++to) if (from != to) {
            const uint32_t r = 0xca01f9ddu * pool[to] - 0x4973f715u * mixed(pool[from]); pool[to] = r ^ r >> 16;
        }
        std::array<uint64_t, 4> word{}; hash = 0x8b51f9dd;
        for (unsigned i = 0; i < 8; ++i) { uint32_t v = pool[i % 4] ^ hash; hash *= 0x58f38ded; v *= hash; v ^= v >> 16; word[i / 2] |= uint64_t(v) << (32 * (i % 2)); }
        step_ = {word[2] << 1 | word[3] >> 63, word[3] << 1 | 1}; Step(); state_ = Add(state_, {word[0], word[1]}); Step();
    }
    double Next() {
        Step(); const uint64_t v = state_.high ^ state_.low; const unsigned turn = unsigned(state_.high >> 58);
        return double((turn ? v >> turn | v << (64 - turn) : v) >> 11) / 9007199254740992.0;
    }
};

// What the shader reads: the noises' lattices, 16 bits a value in red and green, and the emblem. Its first row says where each is.
struct Atlas {
    unsigned width = 0, height = 0; std::vector<uint32_t> pixels; size_t shape = 0;
    void Put(const Shape& s) { for (size_t i = 0; i < s.dark.size(); ++i) pixels[shape + i / kShapeWide * width + i % kShapeWide] = s.dark[i] ? 0xffffff00u : 0xff000000u; }
};
struct Noise { uint32_t seed; float cell; unsigned octaves; float across = 1, down = 1; };
inline constexpr Noise kNoise2[] = {{52, 520, 4}, {53, 520, 4}, {47, 560, 8, 1.5f, .8f}, {49, 360, 7, 1.7f, .8f},   // the clouds
    {33, 420, 3}, {34, 46, 6, 1.5f, 1}, {57, 420, 3}, {58, 46, 6, 1.5f, 1}, {58, 420, 3}, {59, 46, 6, 1.5f, 1}};    // the slate: broad, fine
inline constexpr Noise kNoise3[] = {{182, 363, 8}, {183, 363, 8}, {184, 148.5f, 6}, {185, 264, 5}, {202, 165, 8}, {203, 165, 8}, {204, 67.5f, 6}, {205, 120, 5}, {97, 500, 5}};   // the marble
inline constexpr Noise kPoints3[] = {{181, 330, 56}, {201, 150, 273}};   // its net: seed, cell, points
inline Atlas Build(unsigned arena) {
    constexpr unsigned kWide = 4096; constexpr float kW = 2560, kH = 1440;
    Atlas a{kWide, 1, std::vector<uint32_t>(kWide)};
    unsigned x = 0, y = 1, deep = 0, n = 0;
    const auto place = [&](unsigned w, unsigned h) {   // the next free place, its entry written
        if (x + w > kWide) { x = 0; y += deep; deep = 0; }
        const auto pair = [](unsigned p, unsigned q) { return (p & 255) << 16 | (p >> 8) << 8 | (q & 255) | (q >> 8) << 24; };
        a.pixels[2 * n] = pair(x, y); a.pixels[2 * n + 1] = pair(w, h); ++n;
        deep = std::max(deep, h); a.height = std::max(a.height, y + deep); a.pixels.resize(size_t(kWide) * a.height);
        const size_t at = size_t(y) * kWide + x; x += w; return at;
    };
    const auto value = [](double v) { const unsigned u = unsigned(std::clamp(v, 0., 1.) * 65535 + .5); return 0xff000000u | (u >> 8) << 16 | (u & 255) << 8; };
    const auto noises = [&](const Noise* from, size_t count) {
        for (size_t k = 0; k < count; ++k) {
            Random random(from[k].seed); float c = from[k].cell;
            for (unsigned o = 0; o < from[k].octaves; ++o) {
                const unsigned w = unsigned(kW / (c * from[k].across)) + 5, h = unsigned(kH / (c * from[k].down)) + 5; const size_t at = place(w, h);
                for (unsigned j = 0; j < h; ++j) for (unsigned i = 0; i < w; ++i) a.pixels[at + size_t(j) * kWide + i] = value(random.Next());
                c /= 2; if (c < 1.5f) break;
            }
        }
    };
    if (arena == kArena2) {
        noises(kNoise2, std::size(kNoise2));
        a.shape = place(kShapeWide, kShapeHigh);
    } else {
        noises(kNoise3, std::size(kNoise3));
        for (const auto& net : kPoints3) {   // for each of the picture's 48 x 32 parts, the twelve points its nearest two can be among
            Random random(net.seed); const unsigned n = net.octaves; std::vector<double> at(2 * size_t(n)); for (auto& v : at) v = random.Next();
            const size_t to = place(48 * 12, 32); const double across = (kW + 4 * net.cell) / 1.8, down = kH + 4 * net.cell;
            for (unsigned j = 0; j < 32; ++j) for (unsigned i = 0; i < 48; ++i) {
                std::vector<std::pair<double, unsigned>> close(n);
                for (unsigned k = 0; k < n; ++k) close[k] = {std::hypot(std::max(0., std::abs(at[k] * 48 - i - .5) - .5) / 48 * across, std::max(0., std::abs(at[n + k] * 32 - j - .5) - .5) / 32 * down), k};
                std::partial_sort(close.begin(), close.begin() + 12, close.end());
                for (unsigned k = 0; k < 12; ++k) { const auto word = [&](double v) { return unsigned(v * 65535 + .5); }; const unsigned x = word(at[close[k].second]), y = word(at[n + close[k].second]);
                    a.pixels[to + size_t(j) * kWide + i * 12 + k] = (x & 255) << 16 | (x >> 8) << 8 | (y & 255) | (y >> 8) << 24; }
            }
        }
    }
    return a;
}
// What a game's scanout follows: the screen its palettes name, its fade (256ths), and how long it has been on.
struct Follow {
    unsigned screen = kNone, light = 256; uint64_t since = 0; bool open = false;
    unsigned next = kNone, fade = 256; std::vector<uint32_t> page; uint64_t last = 0;   // the last reading; its page, and the frame that one was last read on
    void Read(unsigned which, unsigned shade) { next = which; fade = std::min(shade, 256u); }
    // Whether the finished frame holds it: its palettes come before its page, and go two frames before it does (then it stays, while
    // the page is the same). kLeast, kMost: the pixels it draws; the letters alone on the first two, whose
    // palette other pages have too.
    bool See(const std::vector<uint32_t>& shown, uint64_t frame) {
        constexpr unsigned kLeast[] = {0, 1000, 500, 90000, 60000, 12000}, kMost[] = {0, 8000, 3000, ~0u, ~0u, ~0u};
        if (!next && !open) { screen = kNone; return false; }
        const unsigned lit = unsigned(std::count_if(shown.begin(), shown.end(), [](uint32_t c) { return (c & 0xffffff) > 0x30; }));
        if (open && next != screen && frame - last < 8 && lit >= kLeast[screen] && shown == page) return true;
        if (next != screen) open = false;
        screen = next; light = fade;
        if (!screen || lit > kMost[screen] || (lit < kLeast[screen] && light > 32)) return open = false;
        if (!open || frame < since) since = frame;   // earlier: a state was loaded
        page = shown; last = frame; return open = true;
    }
};
}  // namespace mk5screens
