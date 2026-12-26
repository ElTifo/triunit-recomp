#pragma once
#include <atomic>
#include <initializer_list>
#include "mk5_look.hpp"
#include "mk5_draw_record.hpp"
// The three games' emissives, and what the HUD's pens (mk5_hud_pens.hpp) share with them. The stages' looks by pen left (MK2's on
// 25/12/2026, MK3's on the 26th): the window paints the stages (mk2_art.hpp, mk3_art.hpp).
// A pixel's class comes from its pen, the ROM palette its slot holds and its colour index, under the arena's key palette
// (address-only facts of MK1 L5.0, MK2 L3.1 and MK3 1.0, recovered locally from the user's ROM by the phase 0 probe; no colour
// of the ROM is kept here). Presentation only: the game's state and the raster never change.
namespace mk5look23 {
using mk5look::Pack;
using mk5look::Sum;
enum class Look : uint8_t { none, pit2, wasteland, coliseum, ember, street, sunset, graveyard, tower, armory,
                            shrine, pit1, lair1, portal, skulls, temple, church, chamber, vortex, any, forest };   // from shrine: the emissives' arenas (kEmitKeys*); any: every arena (mk5_projectiles.hpp); in this order: MK3's save states keep the number
enum Class : uint8_t { kPlain, kEmit };
struct Key { uint32_t palette; Look look; };
struct Rule { Look look; uint32_t palette; Class cls; uint64_t indices; };   // indices: a mask over 0..63 (0: every index)
constexpr uint64_t Bits(std::initializer_list<int> list) { uint64_t m = 0; for (const int i : list) m |= uint64_t(1) << i; return m; }
constexpr uint64_t Span(int from, int to) { uint64_t m = 0; for (int i = from; i <= to; ++i) m |= uint64_t(1) << i; return m; }

inline constexpr uint32_t kClear2 = 0xffafe5a0;   // MK2's slot 0's palette
inline constexpr uint32_t kClear3 = 0xffcd43d0;   // MK3's

// The emissives (approved by the user on HDR sheets, 08/12/2026; docs: the plan of 2026-12-08): the scenery pens that
// glow (moons, lava, fire, torches, candles, stained glass, the vortex, the portal) rise above paper white in the HDR
// ARCADE pass, Original and Remastered (a pen's slot ROM palette and index under the arena's key, address-only, no colour of the ROM); the HUD's and
// the fighters' slots are never ruled. Keys measured over the probes' slot tables (each present in every visit of its
// arena and in no other); a rule whose palette shows in another arena holds only under its own key.
// MK1: the moon's palette also shows in a scene before the lair, never on a sheet: only the shrine's and the pit's keys light it.
inline constexpr Key kEmitKeys1[] = {{0xffe81a40, Look::shrine}, {0xffe8c440, Look::pit1}, {0xffe953f0, Look::lair1}};
inline constexpr Rule kEmitRules1[] = {
    {Look::shrine, 0xffea9120, kEmit, 0}, {Look::pit1, 0xffea9120, kEmit, 0}, {Look::lair1, 0xffeaa470, kEmit, 0},
};
inline constexpr Key kEmitKeys2[] = {{0xffac1230, Look::pit2}, {0xffabf580, Look::armory}, {0xffac1920, Look::portal}, {0xffab6d00, Look::skulls}};
inline constexpr Rule kEmitRules2[] = {
    {Look::pit2, 0xffac1230, kEmit, Span(1, 4) | Span(6, 26)}, {Look::pit2, 0xffafa220, kEmit, Span(3, 14)},
    {Look::armory, 0xffabdfa0, kEmit, Bits({35}) | Span(37, 43) | Span(45, 59)}, {Look::armory, 0xffabd790, kEmit, Span(1, 14) | Bits({17, 18, 20})},
    // a sky drawn in blocks of different palettes lights every block, or its glow stops on a straight seam (09/12, option A)
    {Look::portal, 0xffac1920, kEmit, Span(3, 24) | Bits({42, 51, 52, 55, 57, 58})}, {Look::portal, 0xffac2960, kEmit, 0},
    {Look::portal, 0xffac1d30, kEmit, Span(3, 24) | Bits({42, 51, 52, 55, 57, 58})}, {Look::portal, 0xffab7110, kEmit, 0},
    {Look::portal, 0xffab7520, kEmit, 0},
    {Look::skulls, 0xffab7110, kEmit, 0}, {Look::skulls, 0xffab6d00, kEmit, 0}, {Look::skulls, 0xffab7520, kEmit, 0},
};
inline constexpr Key kEmitKeys3[] = {{0xffc3a030, Look::street}, {0xffcc9100, Look::temple}, {0xffc3bda0, Look::sunset}, {0xffc44ce0, Look::church},
                                     {0xffcc9710, Look::graveyard}, {0xffc49a00, Look::chamber}, {0xffc51550, Look::vortex}};
inline constexpr Rule kEmitRules3[] = {
    {Look::street, 0xffc39850, kEmit, Bits({37, 38, 40, 41, 45, 46, 49, 50, 53})},
    {Look::temple, 0xffcc9100, kEmit, Bits({3}) | Span(5, 22)},
    {Look::sunset, 0xffc3bda0, kEmit, Bits({10, 16}) | Span(18, 20) | Span(22, 33) | Span(35, 37) | Bits({39, 41})}, {Look::sunset, 0xffc3c1b0, kEmit, Span(1, 5)},
    {Look::church, 0xffc44ce0, kEmit, Bits({4}) | Span(6, 8) | Span(10, 13) | Span(15, 17) | Span(19, 20) | Span(22, 25) | Bits({27, 32, 34, 36, 39, 42, 45})},
    {Look::church, 0xffcca340, kEmit, Bits({15, 20, 24, 44}) | Span(48, 59)},
    {Look::church, 0xffc45500, kEmit, Span(36, 37) | Bits({39, 41, 43, 45}) | Span(47, 50) | Span(52, 55) | Span(58, 59) | Span(61, 62)},
    {Look::graveyard, 0xffcc9710, kEmit, Span(1, 8) | Span(10, 14) | Bits({16, 17, 19, 21, 24, 26, 29, 31, 32, 36, 37, 39, 43, 49})},
    {Look::chamber, 0xffc49a00, kEmit, Bits({3, 29, 30, 35, 38, 58})}, {Look::chamber, 0xffc49e10, kEmit, Bits({12, 42})},
    {Look::vortex, 0xffc50540, kEmit, Span(2, 19) | Span(21, 26) | Span(28, 30) | Bits({33, 34, 37, 38, 40}) | Span(42, 44) | Bits({46}) | Span(49, 53) | Bits({57, 60, 61})},
};

// One frame's rules: the arena, each slot's rule (a cache, not state).
struct Frame {
    Look look = Look::none;
    const Rule* rules = nullptr; size_t rule_count = 0;
    std::array<uint8_t, 128> rule{};       // a slot's first rule in `rules`, + 1 (0: none)
    explicit operator bool() const { return look != Look::none; }
    Class Of(uint16_t pen) const {
        if (look == Look::none || (pen & 0x8000)) return kPlain;
        const unsigned first = rule[pen >> 8 & 0x7f], i = pen & 0xff; if (!first) return kPlain;
        for (size_t r = first - 1; r < rule_count && rules[r].look == look && rules[r].palette == rules[first - 1].palette; ++r)   // a palette's rules are adjacent
            if (!rules[r].indices || (i < 64 && (rules[r].indices >> i & 1))) return rules[r].cls;
        return kPlain;
    }
};
// The frame's arena and rules from the board: pointer(slot), the ROM palette a used slot holds (0: none).
template <size_t K, size_t R, class Pointer> Frame Read(const Key (&keys)[K], const Rule (&rules)[R], Pointer&& pointer) {
    Frame f; f.rules = rules; f.rule_count = R;
    std::array<uint32_t, 128> held{};
    for (unsigned s = 0; s < held.size(); ++s) held[s] = pointer(s);
    for (unsigned s = 0; s < held.size(); ++s) for (const Key& k : keys) if (held[s] && held[s] == k.palette) f.look = k.look;
    if (f.look == Look::none) return f;
    for (unsigned s = 0; s < held.size(); ++s) for (size_t r = 0; r < R; ++r) {
        if (rules[r].look != f.look || rules[r].palette != held[s] || f.rule[s]) continue;
        f.rule[s] = uint8_t(r + 1);
    }
    return f;
}
// The frame's emissive pens (Of(pen) == kEmit): Read's contract with the slots' palettes alone (the RAM's table, in the
// Original too); the light comes from the live colour in the HDR pass, so no fade is read. anywhere: rules of Look::any,
// held whatever the arena (the projectiles' own palettes, mk5_projectiles.hpp).
struct Emits {
    Frame scene, any;
    explicit operator bool() const { return scene || any; }
    Class Of(uint16_t pen) const { return scene.Of(pen) == kEmit || any.Of(pen) == kEmit ? kEmit : kPlain; }
};
// Whether the window shows the emissive masks (HDR ARCADE): Mk5Window clears it otherwise; tests and probes keep it.
inline std::atomic<bool> emissive_wanted{true};
// holds(slot, palette): whether the slot's colours really are that palette's (a game can load other colours into a slot
// and leave its pointer stale: MK2).
template <size_t K, size_t R, size_t A, class Pointer, class Holds>
Emits Emissive(const Key (&keys)[K], const Rule (&rules)[R], const Rule (&anywhere)[A], Pointer&& pointer, Holds&& holds) {
    if (!emissive_wanted.load(std::memory_order_relaxed)) return {};   // SDR or not ARCADE: no window reads the mask
    Emits e{Read(keys, rules, pointer), {}};
    Frame& f = e.any; f.rules = anywhere; f.rule_count = A;
    for (unsigned s = 0; s < f.rule.size(); ++s) if (const uint32_t p = pointer(s))
        for (size_t r = 0; r < A; ++r) if (anywhere[r].palette == p && !f.rule[s] && holds(s, p)) { f.rule[s] = uint8_t(r + 1); f.look = Look::any; }
    return e;
}
template <size_t K, size_t R, size_t A, class Pointer>
Emits Emissive(const Key (&keys)[K], const Rule (&rules)[R], const Rule (&anywhere)[A], Pointer&& pointer) {
    return Emissive(keys, rules, anywhere, pointer, [](unsigned, uint32_t) { return true; });
}
}
