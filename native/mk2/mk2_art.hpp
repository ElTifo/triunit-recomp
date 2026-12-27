#pragma once
#include "../include/mk5_art.hpp"
#include "../include/mk5_look23.hpp"
#include <cstring>
// MK2 Remastered's painted stages (the window's, mk5_stage_gpu.hpp): a pixel's layer comes from its pen, by the ROM palette
// its slot holds (address-only facts of MK2 L3.1). Only where MK2_DARK_STAGES has the arena's bit and the window has the
// stage ready; else nothing here runs and the arcade's own scenery shows, in widescreen too.
namespace mk2art {
using mk5art::FirstRow;
using mk5art::Planes;
enum class Stage : uint8_t { none, deadpool, tomb, wasteland, tower, forest, armory, portal, kahn, pit2, lair, count };   // appended only: MK2_DARK_STAGES' bit is Stage - 1
constexpr uint32_t kAll = (1u << (unsigned(Stage::count) - 1)) - 1;
// Whether the window paints a stage: it is ready there and this machine keeps up with it.
inline bool Painted(Stage s) {
    return s != Stage::none && !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (mk5stage::kStages2 + unsigned(s) - 1) & 1);
}
constexpr uint8_t kOut = 0;   // no scenery
// Scenery palettes the game loads with the figures' (the forest's far brush, Portal's stairs, Kahn's crowd, the Pit II's
// spikes, the Tomb's ceiling). The figures themselves (Kahn on his throne, his captive, the monks) stay as they are.
inline constexpr uint32_t kPitStone = 0xffafc270;   // the stone at the bottom of the Pit II
constexpr unsigned kPitTile = 128, kPitBroken = 0x8000, kPitRest = 69;   // its side; besides its size on a page: broken, where somebody struck it, and the row that art rests at
inline constexpr uint32_t kLowScenery[] = {0xffaf9bd0, 0xffafae00, 0xffafa9f0, kPitStone, 0xffafc670};
inline constexpr uint32_t kPit2Lamps[] = {0xffafa220, 0xffafa110};   // figures' palettes in the other arenas
// The arenas' keys: a palette present in every visit of its arena over the recorded campaign and in no other chunk. After
// them, those of a page that holds none: the Dead Pool (its floor), the Pit II's bottom (the fall drops the arena's palettes), the Lair.
struct Key { Stage stage; uint32_t palette; };
inline constexpr Key kKeys[] = {{Stage::pit2, 0xffac1230}, {Stage::wasteland, 0xffaba3c0}, {Stage::kahn, 0xffac5160}, {Stage::tower, 0xffafe9b0},
    {Stage::armory, 0xffabf580}, {Stage::portal, 0xffac1920}, {Stage::forest, 0xffabb2d0}, {Stage::tomb, 0xffab7df0}};
inline constexpr Key kLateKeys[] = {{Stage::deadpool, 0xffab68f0}, {Stage::pit2, kPitStone}, {Stage::lair, 0xffad2230}};
template <class Pointer> Stage Keyed(Pointer&& pointer) {
    Stage stage = Stage::none;
    for (unsigned s = 0; s < 128; ++s) for (const Key& k : kKeys) if (pointer(s) == k.palette) stage = k.stage;
    if (stage == Stage::none) for (unsigned s = 0; s < 128; ++s) for (const Key& k : kLateKeys) if (pointer(s) == k.palette) stage = k.stage;
    return stage;
}
// A pixel's kind is its layer (arena mk5stage::kStages2 + Stage of the window's).
enum Layer : uint8_t { kSkyL = 1, kFarL, kMidL, kWallL, kFloorL, kPropsL, kCloudL, kMoonL, kLitL, kLit2L, kSolidL, kShadeL };   // kShadeL: the constant black of a fighter's shadow, a letter's edge too
struct LayerFact { Stage stage; uint32_t palette; Layer layer; };
inline constexpr LayerFact kLayers[] = {
    {Stage::deadpool, 0xffab64e0, kWallL}, {Stage::deadpool, 0xffb13120, kPropsL}, {Stage::deadpool, 0xffab68f0, kLitL}, {Stage::deadpool, 0xffab60e0, kLit2L},
    {Stage::tomb, 0xffab7a10, kMidL}, {Stage::tomb, 0xffab8200, kWallL}, {Stage::tomb, 0xffab85c0, kWallL}, {Stage::tomb, 0xffab7df0, kWallL}, {Stage::tomb, 0xffab89b0, kWallL},
    {Stage::tomb, 0xffab7520, kCloudL}, {Stage::tomb, 0xffab7110, kCloudL}, {Stage::tomb, 0xffab6d00, kCloudL}, {Stage::tomb, 0xffafa330, kFarL},   // the last: the dragons in flight
    {Stage::tower, 0xffab8e70, kWallL}, {Stage::tower, 0xffab95c0, kPropsL}, {Stage::tower, 0xffab9260, kLitL}, {Stage::tower, 0xffafe9b0, kCloudL}, {Stage::tower, 0xffafa4a0, Layer(kOut)},   // the last: the monk outside, as the arcade drew it
    {Stage::forest, 0xffabb2d0, kSkyL}, {Stage::forest, 0xffabb650, kFarL}, {Stage::forest, 0xffabb8f0, kFarL}, {Stage::forest, 0xffabbce0, kFarL},   // the first: trunks that jump as the camera goes, lost in the haze
    {Stage::forest, 0xffabaec0, kMidL}, {Stage::forest, 0xffabd040, kMidL}, {Stage::forest, 0xffabc840, kMidL}, {Stage::forest, 0xffabcc40, kMidL},
    {Stage::forest, 0xffabd2d0, kWallL}, {Stage::forest, 0xffaf9bd0, kWallL}, {Stage::forest, 0xffabc440, kPropsL}, {Stage::forest, 0xffabc0e0, kPropsL},   // the nearest trunks, then those behind them
    {Stage::armory, 0xffabd790, kWallL}, {Stage::armory, 0xffabdba0, kWallL}, {Stage::armory, 0xffabf580, kLit2L}, {Stage::armory, 0xffaf9f30, kLit2L},   // the wall, its seal, the thread of lava at a door
    {Stage::armory, 0xffabe5a0, kMidL}, {Stage::armory, 0xffabeda0, kMidL}, {Stage::armory, 0xffabe9a0, kPropsL}, {Stage::armory, 0xffabf190, kFarL}, {Stage::armory, 0xffabdfa0, kLitL},   // pillars, the near weapons, the far ones, lava
    {Stage::portal, 0xffac2550, kWallL}, {Stage::portal, 0xffafae00, kPropsL}, {Stage::portal, 0xffab7110, kCloudL}, {Stage::portal, 0xffab7520, kCloudL},   // pillars and rail, the steps, the sky's bands
    {Stage::portal, 0xffac2960, kMoonL}, {Stage::portal, 0xffac1920, kLitL}, {Stage::portal, 0xffac1d30, kLitL},   // the moon, the vortex and its veil
    {Stage::kahn, 0xffac2df0, kCloudL}, {Stage::kahn, 0xffac5160, kCloudL}, {Stage::kahn, 0xffafa9f0, kMidL}, {Stage::kahn, 0xffac31c0, kWallL},   // the sky's clouds and moon, the crowd
    {Stage::kahn, 0xffac4970, kWallL}, {Stage::kahn, 0xffac39b0, kWallL}, {Stage::kahn, 0xffac3dc0, kPropsL},   // the arena; the throne and the posts
    {Stage::lair, 0xffad16e0, kMidL}, {Stage::lair, 0xffad2230, kWallL}, {Stage::lair, 0xffad2640, kWallL}, {Stage::lair, 0xffad2060, kFloorL},   // the wall behind, the near piers
    {Stage::lair, 0xffad1c50, kPropsL}, {Stage::lair, 0xffad1ac0, kPropsL}, {Stage::lair, 0xffad1420, kPropsL},   // bones, plinths, chains
    {Stage::pit2, 0xffac1230, kMoonL}, {Stage::pit2, 0xffac0a50, kCloudL}, {Stage::pit2, 0xffac0970, kCloudL}, {Stage::pit2, 0xffac13f0, kFarL}, {Stage::pit2, 0xffac06b0, kMidL},   // the moon, two decks of cloud, the peaks, the far bridge
    {Stage::pit2, 0xffabfab0, kWallL}, {Stage::pit2, 0xffabfec0, kFloorL}, {Stage::pit2, 0xffac02d0, kPropsL}, {Stage::pit2, 0xffac0e50, kPropsL}, {Stage::pit2, kPitStone, kFloorL},   // the bridge; its bones and lamp; what lies under it
    {Stage::wasteland, 0xffaba3c0, kCloudL}, {Stage::wasteland, 0xffab99d0, kMidL}, {Stage::wasteland, 0xffaba700, kPropsL},
    {Stage::wasteland, 0xffabaa50, kWallL}, {Stage::wasteland, 0xffab9fb0, kPropsL}};
// The stage most of the table's palettes are of: outside the fights (the attract's parade and demo fights, the game over,
// the ending's) no key names it. found: how many; one alone is a page still being drawn, or another screen with a palette in common.
template <class Pointer> Stage Named(Pointer&& pointer, unsigned& found) {
    std::array<uint8_t, size_t(Stage::count)> n{};
    for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = pointer(s)) for (const LayerFact& l : kLayers) if (l.palette == p) ++n[size_t(l.stage)];
    if (std::all_of(n.begin(), n.end(), [](uint8_t k) { return !k; }))   // its floor alone, the first thing on a page
        for (unsigned s = 0; s < 128; ++s) if (pointer(s) >> 16 == 0xffa0) n[1] = 1;
    const auto most = std::max_element(n.begin(), n.end()); found = *most; return found ? Stage(most - n.begin()) : Stage::none;
}
inline uint8_t Behind(Stage stage) { return stage == Stage::deadpool ? kMoonL : kSkyL; }   // what the page's clear shows: the fire behind the grates keeps its colour, a sky does not
inline uint8_t LayerOf(Stage stage, uint32_t palette, unsigned index) {
    if (palette == mk5look23::kClear2) return index == 63 ? Behind(stage) : index == 15 ? uint8_t(kShadeL) : uint8_t(kOut);   // its others: letters, bars
    for (const LayerFact& f : kLayers) if (f.stage == stage && f.palette == palette) return f.layer;
    const unsigned page = palette >> 16; if (page == 0xffa0) return kFloorL;
    const auto in = [&](const auto& list) { return std::find(std::begin(list), std::end(list), palette) != std::end(list); };
    return (page >= 0xffab && palette < 0xffadbbd0) || in(kLowScenery) || (stage == Stage::pit2 && in(kPit2Lamps)) ? uint8_t(kSolidL) : uint8_t(kOut);   // from there on figures': the first fighter's own, whose hat flies alone
}
// The Living Forest's five planes whose trunks glide, far to near: how fast against the nearest (narrow: in 4:3; the wide
// picture's planes go slower, to end with the arena), the art that tells where the plane stands (graphics bit, size) and its trunks' left edges (0: no more).
struct Plane { float pace, narrow; uint32_t art; uint16_t width, height; int16_t trunks[5]; };
inline constexpr Plane kPlanes[] = {{.1855f, .3125f, 0x58e73ba, 24, 10, {93, 239, 367, 505, 654}}, {.407f, .5f, 0x58b3f18, 28, 19, {66, 301, 470, 662, 781}},
    {.555f, .625f, 0x58ce63a, 36, 25, {43, 247, 475, 774}}, {.703f, .75f, 0x590230e, 56, 25, {244, 494, 805}}, {1, 1, 0x58d0312, 68, 41, {143, 401, 698, 986, 1215}}};
struct Stand { int16_t left = 0; uint8_t plane = 0; bool operator==(const Stand& o) const { return left == o.left && plane == o.plane; } };
using Stands = std::array<std::vector<Stand>, 2>;   // those arts' draws on each page since its build began
constexpr size_t kMostStands = 48;   // a page never rebuilt keeps at most these
// A draw by the DMA registers (mk2::BootVideo), dx columns further on, if its art tells a plane.
inline void Note(Stands& to, const std::array<uint16_t, 18>& r, uint16_t command, int dx) {
    uint32_t source = r[2] | uint32_t(r[3]) << 16; if (source >= 0xf8000000) source -= 0xf8000000;
    for (size_t k = 0; k < std::size(kPlanes); ++k) if (const Plane& p = kPlanes[k]; p.art == source && (r[6] & 0x3ff) == p.width && (r[7] & 0x3ff) == p.height) {
        const Stand s{int16_t(mk5draw::ArtCorner(command, r[4], r[5], mk5draw::Art{p.art, 0, p.width, p.height, 0}, r[0]).first + dx), uint8_t(k)}; auto& page = to[r[12] >> 8 & 1];
        if (page.size() < kMostStands && std::find(page.begin(), page.end(), s) == page.end()) page.push_back(s);
    }
}
// Where every plane stands on the frame, by its trunks as drawn on it (a trunk at its left edge less this). The RAM's camera,
// some columns off and free where the wide picture's stops, only tells which trunk is which.
template <class Left> std::array<int, 5> Moor(int cam, const std::vector<Stand>& stands, bool narrow, Left&& left) {
    const auto look = [&](size_t plane, int guess, int reach) { int best = reach, at = guess; for (const Stand& s : stands) if (s.plane == plane) for (const int home : kPlanes[plane].trunks) if (const int off = std::abs(home - left(s) - guess); home && off < best) { best = off; at = home - left(s); } return at; };
    std::array<int, 5> shift{}; shift[4] = look(4, narrow ? cam + 65 : std::clamp(cam, 65, 798), 100);
    for (size_t p = 0; p < 4; ++p) shift[p] = look(p, int(std::lround(narrow ? kPlanes[p].pace * 65 + kPlanes[p].narrow * float(shift[4] - 65) : kPlanes[p].pace * float(shift[4]))), 12);
    return shift;
}
constexpr uint16_t kClearPen = 0x003f;   // the page clear's: slot 0, index 63
// One frame's facts (a cache of the RAM; not state).
struct Frame {
    Stage stage = Stage::none; bool gpu = false, held = false, left = false, fresh = false, wait = false;   // gpu: painted by the window; held: the last fight page, still shown; left: the mode after the fight; fresh: the stage's first frame; wait: no next screen yet over that page
    std::array<uint32_t, 128> palette{};
    std::vector<uint8_t> parts;   // by pen
    int cam = 0, was = 0; unsigned tick = 0; float light = 1; unsigned step = 0; int sway = 0;   // step: what the Pit II's bottom is drawn at, 256 its full size (0: the bridge); sway: the blow shakes it, in rows; tick: frames read, the flames' clock; light: the scenery's own fade (its slots' palettes against the ROM's)
    std::array<int, 5> shift{};   // the Forest's planes (Moor)
    explicit operator bool() const { return stage != Stage::none; }
    uint8_t Of(uint16_t pen) const { return parts[pen & 0x7fff]; }
    uint8_t Booked(uint32_t pointer, unsigned index) const { return LayerOf(stage, pointer, index); }   // a pen the wide layer booked
};
// f is reused from frame to frame: a slot's 256 parts are made only when its palette changes. Not painted, only the stage is noted.
template <class Pointer, class Rom, class Ram> void Read(Frame& f, Stage stage, Pointer&& pointer, Rom&& rom, Ram&& ram, int cam) {
    const bool gpu = Painted(stage); f.fresh = stage != f.stage; if (f.fresh || gpu != f.gpu || f.parts.empty()) { f.gpu = gpu; f.parts.assign(0x8000, kOut); f.palette.fill(0); f.stage = stage; }
    f.held = false; f.was = f.cam; f.cam = cam; ++f.tick; f.light = 1; if (!gpu) return;
    unsigned was = 0, now = 0;
    for (unsigned s = 0; s < 128; ++s) {
        const uint32_t p = pointer(s);
        if (p != f.palette[s]) { f.palette[s] = p; for (unsigned k = 0; k < 256; ++k) f.parts[s * 256 + k] = p ? f.Booked(p, k) : kOut; }
        if (!p || !f.parts[s * 256 + 1]) continue;
        const unsigned count = std::min(unsigned(rom(p)), 256u);
        for (unsigned k = 0; k < count; ++k) { was += mk5look::Sum(rom(p + 16 + 16 * k)); now += mk5look::Sum(ram(s * 256 + k)); }
    }
    f.parts[kClearPen] = Behind(stage);
    if (was) f.light = std::min(1.f, float(now) / float(was));
}
struct Work { std::vector<uint32_t> strip; mk5stage::StagePass stage; std::vector<uint8_t> struck; int sway = 0, width = 0; };   // stage: the frame for the GPU (arena 0: none); struck: the Pit II's blood (Splash)

// The frame handed to the GPU's pass: the scenery's arcade colours (raw, a fighter over it or not) and layers. What is not known (no owner under it) takes its neighbour's.
inline constexpr unsigned kUnderCeiling = 128;   // the HUD strip's last row while the Tomb's ceiling shows
inline constexpr unsigned kGround = 170;   // the shadows' first row: the highest one, a jump's in the Dead Pool, starts at 182
inline constexpr unsigned kStray = 4;   // the picture's first lines: a few pixels there borrow the scenery's palettes for a frame
inline void Hand(const Frame& f, const Planes& p, const uint32_t* raw, mk5stage::StagePass& s) {
    const size_t n = size_t(p.width) * p.height; s.arena = mk5stage::kStages2 + unsigned(f.stage); s.world = p.world; s.tick = f.tick; s.wall = s.bolt = 0; s.strike = 0; s.shape = 0; s.light = s.fade = f.light;
    const bool pool = f.stage == Stage::deadpool, tomb = f.stage == Stage::tomb; if (f.stage != Stage::wasteland) s.world += f.was - f.cam;   // the page shown was drawn with the camera of the frame before
    const int rest = pool ? 176 : tomb ? 203 : f.stage == Stage::tower ? 181 : f.stage == Stage::armory ? 192 : f.stage == Stage::portal || f.stage == Stage::kahn ? 212 : f.stage == Stage::lair ? 156 : 210;
    const unsigned top = std::min(120u, p.height); Planes low = p; low.mask += size_t(top) * p.width; low.height -= top;   // a flashing letter borrows the acid's palette, up there, and a few pixels of the first line the floor's, for a frame
    const int floor = FirstRow(low, pool ? kLitL : kFloorL, -1); s.fall = floor < 0 ? 0 : int(top) + floor - rest;   // the acid's first row, or the floor's
    if (tomb && floor < 0) { Planes tops = p; const unsigned stray = std::min(kStray, p.height); tops.mask += size_t(stray) * p.width; tops.height -= stray; s.fall = int(kStray) + FirstRow(tops, kMidL, 77 - int(kStray)) - 77; }   // under its ceiling no floor is seen: the columns' tops
    if (f.stage == Stage::forest) {   // the brush's last row: how much of the path shows under it changes as the camera goes
        int y = int(p.height); for (Planes row = p; row.height = 1, y > 0; --y) if (row.mask = p.mask + size_t(y - 1) * p.width; FirstRow(row, kMidL, -1) == 0) break;
        s.fall = y ? y - 220 : 0;
        s.wall = f.shift[4]; s.bolt = f.shift[3]; s.strike = float(f.shift[2]); s.shape = uint32_t(std::max(0, f.shift[1])) << 11 | uint32_t(std::clamp(f.shift[0], 0, 2047));   // kForest's slide()
    }
    if (f.stage == Stage::pit2 && f.step) { s.fall = f.sway; s.strike = 256.f / float(std::max(f.step & (kPitBroken - 1), 1u)); s.bolt = f.step & kPitBroken ? 1 : 0; }   // the ground comes up to who falls
    else if (f.stage == Stage::pit2) {   // the bridge's back edge: the lanterns and the teeth stand over it, so the first row it fills by two thirds
        unsigned y = 20; for (; y < p.height; ++y) { unsigned on = 0; for (unsigned x = 0; x < p.width; ++x) { const uint8_t k = p.mask[size_t(y) * p.width + x] >> 4; on += k == kWallL || k == kFloorL; } if (on > p.width * 2 / 3) break; }
        const int moved = y < p.height ? int(y) - rest : -int(p.height); const bool up = moved < -6; s.fall = up ? 0 : moved; s.wall = up ? moved : 0;   // somebody falls: the bridge alone goes up, what is far stays
    }
    const size_t ground = size_t(kGround) * p.width;   // from here on a shadow falls on whatever it finds (a jump's goes up the wall, the grass, the rail); above, that colour is a letter's edge
    // Leaving a fight, the game copies the HUD's strip over the page: a window off the arcade's would show it twice. That HUD is still: its rows stay (under the Tomb's ceiling the strip lies lower).
    const size_t first = f.left && s.kinds.size() == n ? (tomb && s.fall > 0 ? kUnderCeiling : 56) * size_t(p.width) : 0, ceiling = tomb ? size_t(std::max(0, s.fall)) * p.width : 0; s.colours.resize(n); s.kinds.resize(n); bool own = false;
    for (size_t i = first; i < n; ++i) {
        const uint8_t shown = p.mask[i] & 15; uint8_t k = p.mask[i] >> 4; if (k == kShadeL) k = 0; uint32_t c = raw[i] & 0xffffff; own |= k && k != kSkyL && k != kMoonL && k != kSolidL;
        if (k == kSkyL && i < ceiling) { k = kWallL; c = 0; }   // the ceiling's art ends before a wide window does: a dark hollow, no sky
        if (k == kSkyL && f.stage == Stage::kahn && i >= size_t(std::max(0, 120 + s.fall)) * p.width) k = 0;   // a hole in the crowd's art or in a slab's, no sky
        if (!k && i) { const size_t from = i % p.width || i < p.width ? i - 1 : i - p.width; k = s.kinds[from] & 15; c = s.colours[from]; }
        s.kinds[i] = uint8_t(k | (shown == kShadeL && (k == kFloorL || i >= ground) ? mk5stage::kStageShadow : (!shown || shown == kShadeL) && !(p.covered && p.covered[i]) ? mk5stage::kStageFront : 0)); s.colours[i] = c;
    }
    if (f.fresh) { s.light = s.fade = 0; for (uint8_t& k : s.kinds) k &= 15; }   // the page shown is still the screen before, in the stage's palettes: one dark frame, no flash
    if (!own) s.arena = 0;   // nothing of the stage: another screen (the continue one), while the game still names it
}
// Where he struck the Pit II's ground: the red around him on its first page (no fighter's, no text yet) is blood of the floor's (mk5_gore.hpp), as long as it is red there.
inline void Splash(const uint32_t* shown, const uint8_t* covered, const Frame& f, Work& w) {
    auto& s = w.stage; const size_t n = s.kinds.size(); s.gore = false; if (!(f.step & kPitBroken)) { w.struck.clear(); return; }
    const auto red = [&](size_t i) { const uint32_t c = shown[i], r = c >> 16 & 255; return s.kinds[i] & mk5stage::kStageFront && !(covered && covered[i]) && r > 80 && r > 3 * std::max(c >> 8 & 255, c & 255); };
    if (w.struck.size() != n) { w.struck.resize(n); w.sway = f.sway; for (size_t i = 0; i < n; ++i) w.struck[i] = red(i); }
    const size_t moved = size_t(ptrdiff_t(f.sway - w.sway) * ptrdiff_t(w.width));
    for (size_t i = 0; i < n; ++i) { s.colours[i] &= 0xffffff; if (i - moved < n && w.struck[i - moved] && red(i)) { s.kinds[i] = kFloorL; s.colours[i] |= 150u << 24; s.gore = true; } }
}
inline void Apply(const Frame& f, const Planes& p, const uint32_t* raw, Work& w) {
    w.width = p.width;
    if (f.held && w.stage.arena && w.stage.kinds.size() == size_t(p.width) * p.height) {
        if (f.wait) w.strip.assign(raw, raw + w.stage.kinds.size());   // the game's page, its fighters 67 columns off in a wide window: what differs from it later is the next screen
        else if (w.strip.empty() && f.stage == Stage::tomb && w.stage.fall > 0) w.strip.assign(raw, raw + kUnderCeiling * p.width);   // that strip is no next screen
        if (f.stage == Stage::tower || f.stage == Stage::forest || f.stage == Stage::armory || f.stage == Stage::portal || f.stage == Stage::kahn || f.stage == Stage::pit2 || f.stage == Stage::lair) {   // one more page comes, bits of the scenery out of place: the last good one stays, the next screen's own pixels over it
            const size_t n = w.stage.kinds.size(); if (w.strip.empty()) w.strip.assign(raw, raw + n);
            w.stage.tick = f.tick; if (f.step) { for (size_t i = 0; i < n; ++i) if (raw[i] != w.strip[i]) w.stage.kinds[i] |= mk5stage::kStageFront; return; }   // the doors take the palettes of the Pit II's bottom
            size_t other = 0; for (size_t i = 0; i < n; ++i) other += raw[i] != w.strip[i];
            for (size_t i = 0; i < n; ++i) if (const uint8_t k = p.mask[i] & 15; k && k != kShadeL) w.stage.kinds[i] &= uint8_t(~mk5stage::kStageFront);   // where the game has wiped blood or letters off: the painted scenery, not the arcade's
            if (!f.wait && other > n / 24) for (size_t i = 0; i < n; ++i) if (const uint8_t k = p.mask[i] & 15; (!k || k == kShadeL) && raw[i] != w.strip[i]) w.stage.kinds[i] |= mk5stage::kStageFront;   // the continue's doors: they close over the painted scenery
            return;
        }
        w.stage.tick = f.tick;
        for (size_t i = 0; i < w.stage.kinds.size(); ++i) {
            if (const uint8_t k = p.mask[i] & 15; k && k != kShadeL) w.stage.kinds[i] &= uint8_t(~mk5stage::kStageFront);   // its palettes may go first: still the painted scenery
            else if (!f.wait && (raw[i] & 0xffffff) != w.stage.colours[i] && (i >= w.strip.size() || raw[i] != w.strip[i])) w.stage.kinds[i] |= mk5stage::kStageFront;   // the next screen, drawn over it bit by bit
        }
        return;
    }
    w.strip.clear(); Hand(f, p, raw, w.stage);
}
}  // namespace mk2art
