#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>
// MK1's stages by their key palettes, and the colour helpers the looks of the three games share. Only the Remastered
// presentation (Mk5Scanout with a presentation); the game's state and the Original raster never change. Address-only facts
// of MK1 L5.0, recovered locally from the user's ROM; no colour of the ROM is kept here.
namespace mk5look {
enum class Arena : uint8_t { none, courtyard, palace, pit, throne, lair, shrine, tym, pitfloor };   // appended only: the scanout saves the arena's byte; the last two only for mk5art (Read never gives them)
// An arena: a palette held only while it is on screen (the fights, the round's start and end, the attract's demos).
struct Key { uint32_t palette; Arena arena; };
inline constexpr Key kKeys[] = {{0xffe854c0, Arena::courtyard}, {0xffea8d10, Arena::palace}, {0xffe8c440, Arena::pit},
                                {0xffea6dc0, Arena::throne}, {0xffe953f0, Arena::lair}, {0xffe81360, Arena::shrine}};
// The boxes of an art drawn on each page, of a look that is gone: they hold their place in the save state (Mk5LiveVideo).
struct Box {
    int16_t left = 0; uint16_t top = 0, width = 0, height = 0; uint8_t kind = 0; bool flip_x = false, flip_y = false;
    template <class A> friend void Fields(A& a, Box& b) { a(b.left, b.top, b.width, b.height, b.kind, b.flip_x, b.flip_y); }
};
using Boxes = std::array<std::vector<Box>, 2>;

inline unsigned Sum(uint16_t c) { return (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
inline uint32_t Pack(float r, float g, float b) {
    const auto c = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f) + .5f); };
    return c(r) << 16 | c(g) << 8 | c(b);
}
// The arena on screen: pointer(slot), the ROM palette a used slot holds (0: none).
template <class Pointer> Arena Read(Pointer&& pointer) {
    Arena a = Arena::none;
    for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = pointer(s)) for (const Key& k : kKeys) if (p == k.palette) a = k.arena;
    return a;
}
// The sky pen's light against the arena's full sky (RGB555): the game fades the sky on its own pace (FFC98CC0 copies it
// into the palette), not with the scenery's palettes.
inline float SkyFade(uint16_t live, uint16_t full) { const unsigned f = Sum(full); return f ? std::min(1.f, float(Sum(live)) / float(f)) : 1.f; }
}
