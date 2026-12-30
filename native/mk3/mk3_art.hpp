#pragma once
#include "../include/mk5_look.hpp"
#include "../include/mk5_stage_bicubic.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>
// MK3 Remastered's painted stages (the window's, mk5_stage_gpu.hpp), as mk2_art.hpp: a pixel's layer comes from its pen, by
// the ROM palette its slot holds (address-only facts of MK3 2.1). Only where MK3_DARK_STAGES has the arena's bit and the
// window has the stage ready.
namespace mk3art {
enum class Stage : uint8_t { none, subway, street, bank, rooftop, balcony, belltower, graveyard, bridge, soul, temple, pit, dorfen, hidden, count };   // arena mk5stage::kStages3 + Stage of the window's
enum Layer : uint8_t { kOut, kSkyL, kFarL, kMidL, kWallL, kFloorL, kPropsL, kCloudL, kMoonL, kLitL, kLit2L, kLooseL };   // mk5stagegpu::kLayers' slots, plus one (kLooseL: of the stage, in none of them); kOut: not the stage's, the arcade's own pixel shows
struct Key { Stage stage; uint32_t palette; uint8_t bit; uint32_t above; };   // bit: the arena's in MK3_DARK_STAGES; above: the key of the arena an uppercut leads to
inline constexpr Key kKeys[] = {{Stage::dorfen, 0xffc4fe60, 4, 0}, {Stage::subway, 0xffc32a30, 0, 0xffc39440}, {Stage::street, 0xffc39440, 1, 0}, {Stage::bank, 0xffc36920, 2, 0xffc2de30}, {Stage::rooftop, 0xffc2de30, 3, 0},
    {Stage::soul, 0xffc35390, 6, 0xffc4f230}, {Stage::balcony, 0xffc4f230, 4, 0}, {Stage::belltower, 0xffc3fe70, 7, 0}, {Stage::graveyard, 0xffcc9710, 9, 0},
    {Stage::bridge, 0xffc3d1f0, 5, 0}, {Stage::temple, 0xffc42c60, 8, 0}, {Stage::pit, 0xffc49280, 10, 0}, {Stage::hidden, 0xffc51550, 11, 0}};
// The planes a stage's shader asks for the place of (uMore.xyz), in thirty-seconds of the camera's way.
inline constexpr int kPlanes[][3] = {{0, 0, 0}, {8, 20, 0}, {16, 26, 0}, {24, 24, 0}, {24, 29, 8}, {22, 12, 16}, {8, 24, 4}, {16, 24, 28}, {8, 26, 0}, {8, 12, 16}, {10, 16, 20}, {8, 12, 8}, {22, 12, 16}, {0, 0, 0}};
// An uppercut's passage: the arena above stands kPassage rows up the page, its broken ground going on to kEdge rows over the lower one's first.
inline constexpr int kPassage = 343, kEdge = 33;
struct LayerFact { Stage stage; uint32_t palette; Layer layer; };
inline constexpr LayerFact kLayers[] = {
    {Stage::subway, 0xffc32a30, kWallL}, {Stage::subway, 0xffc30bb0, kWallL}, {Stage::subway, 0xffcc5460, kWallL},   // the tiled wall, a quarter of the camera's way; the train of its finishing move, lit as the wall is
    {Stage::subway, 0xffc32e40, kMidL}, {Stage::subway, 0xffc317d0, kMidL}, {Stage::subway, 0xffc307a0, kMidL}, {Stage::subway, 0xffc30fc0, kMidL}, {Stage::subway, 0xffc31be0, kMidL}, {Stage::subway, 0xffc313c0, kMidL}, {Stage::subway, 0xffcc64c0, kMidL},
    {Stage::subway, 0xffcc5870, kMidL}, {Stage::subway, 0xffcc5b90, kMidL}, {Stage::subway, 0xffcc6ce0, kMidL}, {Stage::subway, 0xffcc70f0, kMidL}, {Stage::subway, 0xffcc5fa0, kMidL},   // what stands before it, five eighths; the last: a tube gone out
    {Stage::subway, 0xff921090, kFloorL}, {Stage::subway, 0xffc32100, kPropsL}, {Stage::subway, 0xffcc60b0, kPropsL}, {Stage::subway, 0xffcc68d0, kPropsL}, {Stage::subway, 0xffc31cf0, kPropsL}, {Stage::subway, 0xffc32620, kPropsL},
    {Stage::subway, 0xffc32510, kLitL}, {Stage::subway, 0xffcc5980, kLit2L},   // the tube lamps, the rails
    {Stage::street, 0xffcd43d0, kSkyL}, {Stage::street, 0xffc3a850, kCloudL}, {Stage::street, 0xffccaae0, kMoonL},   // they stand still: the sky, its low clouds, the vortex,
    {Stage::street, 0xffc3ac50, kFarL}, {Stage::street, 0xffc3b450, kFarL}, {Stage::street, 0xffc3b040, kFarL}, {Stage::street, 0xffc3b860, kLit2L},   // the city, the fortress
    {Stage::street, 0xffc39440, kWallL}, {Stage::street, 0xffc39c60, kMidL}, {Stage::street, 0xffcc5050, kWallL},   // half the camera's way: the houses, the skip; the road's broken edge (a passage)
    {Stage::street, 0xffc3a030, kFloorL}, {Stage::street, 0xffc3a440, kPropsL}, {Stage::street, 0xffc39850, kPropsL}, {Stage::street, 0xffcc9f30, kLooseL},   // thirteen sixteenths: the lamp posts; the papers in the wind
    {Stage::bank, 0xffcd43d0, kSkyL}, {Stage::bank, 0xffc37910, kCloudL}, {Stage::bank, 0xffc39170, kCloudL},   // the windows stand still: the sky, its clouds,
    {Stage::bank, 0xffc38540, kFarL}, {Stage::bank, 0xffc37d20, kFarL}, {Stage::bank, 0xffc38130, kFarL}, {Stage::bank, 0xffc38950, kLit2L},   // the city, the fortress
    {Stage::bank, 0xffc36920, kWallL}, {Stage::bank, 0xffc35cf0, kWallL}, {Stage::bank, 0xffc36100, kWallL}, {Stage::bank, 0xffc36d30, kWallL}, {Stage::bank, 0xffc36510, kPropsL}, {Stage::bank, 0xff9214a0, kFloorL},   // the hall, three quarters of the camera
    {Stage::rooftop, 0xffcd43d0, kSkyL}, {Stage::rooftop, 0xffccaae0, kMoonL}, {Stage::rooftop, 0xffc2f9d0, kCloudL},   // the sky, its vortex, the far city under its red clouds
    {Stage::rooftop, 0xffc2f5c0, kFarL}, {Stage::rooftop, 0xffc2fde0, kFarL}, {Stage::rooftop, 0xffc301f0, kFarL}, {Stage::rooftop, 0xffc2e9d0, kFarL}, {Stage::rooftop, 0xffc2e240, kFarL}, {Stage::rooftop, 0xffc2edd0, kFarL}, {Stage::rooftop, 0xffc2f1b0, kFarL},   // the city: standing still, a quarter, half the camera's way
    {Stage::rooftop, 0xffcc9300, kLitL}, {Stage::rooftop, 0xffc2e5d0, kLit2L},   // a fire in it, the fortress
    {Stage::rooftop, 0xffc2de30, kWallL}, {Stage::rooftop, 0xffcc5050, kWallL}, {Stage::rooftop, 0xffc2d200, kPropsL}, {Stage::rooftop, 0xffc2d610, kPropsL}, {Stage::rooftop, 0xff9214a0, kFloorL},   // three quarters: the parapet, the small gargoyles; the slab's broken edge (a passage)
    {Stage::rooftop, 0xffc2da20, kMidL},   // the great gargoyles, 29 of 32's way
    {Stage::balcony, 0xffcd43d0, kSkyL}, {Stage::balcony, 0xffc4fe60, kFarL}, {Stage::balcony, 0xffc4d8d0, kFarL}, {Stage::balcony, 0xffc4dba0, kFarL}, {Stage::balcony, 0xffc4e7b0, kLit2L},   // the dark, the hall behind the arches: its floor, columns and candles, the well
    {Stage::balcony, 0xffc4f230, kWallL}, {Stage::balcony, 0xffcc5050, kWallL}, {Stage::balcony, 0xffc4dfb0, kWallL}, {Stage::balcony, 0xffc4ee20, kWallL}, {Stage::balcony, 0xffc4e3b0, kLitL}, {Stage::balcony, 0xffcc9100, kLitL}, {Stage::balcony, 0xffc501c0, kPropsL}, {Stage::balcony, 0xffc4f640, kPropsL}, {Stage::balcony, 0xffc4fa50, kMidL},   // 22 of 32's way: walls and arches, the torches' bricks, fire and stands, the statues, their ledges; the slab's broken edge (a passage)
    {Stage::balcony, 0xffc4ebb0, kCloudL}, {Stage::balcony, 0xff9233c0, kFloorL},   // the wall behind the statues, half the camera's way
    {Stage::belltower, 0xffcd43d0, kSkyL}, {Stage::belltower, 0xffc3fba0, kMoonL}, {Stage::belltower, 0xffc3fe70, kFarL}, {Stage::belltower, 0xffc40280, kFarL}, {Stage::belltower, 0xffc40690, kFarL},   // the sky, the moon (an eighth), the round wall (a quarter)
    {Stage::belltower, 0xffc40aa0, kWallL}, {Stage::belltower, 0xffc40eb0, kPropsL}, {Stage::belltower, 0xffc412c0, kPropsL}, {Stage::belltower, 0xffc417b0, kFloorL},   // the timber: posts (13, 16 and 20 of 32's way), pillars and rails (24); the ropes (20)
    {Stage::belltower, 0xffc41bc0, kMidL}, {Stage::belltower, 0xffc41fd0, kMidL}, {Stage::belltower, 0xffc423e0, kMidL}, {Stage::belltower, 0xffc427f0, kMidL}, {Stage::belltower, 0xffcc8d40, kMidL}, {Stage::belltower, 0xffcdeef0, kLit2L},   // the storeys a loser falls through under it, their broken planks, the spikes
    {Stage::graveyard, 0xffcd43d0, kSkyL}, {Stage::graveyard, 0xffcc9710, kMoonL}, {Stage::graveyard, 0xffc47fe0, kFarL}, {Stage::graveyard, 0xffc45e90, kCloudL}, {Stage::graveyard, 0xffc48ba0, kCloudL},   // they stand still: the sky, the moon, the hills; the lake and its houses (8 of 32's way), the far tree (12)
    {Stage::graveyard, 0xffc473b0, kMidL}, {Stage::graveyard, 0xffc487a0, kMidL}, {Stage::graveyard, 0xffc477c0, kPropsL},   // the tombs: 12 and 16; 20
    {Stage::graveyard, 0xffc47bd0, kWallL}, {Stage::graveyard, 0xffc48390, kWallL}, {Stage::graveyard, 0xffc46b90, kWallL}, {Stage::graveyard, 0xffc460a0, kWallL}, {Stage::graveyard, 0xffc464b0, kWallL}, {Stage::graveyard, 0xffc46780, kWallL},   // 24: tombs, the great tree, the open grave with its spade and earth
    {Stage::graveyard, 0xffcc9b20, kLitL}, {Stage::graveyard, 0xffc46fa0, kLit2L}, {Stage::graveyard, 0xff922fb0, kFloorL},   // 28: the first headstones; the great tombs at the ends and the grass; the path
    {Stage::bridge, 0xffcd43d0, kSkyL}, {Stage::bridge, 0xffc3bda0, kCloudL}, {Stage::bridge, 0xffc3c5c0, kFarL}, {Stage::bridge, 0xffc3c9d0, kFarL}, {Stage::bridge, 0xffc3c1b0, kLit2L},   // 8 of 32's way: the burning sky (its dark pens apart: kRoofs), the houses, the glass wall
    {Stage::bridge, 0xffc3d1f0, kWallL}, {Stage::bridge, 0xffc3d600, kWallL}, {Stage::bridge, 0xffc3cde0, kWallL}, {Stage::bridge, 0xffc3da10, kWallL}, {Stage::bridge, 0xffc3de20, kWallL}, {Stage::bridge, 0xffc3e170, kWallL}, {Stage::bridge, 0xffc3e580, kWallL}, {Stage::bridge, 0xffc3f1a0, kWallL},   // 26: the parapet, the towers, the rail
    {Stage::bridge, 0xffc3e990, kPropsL}, {Stage::bridge, 0xffc3ed90, kPropsL}, {Stage::bridge, 0xffc3f5b0, kPropsL}, {Stage::bridge, 0xffcc9f30, kLooseL}, {Stage::bridge, 0xff9220d0, kFloorL},   // the girders and posts; the papers in the wind
    {Stage::soul, 0xffcd43d0, kSkyL}, {Stage::soul, 0xffc35040, kFarL}, {Stage::soul, 0xffc333d0, kMidL},   // the dark, the pillars far in it (8), what rises from the lava (12)
    {Stage::soul, 0xffc35390, kWallL}, {Stage::soul, 0xffc34c30, kWallL}, {Stage::soul, 0xffc34820, kWallL}, {Stage::soul, 0xffc34410, kWallL}, {Stage::soul, 0xffc337e0, kWallL}, {Stage::soul, 0xffcc8930, kLitL}, {Stage::soul, 0xffc34000, kLit2L},   // 16: the arches, the face; the souls in its mouth, its gums
    {Stage::soul, 0xffc33bf0, kMoonL}, {Stage::soul, 0xffc357a0, kPropsL}, {Stage::soul, 0xff922490, kFloorL},   // the horned pillars (24), the spines (28)
    {Stage::temple, 0xffcd43d0, kSkyL}, {Stage::temple, 0xffc42c60, kFarL}, {Stage::temple, 0xffc448d0, kFarL}, {Stage::temple, 0xffc450f0, kFarL}, {Stage::temple, 0xffc44ce0, kLit2L},   // 10 of 32's way: the back wall, its windows' stone, their glass
    {Stage::temple, 0xffc43480, kWallL}, {Stage::temple, 0xffc444c0, kWallL}, {Stage::temple, 0xffc43ca0, kMidL}, {Stage::temple, 0xffc440b0, kMidL}, {Stage::temple, 0xffcca340, kLitL}, {Stage::temple, 0xffc43070, kMoonL},   // the pillars (16); the altar, the torches' stands and fires (20); the balustrade (22)
    {Stage::temple, 0xffc45500, kPropsL}, {Stage::temple, 0xffccacf0, kCloudL}, {Stage::temple, 0xff922ba0, kFloorL},   // the candles before the fight (40), their flames
    {Stage::pit, 0xffcd43d0, kSkyL}, {Stage::pit, 0xffc49280, kFarL}, {Stage::pit, 0xffc49640, kCloudL}, {Stage::pit, 0xffc49a00, kLitL},   // the back wall stands still, and its foot; the lamps (8)
    {Stage::pit, 0xffc4a630, kMidL}, {Stage::pit, 0xffc4b650, kMidL}, {Stage::pit, 0xffc4ae40, kMoonL},   // 12: the great faces, their feet
    {Stage::pit, 0xffc4b250, kWallL}, {Stage::pit, 0xffc4a220, kMidL}, {Stage::pit, 0xffc4aa40, kMoonL}, {Stage::pit, 0xffc4be60, kWallL}, {Stage::pit, 0xffc4c680, kWallL}, {Stage::pit, 0xffc4ce90, kWallL}, {Stage::pit, 0xffc4ca90, kLit2L},   // the world's: the ledges at the ends, the earth under them
    {Stage::pit, 0xffc49e10, kPropsL}, {Stage::pit, 0xffc4c270, kPropsL}, {Stage::pit, 0xffcc7d10, kMoonL}, {Stage::pit, 0xffc4ba50, kFloorL}, {Stage::pit, 0xffc4d2a0, kFloorL},   // the pillars under the walk (two palettes), the blades at the bottom, the walk
    {Stage::hidden, 0xffcd43d0, kSkyL}, {Stage::hidden, 0xffc50d60, kMoonL}, {Stage::hidden, 0xffc50540, kMoonL}, {Stage::hidden, 0xffc50950, kFarL}, {Stage::hidden, 0xffc51140, kMidL},   // they stand still: the hole, the vortex, the hills (their palette's other pens are the vortex's: kHills), the ruins
    {Stage::hidden, 0xffc51550, kFloorL}};   // the spiked bridge
// The Bridge's sky and the roofs before it share a palette: the roofs' pens.
inline constexpr uint32_t kDusk = 0xffc3bda0;
inline constexpr uint64_t kRoofs = [] { uint64_t v = 0; for (const int p : {42, 43, 44, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 58, 59, 61, 62}) v |= uint64_t(1) << p; return v; }();
// The Hidden Portal's hills and the vortex over them share one too: the hills' pens.
inline constexpr uint32_t kHill = 0xffc50950;
inline constexpr uint64_t kHills = [] { uint64_t v = 0; for (const int p : {5, 6, 7, 8, 9, 12, 13, 20, 25, 29, 30, 31, 36, 40, 41, 45, 46, 50, 52, 55, 56, 60, 61, 62}) v |= uint64_t(1) << p; return v; }();
inline Layer LayerOf(Stage stage, uint32_t palette) {
    if (stage == Stage::dorfen) stage = Stage::balcony;   // Noob's Dorfen: the Balcony's hall and floor, without its walls (its key comes first: any other arena's is over it)
    for (const LayerFact& f : kLayers) if (f.stage == stage && f.palette == palette) return f.layer;
    return kOut;
}
// A palette of some painted stage's scenery: what is drawn with any other lies over it (mk3::Wide keeps what it covers).
inline bool Scene(uint32_t palette) { return std::any_of(std::begin(kLayers), std::end(kLayers), [=](const LayerFact& f) { return f.palette == palette; }); }
inline bool Painted(Stage s) {
    return s != Stage::none && !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (mk5stage::kStages3 + unsigned(s) - 1) & 1);
}
// One frame's facts (a cache of the RAM; not state).
struct Frame {
    float storm = -1;
    Stage stage = Stage::none, above = Stage::none; bool risen = false, low = false; float light = 1;   // light: the scenery's own fade (its slots' palettes against the ROM's)
    std::array<Layer, 128> layer{}; int dusk = -1;   // dusk: the slot kRoofs parts (the Hidden Portal's: kHills)
    std::array<uint16_t, 128> level{};   // of 256: what a slot loaded after a finishing move darkened the stage (the game leaves it bright, a seam in the wall) takes to match the others; 0: as it is
    Layer Booked(uint32_t palette) const { return std::max(LayerOf(stage, palette), LayerOf(above, palette)); }   // of a palette the wide picture has before the game loads it
    Layer Of(int pen) const { const int slot = pen >> 8 & 127; const bool hill = stage == Stage::hidden; return slot == dusk && (pen & 255) < 64 && (hill ? ~kHills : kRoofs) >> (pen & 63) & 1 ? hill ? kMoonL : kLitL : layer[size_t(slot)]; }
    // above: in a passage (risen) the arena over `stage`, painted too; low: `stage` is that one itself, the lower one the arcade's own.
    // The stage's rows down the page: the vertical camera rises (negative) from 0; once the arena above is in, it counts from that one's 0.
    int Fall(int camera) const { return (Apart(camera) ? kPassage : 0) - camera - (low ? kPassage : 0); }
    bool Apart(int camera) const { return risen && camera > -24; }   // that camera is in: the arena below stands where the one before it left it
    explicit operator bool() const { return stage != Stage::none; }   // painted by the window
    // pointer(slot): the ROM palette it holds; rom(bit): a program word; palette: the live one.
    template <class Pointer, class Rom> void Read(uint32_t mask, Pointer&& pointer, Rom&& rom, const std::vector<uint16_t>& palette) {
        *this = {}; if (!mask) return; std::array<uint32_t, 128> held; for (unsigned s = 0; s < 128; ++s) held[s] = pointer(s);
        const auto in = [&](uint32_t p) { return p && std::find(held.begin(), held.end(), p) != held.end(); };
        const auto painted = [&](const Key* k) { return k && mask >> k->bit & 1 && Painted(k->stage) ? k->stage : Stage::none; };
        const Key *under = nullptr, *over = nullptr; for (const Key& k : kKeys) if (in(k.palette)) (in(k.above) ? under : over) = &k;
        risen = under; stage = painted(under); above = painted(over);
        if (stage == Stage::none) { stage = above; above = Stage::none; low = risen; }
        if (stage == Stage::none) return;
        unsigned was = 0, now = 0; std::array<float, 128> lit{}; std::vector<float> scene;
        for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = held[s]; p && (layer[s] = Booked(p)) != kOut) {
            const unsigned was0 = was, now0 = now;
            if ((stage == Stage::bridge && p == kDusk) || (stage == Stage::hidden && p == kHill)) dusk = int(s);
            for (unsigned k = 0, count = std::min(unsigned(rom(p)), 256u); k < count; ++k) { was += mk5look::Sum(rom(p + 16 + 16 * k)); now += mk5look::Sum(palette[s * 256 + k]); }
            if (was > was0 && layer[s] != kSkyL && layer[s] < kCloudL) scene.push_back(lit[s] = float(now - now0) / float(was - was0));
        }
        if (was) light = std::min(1.f, float(now) / float(was));
        if (scene.empty()) return;
        const auto half = scene.begin() + std::ptrdiff_t(scene.size() / 2); std::nth_element(scene.begin(), half, scene.end());
        if (*half < .9f) for (unsigned s = 0; s < 128; ++s) if (lit[s] > *half * 1.08f && lit[s] < 1.02f) level[s] = uint16_t(256 * *half / lit[s]);
    }
};
// A passage's arena above, as the page shows it. The page takes the camera's steps late (up to 7 rows, seen 26/12): the broken ground, kGround rows that end at
// `foot`, says where it stands. The game draws it for the arcade's screen: past its end it goes on mirrored, and so does the city, cut at one column in all its rows
// for the two frames its last tile is late.
inline constexpr int kGround = 56;
struct Dot { int pen = -1; bool front = false, shade = false; uint32_t booked = 0; bool bare = false; };   // see Hand; booked: no pen, but its layer << 24 | colour; bare: the game drew nothing there
template <class At> int Foot(const Frame& f, unsigned width, unsigned height, int fall, At&& dot) {
    const int rows = int(height), foot = fall + (f.low ? kPassage : 0) - kEdge;
    const auto wall = [&](int y) { unsigned n = 0; Layer k = kOut; for (unsigned x = 0; x < width; x += 8) { const Dot d = dot(size_t(y) * width + x); if (const Layer l = d.pen < 0 ? kOut : f.layer[unsigned(d.pen) >> 8 & 127]) k = l; n += k == kWallL; } return n * 16 > width; };
    for (int k = 0; k <= 16; ++k) {
        const int d = k & 1 ? -(k + 1) / 2 : k / 2, end = foot + d, top = end - kGround;
        if (end >= 1 && end < rows ? !wall(end - 1) || wall(end) : top < 1 || top >= rows || !wall(top) || wall(top - 1)) continue;
        return end;
    }
    return foot;
}
inline void Rise(const Frame& f, unsigned width, unsigned height, int foot, mk5stage::StagePass& s) {
    const int rows = int(height), last = int(width) - 1;
    const auto ends = [&](int y, int layer) { const uint8_t* const k = &s.kinds[size_t(y) * width]; int a = 0, b = last; while (a <= b && (k[a] & 15) != layer) ++a; while (b > a && (k[b] & 15) != layer) --b; return std::array<int, 2>{a, b}; };
    const auto mirror = [&](int y, int a, int b, int most) {   // the row's pixels before a and past b
        uint8_t* const k = &s.kinds[size_t(y) * width]; uint32_t* const c = &s.colours[size_t(y) * width];
        const auto put = [&](int x, int from) { if ((k[x] & 15) <= most && from >= a && from <= b) { k[x] = uint8_t((k[x] & ~15) | (k[from] & 15)); c[x] = c[from]; } };
        for (int x = 0; x < a; ++x) put(x, 2 * a - 1 - x);
        for (int x = b + 1; x <= last; ++x) put(x, 2 * b + 1 - x);
    };
    for (int y = std::max(0, foot - kGround); y < std::min(rows, foot); ++y) if (const auto e = ends(y, kWallL); e[0] < e[1]) mirror(y, e[0], e[1], 15);
    std::array<int, 4> cut{last, 0, last, 0};   // the least and the most of its first and last columns
    const int above = std::min(rows, foot - kGround);
    for (int y = 0; y < above; ++y) if (const auto e = ends(y, kFarL); e[0] < e[1]) cut = {std::min(cut[0], e[0]), std::max(cut[1], e[0]), std::min(cut[2], e[1]), std::max(cut[3], e[1])};
    const bool city = (f.low ? f.stage : f.above) != Stage::balcony;   // (what lies behind the Balcony's arches ends inside them)
    const bool left = city && cut[0] > 0 && cut[1] - cut[0] < 4, right = city && cut[3] < last && cut[3] - cut[2] < 4;
    if (left || right) for (int y = 0; y < above; ++y) if (const auto e = ends(y, kFarL); e[0] < e[1]) mirror(y, left ? e[0] : 0, right ? e[1] : last, kSkyL);
}
// The frame handed to the GPU's pass: the camera its page was drawn with, less the columns the frame shows before it (move); rose: the camera an uppercut's passage
// began at (the game sets it to the arena above's then, the one below stays where it stood), else the same; off(sixteenths, camera): the columns the plane that
// goes so much of the camera's way stands off the arcade's own place (the wide picture's: mk5wide::Layer::PlaneOff). dot(i): the scenery's pen at a pixel, a fighter over it or not (below 0: not known, its
// neighbour's), and whether something else than the scenery and the fighters shows there.
// (Dot::shade: a fighter's shadow lies there, and the stage makes it; in a passage only on the floor: the game draws it by the camera of the moment before, past its own screen's edge.)
template <class Off, class At> void Hand(const Frame& f, unsigned width, unsigned height, int camera, int rose, int move, Off&& off, int fall, uint32_t tick, const uint32_t* colours, At&& dot, mk5stage::StagePass& s) {
    const size_t n = size_t(width) * height; s.arena = 0; s.above = {}; if (!f) return;
    const int at = f.low ? camera : rose; s.world = at - move; s.wall = at; s.strike = float(off(kPlanes[int(f.stage)][0], at)); s.bolt = off(kPlanes[int(f.stage)][1], at); s.head = off(kPlanes[int(f.stage)][2], at); s.fall = fall;
    if (const int k = int(f.above)) s.above = {mk5stage::kStages3 + unsigned(k), fall - kPassage, fall - kEdge, off(kPlanes[k][0], camera), off(kPlanes[k][1], camera), camera - move, camera, off(kPlanes[k][2], camera)};
    // One of a passage's two is the arcade's: so are its rows, whose floor, sky and broken ground hold the painted one's palettes too.
    const int foot = f.risen ? Foot(f, width, height, fall, dot) : 0, late = f.risen ? foot - fall - (f.low ? kPassage : 0) + kEdge : 0;
    if (f.low) s.fall += late; else if (s.above.arena) { s.above.fall += late; s.above.edge += late; }
    const int edge = f.risen && f.above == Stage::none ? foot * int(width) : 0;
    const bool falls = f.stage == Stage::pit && fall < 0;   // the Pit's fall: past its rock, its wall and its blades the wide picture's sides are open, not their neighbour's
    s.tick = tick; s.storm = f.storm; s.light = s.fade = f.light; s.colours.resize(n); s.kinds.resize(n);
    std::atomic<bool> any{false};
    const bool falling = f.risen && f.above == Stage::none, low = f.low, risen = f.risen;
    // By value, and its answer returned: a flag written at every pixel beside what the other threads read costs them the cache line each time.
    const auto lay = [=, &f, &dot, kinds = s.kinds.data(), out = s.colours.data()](size_t i) {
        const Dot d = dot(i); uint8_t k = (d.pen < 0 && !d.booked) || (falling && (int(i) < edge) != low) ? uint8_t(kOut) : d.pen < 0 ? uint8_t(d.booked >> 24) : uint8_t(f.Of(d.pen)); uint32_t c = !k ? 0 : (d.pen < 0 ? d.booked : colours[d.pen]) & 0xffffff;
        if (const uint32_t by = k && d.pen >= 0 ? f.level[size_t(d.pen >> 8 & 127)] : 0u) c = ((c & 0xff00ff) * by >> 8 & 0xff00ff) | ((c & 0xff00) * by >> 8 & 0xff00);
        const bool other = d.pen >= 0 && !k, own = k > kSkyL;
        if (falls && d.bare) { k = kSkyL; c = 0; }
        else if (!k && i) { const size_t from = i % width || i < width ? i - 1 : i - width; k = kinds[from] & 15; c = out[from]; }
        kinds[i] = uint8_t(k | (d.shade && (!risen || k == kFloorL) ? mk5stage::kStageShadow : d.front || other ? mk5stage::kStageFront : 0)); out[i] = c;
        return own;
    };
    bool own = false;
    for (size_t i = 0; i < n; i += width) own |= lay(i);   // a row's first pixel may take the one above's: before the rows, which are shared out
    mk5stage::ForRows(height, [&](unsigned y) { bool owns = false; for (size_t i = size_t(y) * width + 1, end = i + width - 1; i < end; ++i) owns |= lay(i); if (owns) any.store(true, std::memory_order_relaxed); }, mk5stage::kBandRows / 2, mk5stage::RowWorkers::Game);
    own |= any;
    if (f.risen) Rise(f, width, height, foot, s);
    if (own) s.arena = mk5stage::kStages3 + unsigned(f.stage);   // else nothing of it on the page: another screen
}
// The Pit's two lamps, as the page shows them: their light and their chains go where they hang. Their plane's place tells it (Hand's `head`), but a stage finishing move
// leaves that plane still, from the arcade's own place: a whole lamp beside the place told, or the second one, says how far it slipped. A body before one spreads its layer about it, and that is not
// it: taken for a lamp a hundred columns off, it carried the chains there and back (his play of 26/12). None whole: they keep the last slip. A cache, not state.
struct Lamps {
    static constexpr int kWide = 35, kApart = 133, kDots = 493, kNear = 12, kHome = 282;   // a lamp's columns, the second's first from the first's, a whole one's dots; how much it slips from a frame to the next; the first's column with the camera at 0
    int slip = 0;
    // StagePass::head: from the columns its plane went past the arcade's own to the first lamp's first column in the wide frame; `base`: the column of this frame's first.
    void Find(mk5stage::StagePass& s, unsigned width, int base) {
        if (s.arena != mk5stage::kStages3 + unsigned(Stage::pit)) { slip = 0; return; }
        std::vector<int> sum(width + 1); const int w = int(width), place = kHome - (s.wall * kPlanes[int(Stage::pit)][2] >> 5) - s.head;
        for (size_t i = 0; i + width <= s.kinds.size(); i += width) for (unsigned x = 0; x < width; ++x) sum[x + 1] += (s.kinds[i + x] & 15) == kLitL;
        for (unsigned x = 0; x < width; ++x) sum[x + 1] += sum[x];
        const auto lit = [&](int x) { return sum[size_t(x + 1)] > sum[size_t(x)]; };
        const auto whole = [&](int x) { return x > 0 && x + kWide < w && sum[size_t(x + kWide)] - sum[size_t(x)] == kDots && lit(x) && lit(x + kWide - 1) && !lit(x - 1) && !lit(x + kWide); };
        for (int k = 0; k <= 2 * kNear + 1; ++k) {   // where it was last, then beside it, then the arcade's own place (the move begins there)
            const int by = k > 2 * kNear ? s.head : slip + (k & 1 ? -(k + 1) / 2 : k / 2), x = place + by - base;
            if (whole(x) || whole(x + kApart)) { slip = by; break; }
        }
        s.head = place + slip;
    }
};
// The arena below in an uppercut's passage, as the view began to rise. It takes the camera's steps later than the page does (6 rows off at most, seen 26/12),
// and its lights go with it. And the game keeps the scenery of its own screen alone: what stood past it (a column, the city in a window) leaves with nothing but open sky
// behind, and the wide picture's sides go on with what they showed. A cache, not state.
struct Sides {
    static constexpr int kShake = 8;
    Stage stage = Stage::none; int world = 0, move = 0; std::vector<uint32_t> held;   // by the stage's own row and the frame's column: the layer << 24 | the colour
    // from: the frame's column of the arcade's first; shown: the arcade's columns.
    void Keep(const Frame& f, unsigned width, unsigned height, int from, unsigned shown, mk5stage::StagePass& s) {
        if (!s.arena || f.low || s.fall <= 0) return;
        if (stage != f.stage || world != s.world || move != from || held.size() != size_t(width) * height) { stage = f.stage; world = s.world; move = from; held.assign(size_t(width) * height, 0); }
        const auto own = [&](size_t i) { const uint8_t k = s.kinds[i]; return (k & 15) > kSkyL && (k & 15) != kLooseL && !(k & mk5stage::kStageFront); };
        if (f.risen) {
            int best = 0; unsigned most = 0;
            for (int d = 0; d <= 2 * kShake; ++d) {   // 0, -1, 1, -2, ..: the camera's own place unless another holds more of the picture
                const int by = d & 1 ? -(d + 1) / 2 : d / 2; unsigned same = 0;
                for (int y = std::max(0, s.fall + by); y < int(height) + std::min(0, s.fall + by); y += 3) for (unsigned x = 0; x < width; x += 7) {
                    const size_t i = size_t(y) * width + x; const uint32_t was = held[size_t(y - s.fall - by) * width + x]; same += was && own(i) && (was & 0xffffff) == s.colours[i];
                }
                if (same > most) { most = same; best = by; }
            }
            s.fall = std::max(0, s.fall + best);
        }
        for (unsigned y = unsigned(s.fall); y < height; ++y) for (unsigned x = 0; x < width; ++x) {
            const size_t i = size_t(y) * width + x; uint32_t& was = held[size_t(y - unsigned(s.fall)) * width + x]; uint8_t& k = s.kinds[i];
            if (own(i)) { if (!was) was = uint32_t(k & 15) << 24 | s.colours[i]; }
            else if (was && f.risen && (k & 15) <= kSkyL && (int(x) < from || x >= unsigned(from) + shown)) { k = uint8_t((k & ~15) | was >> 24); s.colours[i] = was & 0xffffff; }
        }
    }
};
}  // namespace mk3art
