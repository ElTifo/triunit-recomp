// Remastered floor blood of MK1 (mk5_live_video.cpp) and MK2 (mk2_video.hpp) through the program's palette fades.
// The stains keep fixed colours (MK1: the ROM's splash palette; MK2: the colours of the splash's slot at the keep),
// while the fades (the screen fading to black between rounds, the arena darkening behind a finishing move) rewrite only
// the palette. Each stain pixel keeps the pen of the video RAM word it first covered (bit 15 set) and that pen's
// brightness then (Sum, through the palette of that draw); the scanout adds, for every stain pixel shown, the
// brightness of that same pen through the palette of its line (Cover), and dims every stain of the frame by now / then,
// never above 1. Without a palette change the ratio is 1 and the colours are the kept ones, exactly, whatever the
// program draws under the stain later (fighter shadows: MK1 draws them before the blood pass); the read-only probes of
// 19/11/2026 showed that measuring the pens under the stain each frame dims them in plain fighting.
#pragma once
#include <array>
#include <cstdint>

namespace mk5blood {
inline unsigned Sum(uint16_t c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
// A stain colour once its floor went from brightness `then` to `now` (Sums).
inline uint16_t Dim(uint16_t c, uint64_t now, uint64_t then) {
    if (now >= then) return c;
    const auto ch = [&](unsigned v) { return uint16_t((v * now + then / 2) / then); };
    return uint16_t(ch(c >> 10 & 31) << 10 | ch(c >> 5 & 31) << 5 | ch(c & 31));
}
// The same on a colour expanded from RGB555 as (v << 3) | (v >> 2), the bits above RGB kept (v = e >> 3, exactly).
inline uint32_t DimExpanded(uint32_t rgb, uint64_t now, uint64_t then) {
    if (now >= then) return rgb;
    const auto c = Dim(uint16_t((rgb >> 19 & 31) << 10 | (rgb >> 11 & 31) << 5 | (rgb >> 3 & 31)), now, then);
    const auto e = [](unsigned v) { return (v << 3) | (v >> 2); };
    return (rgb & 0xff000000u) | e(c >> 10 & 31) << 16 | e(c >> 5 & 31) << 8 | e(c & 31);
}
// The blood in the air over a painted stage: the arcade's bright reds as the wet blood of that stage's floor (kPasses' gore(),
// measured on it: half its pixels under 53, its brightest tenth over 107), its lights kept, fainter. An RGB555 colour in and out.
inline uint16_t Wet(uint16_t c) {
    const unsigned r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
    const auto to = [](unsigned v) { return uint16_t(v > 7936 ? 31 : (v + 128) >> 8); };
    return uint16_t(to(r * 132 + g * 84) << 10 | to(r * 10 + g * 62) << 5 | to(r * 11 + b * 60));
}
// The blood's palettes in the program. MK2: a blow's burst and drops, the uppercut's, a finishing move's; MK3: of every blow and finishing move.
inline constexpr uint32_t kMk2[] = {0xffaf2930, 0xffaf2a40, 0xffaf2b40}, kMk3 = 0xffccb020;
// The palettes of a page's blood by slot, 256 colours each.
struct Slots {
    std::array<uint8_t, 128> on{};
    static uint16_t Booked(bool blood, uint16_t c) { return blood ? Wet(c) : c; }   // a pen of the wide layer's kept palettes
    uint16_t operator()(uint16_t pen, const uint16_t* palette) const { const uint16_t c = palette[pen & 0x7fff]; return on[pen >> 8 & 127] ? Wet(c) : c; }
};
inline constexpr uint16_t kTaken = 0x8000;   // a floor pen kept by a stain pixel (pen | kTaken; 0 = none yet)
// One frame of stains: the floor pens they first covered, through the palette now and at their references.
struct Shade {
    uint64_t now = 0, then = 0;
    void Cover(uint16_t pen, uint8_t sum, const uint16_t* palette) {
        if (!(pen & kTaken)) return;
        now += Sum(palette[pen & 0x7fff]); then += sum;
    }
    uint32_t Apply(uint32_t rgb) const { return DimExpanded(rgb, now, then); }
    // The dimming as a factor of 256 (256: none; the 8x stains, mk5draw::Frame::stain_shade).
    uint16_t Factor() const { return now >= then ? 256 : uint16_t(now * 256 / then); }
    template<class A> friend void Fields(A& a, Shade& s) { a(s.now, s.then); }
};
} // namespace mk5blood
