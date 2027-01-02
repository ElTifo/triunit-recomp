// MK3 Remastered's painted stages (mk3_art.hpp) in the scanout: what it hands the window, by the palette slots; a stage the window does
// not paint shows the arcade's own colours, in the 4:3 and in the wide frame.
// Invented colours on the remaster tests' rig, no ROM byte.
#include "../mk3/mk3_remaster_tests.hpp"
#include "../mk3/mk3_save_state.hpp"
#include "../mk3/mk3_widescreen.hpp"
#include <cstdlib>
#include <map>

namespace {
using namespace mk3remaster_tests;
using namespace mk5look23;

// The slots' ROM palettes as the scanout reads them: a palette at `pointer` (count, then its colours) held by `slot`, with the
// palette RAM at full light.
struct Book {
    std::map<uint32_t, uint16_t> rom;
    std::array<uint32_t, 128> slots{};
    void Palette(Rig& r, unsigned slot, uint32_t pointer, const std::vector<uint16_t>& colours) {
        rom[pointer] = uint16_t(colours.size());
        for (size_t k = 0; k < colours.size(); ++k) { rom[pointer + 16 + 16 * uint32_t(k)] = colours[k]; r.palette[slot * 256 + k] = colours[k]; }
        slots[slot] = pointer;
    }
    void Attach(Scanout& s) {
        s.look_slot = [this](unsigned slot) { return slot < slots.size() ? slots[slot] : 0u; };
        s.look_rom = [this](uint32_t bit) { const auto it = rom.find(bit); return it == rom.end() ? uint16_t(0) : it->second; };
    }
};
constexpr uint32_t kDusk = mk3art::kDusk;   // the Bridge's sky
constexpr uint8_t kDot = 20;   // one of its pens
std::vector<uint16_t> Clear(uint16_t sky) { std::vector<uint16_t> c(64, 0x0421); c[63] = c[kDot] = sky; return c; }   // slot 0: index 63 is the flat sky

// A scenery plane of pen `dot` (of 003f, blank) over the visible area, its ground (pen 0001, rows kGround..) unless blank, a fighter (slot 2)
// over part of it.
constexpr int kGround = 180;
void Sky(Rig& r, bool fighter, bool blank = false, uint8_t dot = kDot) {
    std::fill(r.gfx.begin(), r.gfx.end(), blank ? uint8_t(63) : dot);
    if (!blank) std::fill(r.gfx.begin() + kGround * Scanout::kFrameWidth, r.gfx.begin() + Scanout::kFrameHeight * Scanout::kFrameWidth, uint8_t(1));
    r.Slot(0, kFighter);
    r.Queued(0x0105db70, kPlaneScroll); r.Draw(0, 0, Scanout::kFrameWidth, Scanout::kFrameHeight, 0x0000, 0);
    if (fighter) { r.Queued(kWorld, kWorldScroll, kFighter); r.Draw(100, 60, 40, 80, 0x0200, 0x40000); }
}
uint64_t Flagged(const Scanout& s) {   // flagged backdrop pixels whose colour is not the shown one (the preview's `mismatched`)
    uint64_t n = 0;
    for (size_t i = 0; i < s.frame.size(); ++i) n += (s.backdrop[i] & Scanout::kSceneryRgb) && (s.backdrop[i] & 0xffffff) != s.presentation[i];
    return n;
}

// An arena the window does not paint: the arcade's colours, whatever palette its slots hold.
void Unpainted() {
    Rig r; Book k; Sky(r, true); k.Palette(r, 0, kDusk, Clear(0x7fff)); Scanout s; s.layers = &r.layers; s.stages = 2047; s.look_camera = [] { return std::array<int, 2>{400, 0}; }; k.Attach(s); r.Render(s);
    Check(s.presentation == s.frame && !s.fighters.dressing.stage && Flagged(s) == 0 && (s.backdrop[At(5, 5)] & Scanout::kSceneryRgb), "unpainted: the arcade's colours, the flagged backdrop's too");
    Check(s.fighters.serial && s.FighterMismatched() == 0 && (s.fighters.underlay[At(110, 70)] & 0xffffff) == Scanout::Rgb(0x7fff), "unpainted: the fighters' layers over the underlay rebuild the shown frame");
    auto bad = s; for (uint32_t& v : bad.fighters.underlay) v ^= 0x101010;
    Negative(bad.FighterMismatched() != 0, "unpainted: an underlay of other colours");
}

// The continue screen's doors: the fight's last frame stays between them though its palettes went to them, in 4:3 and past the wide frame's 400
// columns, where the doors' edge goes on in black; another page, or a mode that is not the match's end, shows itself.
void Doors() {
    constexpr int kDoor = 40; mk5wide::Layer<uint16_t> layer;
    const auto run = [&](bool wide, unsigned mode, int door, auto&& see) {
        Rig r; Book k; Sky(r, true); k.Palette(r, 0, kDusk, Clear(0x7fff)); Scanout s; bool stage = true;
        s.layers = &r.layers; k.Attach(s); s.look_mode = [=] { return mode; }; s.look_stage = [&] { return stage; }; if (wide) s.EnableWide(&layer, true);
        r.Render(s); r.Render(s); const auto was = wide ? s.wide_presentation : s.presentation; stage = false;
        k.Palette(r, 0, kDusk, Clear(0x03e0)); k.Palette(r, 1, 0xffc32a30, std::vector<uint16_t>(64, 0x5294)); r.Slot(0, kFighter); r.Queued(0x0105db70, kPlaneScroll);
        r.Draw(0, 0, Scanout::kFrameWidth, door, 0x0100, 0); r.Render(s); if (door == Scanout::kFrameHeight) r.Render(s); see(s, was); };
    const uint32_t grey = Scanout::Rgb(0x5294), green = Scanout::Rgb(0x03e0);
    run(false, 3, kDoor, [&](const Scanout& s, const auto& was) {
        Check((s.presentation[At(5, 5)] & 0xffffff) == grey && std::equal(was.begin() + kDoor * Scanout::kFrameWidth, was.end(), s.presentation.begin() + kDoor * Scanout::kFrameWidth), "doors: the fight as it stood under them, whatever its palettes hold now");
        Check(s.fighters.serial == s.frames && s.fighters.covered[At(110, 20)] == 0, "doors: the fighters' layers go on, none over a door"); });
    run(true, 3, kDoor, [&](const Scanout& s, const auto& was) { constexpr size_t W = Scanout::kWideWidth;
        Check((s.wide_presentation[5 * W + 3] & 0xffffff) == 0 && (s.wide_presentation[5 * W + W / 2] & 0xffffff) == grey && s.wide_presentation[100 * W + 3] == was[100 * W + 3], "doors: the wide frame's sides close with them"); });
    run(true, 3, Scanout::kFrameHeight, [&](const Scanout& s, const auto&) { constexpr size_t W = Scanout::kWideWidth;
        Check((s.wide_presentation[100 * W + 3] & 0xffffff) == 0 && (s.wide_presentation[100 * W + W / 2] & 0xffffff) == grey, "doors: shut, the sides stay black while the page still holds the fight's"); });
    run(false, 2, kDoor, [&](const Scanout& s, const auto&) { Negative((s.presentation[At(5, 100)] & 0xffffff) == green, "doors: a fight's own mode shows the page"); });
}

// The Graveyard's moon glows in HDR by the arcade's own shape; painted, it does not.
void Moonglow() {
    Rig r; Book k; Sky(r, false, false, 21); k.Palette(r, 0, 0xffcc9710, Clear(0x7fff)); Scanout s; s.layers = &r.layers; k.Attach(s); r.Render(s);
    const auto lit = [&] { return std::count_if(s.emissive.begin(), s.emissive.end(), [](uint8_t e) { return e & 1; }); };
    const auto arcade = lit(); s.art_.stage = mk3art::Stage::graveyard; r.Render(s); Check(arcade > 0 && lit() == 0, "graveyard: no arcade glow over the painted moon");
}

// The wide frame of the same: an arcade column shows the presentation's pixel; a margin only the layer shows, hard or soft, its pen's colour.
void Wide() {
    constexpr int W = Scanout::kWideWidth, M = mk5wide::kWideMargin; const uint32_t want = Scanout::Rgb(0x7e10);
    Rig r; Book k; Sky(r, false); k.Palette(r, 0, kDusk, Clear(0x7e10)); mk5wide::Layer<uint16_t> layer; Scanout s; s.layers = &r.layers; k.Attach(s); s.EnableWide(&layer, true); r.Render(s);
    for (int y = 0; y < Scanout::kFrameHeight; ++y) for (int x = 0; x < M; ++x) {
        const size_t left = size_t(y) * W + size_t(x), right = left + size_t(M + Scanout::kFrameWidth);
        s.wide_pens[left] = uint32_t(kDot) | Scanout::kWideSoftFlag; s.wide_pens[right] = kDot; s.wide_source[left] = s.wide_source[right] = Scanout::kRaw;
    }
    s.Present(r.palette); const auto at = [&](int x) { return s.wide_presentation[size_t(100) * W + size_t(x)] & 0xffffff; };
    Check(at(M + 5) == want && s.presentation[At(5, 100)] == want && at(M + Scanout::kFrameWidth + 5) == want, "wide: the arcade's columns and a hard margin");
    bool soft = true; for (const int sh : {16, 8, 0}) soft &= std::abs(int(at(M - 1) >> sh & 255) - int(want >> sh & 255)) <= 3;
    Check(soft, "wide: a soft margin of the same colour");
}

// The Bridge: its sky and the roofs before it share a palette, and are two layers; another stage's slot of it is not parted.
void Dusk() {
    const auto kind = [](uint8_t dot) {
        Rig r; Book k; Sky(r, false, false, dot); k.Palette(r, 0, kDusk, Clear(0x7fff)); k.Palette(r, 1, 0xffc3d1f0, Clear(0x7fff)); Scanout s; s.layers = &r.layers; s.stages = 1u << 5; s.look_camera = [] { return std::array<int, 2>{400, 0}; }; k.Attach(s);
        mk5stage::gpu_stages = 1u << (mk5stage::kStages3 + unsigned(mk3art::Stage::bridge) - 1); r.Render(s); r.Render(s); mk5stage::gpu_stages = 0;
        const auto& d = s.fighters.dressing.stage; return d.arena == mk5stage::kStages3 + unsigned(mk3art::Stage::bridge) ? int(d.kinds[At(5, 50)]) : -1; };
    Check(kind(kDot) == mk3art::kCloudL && kind(42) == mk3art::kLitL && kind(62) == mk3art::kLitL && kind(45) == mk3art::kCloudL, "bridge: the sky and the roofs before it");
    mk3art::Frame f; f.layer[3] = mk3art::kWallL; const auto was = f.Of(0x032a); f.dusk = 3; Check(was == mk3art::kWallL && f.Of(0x032a) == mk3art::kLitL && f.Of(0x0314) == mk3art::kWallL, "bridge: only the slot that holds the dusk is parted");
}
// The painted stages (mk3_art.hpp): the Subway's wall (slot 0's plane here) handed to the window once it has the stage ready.
void Painted() {
    constexpr unsigned kArena = mk5stage::kStages3 + unsigned(mk3art::Stage::subway); const uint32_t grey = Scanout::Rgb(0x5294);
    Rig r; Book k; Sky(r, true); k.Palette(r, 0, 0xffc32a30, std::vector<uint16_t>(64, 0x5294)); k.Palette(r, 1, 0xff9214a0, std::vector<uint16_t>(64, 0x5294));
    mk5wide::Layer<uint16_t> layer;
    const auto shown = [&](Scanout& s, uint32_t mask, uint32_t ready, bool wide) {
        mk5stage::gpu_stages = ready; s.layers = &r.layers; k.Attach(s); s.stages = mask; s.look_camera = [] { return std::array<int, 2>{400, -20}; };
        if (wide) s.EnableWide(&layer, true);
        r.Render(s); r.Render(s); mk5stage::gpu_stages = 0; };
    const uint32_t bit = 1u << (kArena - 1);
    Scanout off, late, on, wide; shown(off, 0, bit, false); shown(late, 1, 0, false); shown(on, 1, bit, false); shown(wide, 1, bit, true);
    Check(!off.fighters.dressing.stage && !late.fighters.dressing.stage, "painted: nothing for the window with the arena's bit off or the stage not ready");
    const auto& s = on.fighters.dressing.stage; Check(s.arena == kArena && s.world == 400 - mk5wide::kWideMargin && s.fall == 20 && s.light == 1, "painted: the Subway, where its camera stands");
    mk3art::Frame up; up.stage = mk3art::Stage::subway; up.risen = true; Check(up.Fall(-60) == 60 && up.Fall(253) == 90, "painted: down the page through the passage to the Street, across the camera's change of origin");
    Scanout doors; bool stage = false; int stands = 500; mk5stage::gpu_stages = bit; doors.layers = &r.layers; k.Attach(doors); doors.stages = 1; doors.look_stage = [&] { return stage; }; doors.look_camera = [&] { return std::array<int, 2>{stands, 0}; };
    r.Render(doors); r.Render(doors); const bool none = !doors.fighters.dressing.stage; stage = true; r.Render(doors); r.Render(doors); stage = false; stands = 0; r.Render(doors); r.Render(doors); r.Render(doors); mk5stage::gpu_stages = 0;
    Check(none && doors.fighters.dressing.stage.arena == kArena && doors.fighters.dressing.stage.wall == 500, "painted: the stage stays where it stood while the continue screen's doors close over it, and is none before a fight");
    Scanout walk; int at = 400; mk5stage::gpu_stages = bit; walk.layers = &r.layers; k.Attach(walk); walk.stages = 1; walk.look_camera = [&] { return std::array<int, 2>{at += 3, 0}; };
    r.Render(walk); r.Render(walk); r.Render(walk); mk5stage::gpu_stages = 0;
    Check(walk.fighters.dressing.stage.wall == at - 3 && walk.fighters.dressing.stage.world == at - 3 - mk5wide::kWideMargin, "painted: walking, the camera of the page shown, not the one after it");
    Scanout shaken; int high = 0; mk5stage::gpu_stages = bit; shaken.layers = &r.layers; k.Attach(shaken); shaken.stages = 1; shaken.look_camera = [&] { return std::array<int, 2>{400, high}; };
    high = -10; shaken.Built(); high = -16; r.Render(shaken); r.Render(shaken); Check(shaken.fighters.dressing.stage.fall == 10, "stage: the page stands where the game drew it, not where a blow's shake moved the camera after"); mk5stage::gpu_stages = 0;
    size_t wall = 0, front = 0; bool colours = true;
    for (size_t i = 0; i < s.kinds.size(); ++i) if (s.kinds[i] == mk3art::kWallL) { ++wall; colours &= s.colours[i] == (grey & 0xffffff); } else front += (s.kinds[i] & mk5stage::kStageFront) != 0;
    Check(wall > s.kinds.size() / 2 && colours, "painted: the wall's layer in the arcade's own colours");
    Check(!front, "painted: the scenery alone, nothing over it");
    mk3art::Frame f; f.stage = mk3art::Stage::subway; f.layer[0] = mk3art::kWallL; mk5stage::StagePass p; const std::vector<uint32_t> pens(0x8000, grey);   // wall, a palette of no layer, not known, a letter over the wall
    mk3art::Hand(f, 4, 1, 0, 0, 0, [](int part, int) { return part - 7; }, 0, 0, pens.data(), [](size_t i) { return std::array<mk3art::Dot, 4>{{{0, false}, {0x100, false}, {-1, false}, {0, true}}}[i]; }, p);
    Check(p.strike == 1 && p.bolt == 13 && p.head == -7, "painted: where the wide picture sets the far planes");
    mk5stage::StagePass lain; mk3art::Hand(f, 2, 1, 0, 0, 0, [](int, int) { return 0; }, 0, 0, pens.data(), [](size_t i) { return mk3art::Dot{0, true, i == 1}; }, lain);
    Check(lain.kinds == std::vector<uint8_t>{4 | mk5stage::kStageFront, 4 | mk5stage::kStageShadow}, "painted: a fighter's shadow is the stage's to make");
    f.risen = true; f.above = mk3art::Stage::street; mk5stage::StagePass flung; mk3art::Hand(f, 2, 1, 0, 0, 0, [](int, int) { return 0; }, 0, 0, pens.data(), [](size_t) { return mk3art::Dot{0, false, true}; }, flung); f.risen = false; f.above = mk3art::Stage::none;
    Check(flung.kinds == std::vector<uint8_t>{4, 4}, "painted: in a passage no shadow on a wall");
    f.stage = mk3art::Stage::pit; const auto open = [&](int fall) { mk5stage::StagePass q; mk3art::Hand(f, 2, 1, 0, 0, 0, [](int, int) { return 0; }, fall, 0, pens.data(), [](size_t i) { return i ? mk3art::Dot{-1, false, false, 0, true} : mk3art::Dot{0}; }, q); return q; };
    const auto falling = open(-40), standing = open(0); f.stage = mk3art::Stage::subway;
    Check(falling.kinds == std::vector<uint8_t>{4, mk3art::kSkyL} && !falling.colours[1] && standing.kinds == std::vector<uint8_t>{4, 4}, "painted: in the Pit's fall, where the game drew nothing the stage is open, not its neighbour's");
    Check(p.kinds == std::vector<uint8_t>{4, 4 | mk5stage::kStageFront, 4, 4 | mk5stage::kStageFront}, "painted: what is of no layer and what lies over the scenery stay the arcade's");
    const auto& w = wide.wide_fighters.dressing.stage; bool same = w.arena == kArena && w.world == 400 - (mk5wide::kWideMargin - wide.wide_shift) && w.kinds.size() == size_t(Scanout::kWideWidth) * Scanout::kFrameHeight;
    for (size_t i = 0; same && i < w.kinds.size(); ++i) if (const int a = wide.wide_source[i]; a >= 0) { const size_t n = i / Scanout::kWideWidth * Scanout::kFrameWidth + size_t(a); same = !(s.kinds[n] == mk3art::kWallL) || w.kinds[i] == s.kinds[n]; }
    Check(same, "painted: the wide frame hands the same layers at its own columns");
    const size_t under = size_t(100) * Scanout::kWideWidth + 9; for (size_t i = under - 1; i <= under; ++i) { wide.wide_source[i] = Scanout::kRaw; wide.wide_pens[i] = 0; }
    wide.wide_pens[under] = 0x7f00 | Scanout::kWideShade; mk5stage::gpu_stages = bit; wide.Present(r.palette); mk5stage::gpu_stages = 0;
    Check(w.kinds[under - 1] == mk3art::kWallL && w.kinds[under] == (mk3art::kWallL | mk5stage::kStageShadow), "painted: a shadow past the arcade's edge is the stage's to make too");
    layer.booked_pointer[5] = 0xffc317d0; wide.wide_pens[under] = Scanout::kWideColour | 5u << 24 | 0x5294; wide.wide_pens[under - 1] = Scanout::kWideColour | 6u << 24 | 0x5294; mk5stage::gpu_stages = bit; wide.Present(r.palette); mk5stage::gpu_stages = 0;
    Check(w.kinds[under] == mk3art::kMidL && w.colours[under] == (grey & 0xffffff) && w.kinds[under - 1] == mk3art::kOut, "painted: art the game has not loaded yet has its layer by its ROM palette, and none of another palette's");
    {   // four walls, the last loaded after the stage was darkened
        std::array<uint32_t, 4> held{0xffc32a30, 0xffc30bb0, 0xffc32e40, 0xffc317d0}; std::vector<uint16_t> now(0x8000, uint16_t(10 << 10 | 10 << 5 | 10)); std::fill_n(now.begin() + 0x300, 256, uint16_t(20 << 10 | 20 << 5 | 20));
        const auto read = [&] { mk3art::Frame q; mk5stage::gpu_stages = bit; q.Read(1, [&](unsigned slot) { return slot < 4 ? held[slot] : 0u; }, [&](uint32_t at) { return std::find(held.begin(), held.end(), at) != held.end() ? 64 : 20 << 10 | 20 << 5 | 20; }, now); mk5stage::gpu_stages = 0; return q; };
        const mk3art::Frame q = read(); mk5stage::StagePass seam; std::vector<uint32_t> c(0x8000, 0x505050); std::fill_n(c.begin() + 0x300, 256, 0xa0a0a0u);
        mk3art::Hand(q, 2, 1, 0, 0, 0, [](int, int) { return 0; }, 0, 0, c.data(), [](size_t i) { return mk3art::Dot{i ? 0x300 : 0}; }, seam);
        Check(seam.colours == std::vector<uint32_t>{0x505050, 0x505050}, "painted: art loaded after a finishing move darkened the stage is as dark as the rest");
        std::fill(now.begin(), now.end(), uint16_t(20 << 10 | 20 << 5 | 20)); std::fill_n(now.begin() + 0x100, 256, uint16_t(18 << 10 | 18 << 5 | 18));
        Check(read().level == std::array<uint16_t, 128>{}, "painted: with the stage lit nothing is levelled");
    }
    for (unsigned i = 0; i < 128; ++i) r.palette[i] = uint16_t(10 << 10 | 10 << 5 | 10);
    Scanout half; shown(half, 1, bit, false); Check(std::abs(half.fighters.dressing.stage.light - .5f) < .02f, "painted: the stage follows the game's fade");
}
// The Subway's passage to the Street: the window paints both, each on its side of the broken road, or the one it has ready;
// and the Street's open sky, which no scenery draws, is a layer of it with the game's letters over it.
void Passage() {
    using mk3art::Stage; constexpr uint32_t kSubway = 0xffc32a30, kHouses = 0xffc39440, kUnder = 1, kOver = 2; Rig r; Book k; const std::vector<uint16_t> grey(64, 0x5294);
    const auto bit = [](Stage s) { return uint64_t(1) << (mk5stage::kStages3 + unsigned(s) - 1); }; const uint64_t both = bit(Stage::subway) | bit(Stage::street);
    k.Palette(r, 0, kClear3, grey); k.Palette(r, 1, kHouses, grey); k.Palette(r, 2, kSubway, grey);
    const auto read = [&](uint32_t mask, uint64_t ready) { mk3art::Frame f; mk5stage::gpu_stages = ready; f.Read(mask, [&](unsigned s) { return k.slots[s]; }, [&](uint32_t at) { const auto it = k.rom.find(at); return it == k.rom.end() ? uint16_t(0) : it->second; }, r.palette); mk5stage::gpu_stages = 0; return f; };
    const std::vector<uint32_t> pens(0x8000, 0x808080); const auto hand = [&](const mk3art::Frame& f) { mk5stage::StagePass p; mk3art::Hand(f, 3, 40, 400, 173, 67, [](int part, int camera) { return part + (camera == 173 ? 100 : 0); }, f.Fall(-60), 0, pens.data(), [](size_t i) { return mk3art::Dot{int(i % 3) << 8}; }, p); return p; };   // a slot a column; the broken ground ends at row 27
    const auto two = hand(read(kUnder | kOver, both)), lower = hand(read(kUnder, both)), upper = hand(read(kOver, both));
    Check(two.arena == mk5stage::kStages3 + unsigned(Stage::subway) && two.above.arena == mk5stage::kStages3 + unsigned(Stage::street) && two.fall == 60 && two.above.fall == 60 - mk3art::kPassage && two.above.edge == 60 - mk3art::kEdge, "passage: the two arenas, the Street a passage up the page");
    Check(two.above.strike == 16 && two.above.bolt == 26 && two.above.head == 0 && two.above.world == 333 && two.above.wall == 400 && two.world == 106 && two.wall == 173 && two.bolt == 100 + mk3art::kPlanes[1][1] && upper.world == 333 && two.kinds[0] == mk3art::kWallL && two.kinds[90] == mk3art::kSkyL && two.kinds[91] == mk3art::kWallL && two.kinds[92] == mk3art::kWallL, "passage: the Street's own planes, and the layers of both, the broken ground out to the edge; each where its own camera left it");
    Check(lower.arena == two.arena && !lower.above.arena && lower.fall == 60 && (lower.kinds[91] & mk5stage::kStageFront) && lower.kinds[92] == mk3art::kWallL, "passage: the Street's bit off, its pixels are the arcade's");
    Check(upper.arena == two.above.arena && !upper.above.arena && upper.fall == two.above.fall && (upper.kinds[2] & mk5stage::kStageFront) && upper.kinds[1] == mk3art::kWallL, "passage: the Street alone, where the two have it");
    Check(!read(kUnder | kOver, 0) && hand(read(kUnder | kOver, bit(Stage::street))).arena == upper.arena, "passage: one not ready is the arcade's");
    k.slots[2] = 0; const auto fight = read(kUnder | kOver, both); Check(fight.stage == Stage::street && !fight.low && fight.Fall(0) == 0, "passage: a fight on the Street is no passage");
    k.slots[1] = 0xffc2de30; k.slots[2] = 0xffc36920; const auto bank = hand(read(4, bit(Stage::bank)));   // to the Rooftop, not ready: the sky's palette is of both
    Check(bank.arena == mk5stage::kStages3 + unsigned(Stage::bank) && (bank.kinds[30] & mk5stage::kStageFront) && (bank.kinds[32] & mk5stage::kStageFront) && bank.kinds[90] == mk3art::kSkyL && bank.kinds[92] == mk3art::kWallL, "passage: over the Bank, what the Rooftop shares with it is the arcade's");
    const auto roof = hand(read(12, bit(Stage::bank) | bit(Stage::rooftop))); Check(roof.arena == bank.arena && roof.above.arena == mk5stage::kStages3 + unsigned(Stage::rooftop) && roof.above.head == mk3art::kPlanes[4][2] && !(roof.kinds[31] & mk5stage::kStageFront), "passage: the Bank and the Rooftop, both painted");
    k.slots[1] = 0xffc4f230; k.slots[2] = 0xffc35390; const auto balcony = hand(read(80, bit(Stage::balcony)));   // up from the Soul Chamber, not ready
    Check(balcony.arena == mk5stage::kStages3 + unsigned(Stage::balcony) && !balcony.above.arena && balcony.fall == 60 - mk3art::kPassage && balcony.kinds[1] == mk3art::kWallL && (balcony.kinds[30 * 3 + 1] & mk5stage::kStageFront), "passage: the Balcony over the arcade's own Soul Chamber");
    const auto soul = hand(read(80, bit(Stage::soul) | bit(Stage::balcony))); Check(soul.arena == mk5stage::kStages3 + unsigned(Stage::soul) && soul.above.arena == balcony.arena && soul.above.head == mk3art::kPlanes[5][2] && soul.bolt == 100 + mk3art::kPlanes[9][1] && !((soul.kinds[31] | soul.kinds[92]) & mk5stage::kStageFront), "passage: the Soul Chamber and the Balcony, both painted");
    k.slots[1] = 0xffc4fe60; k.slots[2] = 0; const auto dorfen = read(16, bit(Stage::balcony) | bit(Stage::dorfen)); k.slots[2] = 0xffc4f230; const auto walls = read(16, bit(Stage::balcony) | bit(Stage::dorfen));   // the hall's own palette is of both
    k.slots[2] = 0xffc35390; k.slots[3] = 0xffc4f230; const auto up = read(80, bit(Stage::soul) | bit(Stage::balcony) | bit(Stage::dorfen)); k.slots[3] = 0;
    Check(dorfen.stage == Stage::dorfen && !dorfen.risen && walls.stage == Stage::balcony && up.stage == Stage::soul && up.above == Stage::balcony, "Noob's Dorfen: the hall with no walls; with them, in a fight or over the Soul Chamber, the Balcony");
    k.slots[1] = 0xffc51550; k.slots[2] = mk3art::kHill; const auto portal = read(1 << 11, bit(Stage::hidden));
    Check(portal.stage == Stage::hidden && portal.Of(0x0120) == mk3art::kFloorL && portal.Of(0x0205) == mk3art::kFarL && portal.Of(0x0204) == mk3art::kMoonL && !read(2047, bit(Stage::hidden)) && !read(1 << 11, bit(Stage::dorfen)),
        "the Hidden Portal: a place of its own, its hills and the vortex parted by their pens");
    k.slots[1] = kHouses; k.slots[2] = 0;

    // The arena above as the page shows it: 64 columns, its broken ground from the 6th on, its city from the 11th to the 51st, 7 rows behind the camera.
    { mk3art::Frame f; f.stage = Stage::bank; f.above = Stage::rooftop; f.risen = true; constexpr int kFoot = 90, kEnd = 83; mk5stage::StagePass p;
      const auto page = [&](int slope) { p.above = {24, kFoot + mk3art::kEdge - mk3art::kPassage, kFoot}; p.colours.assign(64 * 120, 0); p.kinds.assign(64 * 120, mk3art::kSkyL);
          for (int y = 0; y < kEnd; ++y) for (int x = 0; x < 64; ++x) { const size_t i = size_t(y * 64 + x); if (y >= kEnd - mk3art::kGround ? x >= 5 : x >= 10 + slope * y && x <= 50) p.kinds[i] = y >= kEnd - mk3art::kGround ? mk3art::kWallL : mk3art::kFarL; p.colours[i] = uint32_t(x); }
          mk3art::Rise(f, 64, 120, kEnd, p); };
      page(0); const auto seen = p.kinds; const std::vector<uint32_t> pens(0x8000); for (unsigned n = 0; n < 16; ++n) f.layer[n] = mk3art::Layer(n);
      const auto put = [&](int foot) { mk5stage::StagePass q; mk3art::Hand(f, 64, 120, 400, 400, 67, [](int, int) { return 0; }, foot + mk3art::kEdge - (f.low ? mk3art::kPassage : 0), 0, pens.data(), [&](size_t i) { return mk3art::Dot{seen[i] << 8}; }, q); return q; };
      const auto both = put(kFoot); Check(both.above.edge == kEnd && both.above.fall == kEnd + mk3art::kEdge - mk3art::kPassage, "passage: the arena above stands where its broken ground does");
      f.above = Stage::none; f.stage = Stage::rooftop; f.low = true; bool own = true;
      for (const int foot : {kFoot, kEnd - 7}) { const auto q = put(foot); own &= q.fall == kEnd + mk3art::kEdge - mk3art::kPassage && q.kinds[(kEnd - 1) * 64 + 9] == mk3art::kWallL && (q.kinds[kEnd * 64 + 9] & mk5stage::kStageFront); }
      Check(own, "passage: over an arena of the arcade's its last row is painted, the next one is not, the page late or not");
      f = {}; f.stage = Stage::bank; f.above = Stage::rooftop; f.risen = true;
      Check(p.kinds[40 * 64] == mk3art::kWallL && p.colours[40 * 64] == 9 && p.kinds[(kEnd + 1) * 64] == mk3art::kSkyL, "passage: the broken ground goes on to the frame's edge, mirrored");
      Check(p.kinds[5 * 64] == mk3art::kFarL && p.colours[5 * 64 + 9] == 10 && p.kinds[5 * 64 + 63] == mk3art::kFarL, "passage: so does a city cut at one column");
      page(1); Check(p.kinds[5 * 64] == mk3art::kSkyL && p.kinds[5 * 64 + 63] == mk3art::kFarL, "passage: a skyline of its own is no cut"); }
    // The sides of a passage (six columns, the arcade's two in the middle): what stood past the arcade's screen goes down with the stage when the game lets it go.
    { mk3art::Sides sides; mk3art::Frame f; f.stage = Stage::bank; mk5stage::StagePass p; const auto step = [&](int fall, bool risen, uint8_t kind, int world = 9) { f.risen = risen; p.arena = 23; p.world = world; p.fall = fall; p.kinds.assign(6 * 40, kind); p.colours.assign(6 * 40, kind); sides.Keep(f, 6, 40, 2, 2, p); };
      step(4, false, mk3art::kWallL); step(10, false, mk3art::kSkyL); Check(p.kinds[20 * 6] == mk3art::kSkyL, "sides: a fight keeps its own");
      step(12, true, uint8_t(mk3art::kSkyL | mk5stage::kStageFront)); Check(p.kinds[12 * 6] == (mk3art::kWallL | mk5stage::kStageFront) && p.colours[39 * 6 + 5] == mk3art::kWallL && !((p.kinds[20 * 6 + 2] ^ p.kinds[11 * 6]) & 15), "sides: the wall goes down in a passage, neither in the arcade's columns nor over the stage");
      step(12, true, mk3art::kSkyL, 8); Check(p.kinds[20 * 6] == mk3art::kSkyL, "sides: not from another place");
      const auto rows = [&](int fall, int at, bool risen) { f.risen = risen; p.fall = fall; for (size_t i = 0; i < p.kinds.size(); ++i) { const int y = int(i / 6) - at; p.kinds[i] = y < 0 ? mk3art::kSkyL : mk3art::kWallL; p.colours[i] = y < 0 ? 0 : uint32_t(y + 1); } sides.Keep(f, 6, 40, 2, 2, p); };
      rows(4, 4, false); rows(16, 10, true); Check(p.fall == 10, "sides: the lights go down with the stage, not with the camera's shake"); rows(12, 12, true); Check(p.fall == 12, "sides: and with the camera when it holds"); rows(2, 2, true); Check(p.fall == 2, "sides: the first rows of a passage, fewer than the shake looked for"); }
    std::fill(r.gfx.begin(), r.gfx.end(), uint8_t(33)); r.Direct(0xff8052b0); r.Draw(0, 0, Scanout::kFrameWidth, Scanout::kFrameHeight, 0, 0, true);   // pen 0021
    r.Queued(0x0105db70, kPlaneScroll); r.Draw(0, 100, Scanout::kFrameWidth, 60, 0x0100, 0); r.Direct(0xffa99ad0); r.Draw(50, 90, 20, 20, 0x0500, 0);   // houses, and letters over both
    Scanout s; s.layers = &r.layers; k.Attach(s); s.stages = kOver; s.look_camera = [] { return std::array<int, 2>{400, 0}; }; mk5stage::gpu_stages = both; r.Render(s); r.Render(s); mk5stage::gpu_stages = 0;
    const auto& d = s.fighters.dressing.stage.kinds; Check(d.size() == s.frame.size() && d[At(10, 50)] == mk3art::kSkyL && d[At(10, 120)] == mk3art::kWallL, "passage: the open sky is the stage's");
    Check(d.size() == s.frame.size() && d[At(55, 95)] == (mk3art::kSkyL | mk5stage::kStageFront) && d[At(55, 105)] == (mk3art::kWallL | mk5stage::kStageFront), "passage: letters show over the sky as over the houses");
    k.slots[2] = kSubway; std::array<int, 2> stood{173, -60}; Scanout rise; rise.layers = &r.layers; k.Attach(rise); rise.stages = kUnder | kOver; rise.look_camera = [&] { return stood; };
    mk5stage::gpu_stages = both; for (int i = 0; i < 3; ++i) r.Render(rise); stood = {400, 253}; for (int i = 0; i < 3; ++i) r.Render(rise); mk5stage::gpu_stages = 0; k.slots[2] = 0;
    k.slots[2] = kSubway; std::array<uint32_t, 2> side{}; bool own = false; mk5wide::Layer<uint16_t> layer;   // the wide page of a passage has soft sides
    bool stones = false;
    for (const uint64_t ready : {both, bit(Stage::subway), bit(Stage::street)}) {
        Scanout w; w.layers = &r.layers; k.Attach(w); w.stages = kUnder | kOver; w.look_camera = [&] { return stood; }; w.EnableWide(&layer, true); r.Render(w);
        const size_t i = size_t(120) * Scanout::kWideWidth + 40, high = i - 100 * Scanout::kWideWidth; for (const size_t at : {i, high}) { w.wide_pens[at] = 0x0705; w.wide_source[at] = Scanout::kRaw; } w.wide_soft_work = true;
        mk5stage::gpu_stages = ready; w.Present(r.palette); mk5stage::gpu_stages = 0;
        if (ready == bit(Stage::street)) { stones = (w.wide_frame[high] & 0xffffff) == Scanout::Rgb(r.palette[0x0705]) && (w.wide_frame[i] & 0xffffff) == side[1]; continue; }
        side[ready != both] = w.wide_frame[i] & 0xffffff; if (ready == both) own = side[0] == Scanout::Rgb(r.palette[0x0705]);
    }
    k.slots[2] = 0; Check(own && side[0] != side[1], "passage: two painted stages keep the margins' own pixels (falling stones), one keeps the soft sides");
    Check(stones, "passage: the upper one alone keeps them down to its broken ground");
    {   // past the wide camera's stop: what the counters cover is the wide page's own
        Scanout w; w.layers = &r.layers; k.Attach(w); w.stages = kOver; w.look_camera = [] { return std::array<int, 2>{400, 0}; }; w.EnableWide(&layer, true); r.Render(w);
        const size_t i = size_t(50) * Scanout::kWideWidth + mk5wide::kWideMargin + 10; w.wide_source[i] = 10; w.wide_shift_work = -20; w.wide_under.assign(w.wide_pens.size(), 0xffff); w.wide_under[i] = 0x0120;
        const size_t body = size_t(120) * Scanout::kWideWidth + mk5wide::kWideMargin + 30, rim = size_t(120) * Scanout::kWideWidth + 5; k.slots[3] = 0xffc3a850;   // a fighter over the houses, who stands with the world, and one in the margin: the clouds are behind them
        w.wide_source[body] = 10; w.wide_source[rim] = Scanout::kRaw; w.wide_pens[rim] = 0x0500; w.wide_under[body] = w.wide_under[rim] = 0x0320;
        mk5stage::gpu_stages = both; w.Present(r.palette); mk5stage::gpu_stages = 0; const auto& kinds = w.wide_fighters.dressing.stage.kinds;
        Check(kinds.size() > i && kinds[i] == (mk3art::kWallL | mk5stage::kStageFront), "painted: past the wide camera's stop the counters cover what the wide page has there");
        Check(kinds[body] == mk3art::kCloudL && kinds[rim] == (mk3art::kCloudL | mk5stage::kStageFront), "painted: past the wide camera's stop, and in the margins, so does a fighter"); k.slots[3] = 0;
    }
    const auto& u = rise.fighters.dressing.stage; Check(u.above.arena && u.wall == 173 && u.above.wall == 400, "passage: the game moves the camera to the Street's middle, the Subway's lights stay where it stood");
}
// The Pit's lamps hang where their plane stands; one seen whole beside it (a finishing move leaves the plane still) says how far that slipped, nothing else does.
void Hanging() {
    mk3art::Lamps lamps; mk5stage::StagePass s; s.arena = mk5stage::kStages3 + unsigned(mk3art::Stage::pit); constexpr unsigned kW = 400;
    const auto hang = [&](int wall, int first, int rows, int body) {
        s.kinds.assign(size_t(kW) * 60, mk3art::kFarL); s.wall = wall; s.head = 0;
        for (int y = 0; y < rows; ++y) for (const int x : {first, first + 133}) for (int c = 0; c < (y < 14 ? 35 : 3); ++c) if (x + c >= 0 && x + c < int(kW)) s.kinds[size_t(y) * kW + size_t(x + c)] = mk3art::kLitL;
        for (int y = 0; y < 12 && body >= 0; ++y) for (int c = 0; c < 34; ++c) s.kinds[size_t(30 + y) * kW + size_t(body + c)] = mk3art::kLitL | mk5stage::kStageFront;   // of a falling body
        lamps.Find(s, kW, 67); return s.head; };
    Check(hang(400, 115, 15, -1) == 182 && hang(400, 115, 15, 100) == 182, "lamps: where their plane stands, a body before one or not");
    Check(hang(140, 20, 15, -1) == 247 && lamps.slip == 0, "lamps: another whole one far from there is none of them");
    Check(hang(400, 120, 15, -1) == 187 && hang(400, 125, 5, 100) == 187 && hang(396, 0, 0, -1) == 188, "lamps: their plane left still: as the last whole one said");
    s.kinds.assign(s.kinds.size(), mk3art::kFarL); for (int y = 0; y < 15; ++y) for (int c = 0; c < (y < 14 ? 35 : 3); ++c) s.kinds[size_t(y) * kW + size_t(172 + c)] = mk3art::kLitL;
    lamps.slip = 0; s.wall = 172; s.head = 34; lamps.Find(s, kW, 67); Check(s.head == 239, "lamps: a finishing move begins with them at the arcade's own place");
    s.arena = 1; s.head = 5; lamps.Find(s, kW, 67); Check(s.head == 5 && !lamps.slip, "lamps: the Pit's alone");
}
// The columns a far plane stands off the arcade's place, asked for the page shown (PlaneOff), are those its scroll was moved by (PlaneScroll).
void PlanesApart() {
    mk5wide::Layer<uint16_t> l; l.even = l.fight = true; l.limits = {0, 801, 1}; l.ratio[1] = {2, 8}; l.ratio[3] = {5, 8}; l.ratio[4] = {13, 16}; bool same = true; int most = 0;
    for (int camera = 400; camera >= 0; --camera) for (const auto& [slot, part, first] : {std::array<int, 3>{1, 4, 111}, {3, 10, 461}, {4, 13, 600}}) {
        l.shift = mk5wide::WindowShift(camera, 0, 801); const int32_t scroll = first * 65536 + camera * part * 4096;
        const int moved = (l.PlaneScroll(unsigned(slot), scroll, camera, int64_t(l.shift) * 65536) >> 16) - (scroll >> 16);
        same &= l.PlaneOff(part * 2, camera, l.shift) == moved; most = std::max(most, moved);
    }
    Check(same && most > 40, "painted: the light stands with the planes the wide picture moves");
    l = {}; l.even = l.fight = true; l.limits = {4, 797, 1}; l.ratio[7] = {13, 16}; std::array<int, 2> stands{1 << 20, -(1 << 20)};   // the Bridge's camera starts at 4
    for (int camera = 797; camera >= 4; --camera) {
        l.shift = mk5wide::WindowShift(camera, 4, 797); const int32_t scroll = -8 * 65536 + camera * 13 * 4096;
        const int apart = (l.PlaneScroll(7, scroll, camera, int64_t(l.shift) * 65536) >> 16) - ((camera * 26 >> 5) + l.PlaneOff(26, camera, l.shift));
        stands = {std::min(stands[0], apart), std::max(stands[1], apart)};
    }
    Check(stands[0] == stands[1], "painted: the art never shakes on its plane, the camera's limit not 0 either");
    l.limits = {0, 801, 1}; l.fight = false; Check(l.PlaneOff(20, 400, 0) == 0, "painted: out of a fight they keep the arcade's place");
}
// A painted stage's floor blood: the splashes the arcade's walker leaves out past its edges join the page once, and the flat picture of one at rest is off the frame.
void Liquid() {
    using Blood = mk3::FloorBlood; Rig r; Book k; Sky(r, true); auto& b = r.layers.blood; b.shape.assign(size_t(Blood::kWidth) * Blood::kHeight, 1); b.stamp = mk5gore::Stamp(b.shape.data(), Blood::kWidth, Blood::kHeight);
    std::vector<uint16_t> ram(0x80000); const auto put = [&](uint32_t bit, uint32_t v) { ram[(bit - 0x01000000) / 16] = uint16_t(v); ram[(bit - 0x01000000) / 16 + 1] = uint16_t(v >> 16); };
    const auto word = [&](uint32_t bit) { return ram[(bit - 0x01000000) / 16]; };
    constexpr uint32_t kObject = 0x01010000, kPage = 56, kCamera = 300; put(Blood::kPage, kPage); put(Blood::kArenaShown, 1); put(kObject + 0x1a0, Blood::kFrame); put(kObject + 0x140, 0x0300);
    std::array<uint32_t, 16> drawer{}, walk{}; drawer[0] = kObject; drawer[4] = walk[4] = kCamera; drawer[5] = kPage; drawer[10] = 200u << 16 | (kPage + 420); walk[0] = Blood::kWorldList;
    b.Beyond(drawer.data(), word); b.Step(Blood::kWalk, walk.data(), ram, &r.palette);
    Check(b.pools[0].size() == 1 && b.pools[0][0].stain.x == int(kPage) + 420 && b.pools[0][0].stain.y == 200 && b.pools[0][0].slot == 0x0300 && b.beyond.empty(), "liquid: a splash past the arcade's edge lies on the page");
    b.Step(Blood::kEnqueue, drawer.data(), ram, &r.palette); Check(b.pools[0].size() == 1, "liquid: one splash seen by both walks lies there once");
    b.landings = {{{-7, -27, 4}, {-2, -32, 3}}};   // the same splash while it falls: its pool grows where it will lie
    for (const size_t n : {0u, 1u}) for (const bool flip : {false, true}) {
        put(kObject + 0x1a0, Blood::kLandings[n]); put(kObject + 0xf0, flip ? 0x10 : 0); b.Step(Blood::kEnqueue, drawer.data(), ram, &r.palette); const auto& s = b.pools[0][0].stain; const auto& at = b.landings[n];
        Check(b.pools[0].size() == 1 && s.part == Blood::kGrown[n] && s.flip == flip && s.x == int(kPage) + 420 + (flip ? at.flipped : at.x) && s.y == 200 + at.y && b.pools[0][0].slot == 0xffff, "liquid: a falling splash's pool, part of it, under the arcade's picture");
    }
    put(kObject + 0xf0, 0);
    put(kObject + 0x1a0, 0xffc80000); b.Beyond(drawer.data(), word); Check(b.beyond.empty(), "liquid: another object is no splash");
    b.Step(Blood::kWalk, walk.data(), ram, &r.palette); Check(b.pools[0].empty(), "liquid: gone with its object");
    k.Palette(r, 0, 0xffc32a30, std::vector<uint16_t>(64, 0x5294)); Scanout s; s.layers = &r.layers; k.Attach(s); s.stages = 1; s.look_camera = [] { return std::array<int, 2>{400, 0}; };
    mk5stage::gpu_stages = 1u << (mk5stage::kStages3 + unsigned(mk3art::Stage::subway) - 1); r.Render(s); r.Render(s); mk5stage::gpu_stages = 0;
    auto& f = s.fighters; auto& d = f.dressing.stage; const size_t n = size_t(Scanout::kFrameWidth) * Scanout::kFrameHeight; std::vector<uint32_t> pens(n, 0x0305); pens[At(205, 200)] = 0x0205;   // a foot over the splash
    d.kinds.assign(n, uint8_t(mk3art::kFloorL | mk5stage::kStageFront)); f.opaque_order.assign(n, 7); s.gore_ = {{{200, 198}, 0x0300, kObject}};
    s.Bleed(f, pens, Scanout::kFrameWidth, 0); const size_t in = At(204, 200), foot = At(205, 200), out = At(204, 215);
    Check(d.gore && d.kinds[in] == mk3art::kFloorL && !f.opaque_order[in] && d.colours[in] >> 24, "liquid: the arcade's flat splash makes room for the liquid one");
    Check((d.kinds[foot] & mk5stage::kStageFront) && f.opaque_order[foot] == 7 && (d.kinds[out] & mk5stage::kStageFront) && !(d.colours[out] >> 24), "liquid: a foot over it and the floor beside it stay");
}
// Run-ahead (F6): a frame run from a snapshot and undone leaves the painted stage and the blood on its floor as they were.
// A page whose picture stops 6 columns short is closed (mk5wide::CloseEnds); a fight's never, nor the attract's demo fight's, nor the frames
// right after its palettes went. An arena's limits alone, which the attract's pages keep, hold nothing back.
void Ends() {
    Rig r; Book k; auto pens = Clear(0x5294); pens[0] = 0; k.Palette(r, 0, 0xffc00000, pens);
    for (size_t i = 0; i < r.gfx.size(); ++i) r.gfx[i] = i % 3 ? kDot : uint8_t(1);
    r.Slot(0, kFighter); r.Queued(0x0105db70, kPlaneScroll); r.Draw(0, 0, Scanout::kFrameWidth - 6, Scanout::kFrameHeight, 0x0000, 0);
    Scanout s; s.layers = &r.layers; k.Attach(s); s.look_mode = [] { return 1u; }; s.look_camera = [] { return std::array<int, 2>{400, 0}; };
    bool stage = false, fight = false; s.look_stage = [&] { return stage; }; s.look_fight = [&] { return fight; };
    const auto closed = [&] { r.Render(s); return (s.presentation[At(Scanout::kFrameWidth - 1, 100)] & 0xffffff) != 0; };
    Check(closed(), "ends: a page's short end is closed");
    stage = true; Check(closed(), "ends: also under an arena's limits");
    k.slots[9] = mk3art::kKeys[1].palette; Negative(!closed(), "ends: the demo fight's stays");
    k.slots[9] = 0; Negative(!closed(), "ends: also in the frame after its palettes went");
    closed(); Check(closed(), "ends: the next page is closed again");
    stage = false; fight = true; Negative(!closed(), "ends: a fight's stays");
}
void Storm() {
    constexpr unsigned arena = mk5storm::Storm::soul;
    for (bool wide : {false, true}) {
        Rig r; Book k; Sky(r, true); k.Palette(r, 0, 0xffc35390, Clear(0x5294));
        Scanout s; s.layers = &r.layers; k.Attach(s); s.stages = 1u << 6;
        mk5wide::Layer<uint16_t> layer;
        if (wide) s.EnableWide(&layer, true);
        mk5stage::gpu_stages = 1u << (arena - 1);
        s.look_camera = [] { return std::array<int, 2>{400, 0}; };
        unsigned mode = 7; s.look_mode = [&] { return mode; };
        r.Render(s);
        Check(!s.storm.arena && !s.thunder.arena, "storm: no cue in round introduction");
        mode = 2; s.unseen = true;
        mk5stage::gpu_stages = 0;
        for (unsigned i = 0; i < 274; ++i) {
            if (i == 120 && wide) mk5stage::gpu_stages = 1u << (arena - 1);
            s.Present(r.palette);
        }
        Check(s.storm.next == s.frames && !s.thunder.arena, "storm: count held frames once");
        if (!wide) {
            s.Present(r.palette);
            Check(!s.thunder.arena && !s.storm.last, "storm: no thunder until the stage can show lightning");
            mk5stage::gpu_stages = 1u << (arena - 1);
        }
        mk2::state::Snapshot undo; const auto fields = [&](auto& a) { a(s); };
        undo.Save(fields); s.Present(r.palette); undo.Load(fields);
        Check(!s.thunder.arena && !s.storm.last, "storm: undo a speculative strike");
        s.unseen = false; r.Render(s);
        const auto& stage = (wide ? s.wide_fighters : s.fighters).dressing.stage;
        Check(stage.arena == arena && stage.storm == 0 && s.thunder.arena == arena && s.thunder.cursor == -31680,
              "storm: lightning and sound share the five second cue");
        mode = 5; r.Render(s);
        Check(stage.storm < 0 && !s.thunder.arena && !s.storm.arena, "storm: cancel a pending sound after the round");
        mk5stage::gpu_stages = 0;
    }
}

void Undone() {
    std::vector<int> walked[2]; std::vector<mk3::FloorBlood::Splash> left[2];
    for (const int ahead : {0, 1}) {
        Rig r; Book k; Sky(r, true); k.Palette(r, 0, 0xffc32a30, std::vector<uint16_t>(64, 0x5294)); Scanout s; s.layers = &r.layers; k.Attach(s); s.stages = 1;
        s.look_camera = [&] { return std::array<int, 2>{400 + 3 * int(s.frames), 0}; }; mk5stage::gpu_stages = 1u << (mk5stage::kStages3 + unsigned(mk3art::Stage::subway) - 1);
        mk2::state::Snapshot undo; const auto fields = [&](auto& a) { a(s, r.layers); };
        using Blood = mk3::FloorBlood; auto& b = r.layers.blood; b.shape.assign(size_t(Blood::kWidth) * Blood::kHeight, 1); b.stamp = mk5gore::Stamp(b.shape.data(), Blood::kWidth, Blood::kHeight);
        for (int n = 0; n < 5; ++n) {
            b.pools[0].push_back({{int16_t(n), 200}, 0x0300, 0});
            if (ahead) { undo.Save(fields); r.Render(s); b.pools[0].clear(); b.beyond.push_back({}); b.liquid = false; undo.Load(fields); Check(b.beyond.empty() && b.liquid == (n > 0), "undone: the blood past the edges, and liquid"); }
            r.Render(s); const auto& g = s.fighters.dressing.stage; walked[ahead].insert(walked[ahead].end(), {int(g.arena), g.world, g.wall, int(g.tick), int(s.gore_.size())});
        }
        mk5stage::gpu_stages = 0; left[ahead] = r.layers.blood.pools[0];
    }
    Check(walked[0].back() > 0 && walked[0][20] > 0 && walked[0] == walked[1] && left[0].size() == 5 && left[1].size() == 5, "undone: the stage, its camera and the blood go on as without the frame ahead");
}
}
int main() {
    Ends(); Storm(); Undone(); Hanging(); PlanesApart(); Liquid(); Painted(); Passage(); Doors(); Unpainted(); Moonglow(); Wide(); Dusk();
    std::printf("{\"checks\":%d,\"failures\":%d,\"negatives\":%d,\"detected\":%d}\n", checks, failures, negatives, detected);
    return failures || detected != negatives;
}
