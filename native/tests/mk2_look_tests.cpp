// MK2 Remastered's painted stages (mk2_art.hpp) in the scanout: the arcade's own picture wherever the window does not paint one,
// what the window is handed where it does, the pages held between two screens. Invented colours, no ROM byte.
#include "../mk2/mk2_scanout.hpp"
#include "../mk2/mk2_state_io.hpp"
#include <iostream>
#include <stdexcept>

namespace {
int failures = 0;
void check(bool ok, const char* what) { if (!ok) { std::cerr << "FAIL: " << what << '\n'; ++failures; } }

struct Board {
    std::vector<uint8_t> rom = std::vector<uint8_t>(0x60400);
    std::vector<uint16_t> ram = std::vector<uint16_t>(0x60000);
    mk2::BootVideo video;
    mk2::BoardBootControls board;
    // A ROM palette at `pointer` (count, then its colours), held by `slot` with the palette RAM at full light.
    void Palette(unsigned slot, uint32_t pointer, std::initializer_list<uint16_t> colours) {
        const size_t at = (pointer - 0xff800000u) / 8; size_t k = 0;
        rom[at] = uint8_t(colours.size());
        for (const uint16_t c : colours) { rom[at + 2 + 2 * k] = uint8_t(c); rom[at + 3 + 2 * k] = uint8_t(c >> 8); video.palette_ram[slot * 256 + k++] = c; }
        const size_t i = (mk2::wide::kPaletteTable + slot * mk2::wide::kPaletteEntry - 0x01000000) / 16;
        ram[i] = uint16_t(pointer); ram[i + 1] = uint16_t(pointer >> 16);
    }
    void Mode(uint16_t mode) { ram[(mk2::wide::kMode - 0x01000000) / 16] = mode; }
    explicit Board(unsigned right = 52) {
        video.wide_rom = &rom; video.slot_ram = &ram; video.EnableBackdrop(); Mode(2);   // a fight
        board.io[1] = 50; board.io[2] = uint16_t(right); board.io[3] = 252;
        board.io[5] = 20; board.io[6] = 21; board.io[7] = 288; board.io[8] = 0xe410; board.io[27] = 255;
    }
    void Frame(mk2::Scanout& s, uint16_t display = 0x10) {   // one line: page line 1, the screen's first column at VRAM 510
        board.vcount = 20; board.display_address = display; s.Line(board, video);
        board.vcount = 21; s.Line(board, video);
    }
};

const std::vector<uint8_t> kGraphics(0xc00000, 0xff);
// The window's word on the stages it paints, put back at the end.
struct Window {
    const uint32_t ready = mk5stage::gpu_stages.load(); const bool slow = mk5stage::gpu_slow.load();
    void Set(uint32_t arenas, bool late = false) { mk5stage::gpu_stages = arenas << mk5stage::kStages2; mk5stage::gpu_slow = late; }   // arenas: MK2_DARK_STAGES' bits
    ~Window() { mk5stage::gpu_stages = ready; mk5stage::gpu_slow = slow; }
};
constexpr uint32_t Bit(mk2art::Stage s) { return 1u << (unsigned(s) - 1); }

// Two looks a stage and no third: with the stage off, not ready in the window or the machine behind, the picture is the
// arcade's, the wide one's margins too; ready, the window is handed it and the arcade's raster still is not touched.
void arcade_in_reserve() {
    Window window; unsigned stages = 0;
    std::vector<mk2art::Key> keys(std::begin(mk2art::kKeys), std::end(mk2art::kKeys)); keys.insert(keys.end(), std::begin(mk2art::kLateKeys), std::end(mk2art::kLateKeys));
    for (const auto& key : keys) for (const bool wide : {false, true}) {
        const std::string name = "stage " + std::to_string(unsigned(key.stage)) + (wide ? " in 16:9: " : " in 4:3: "); stages |= Bit(key.stage);
        Board b(250); b.video.look_graphics = &kGraphics; b.Palette(0x21, key.palette, {0, 0x2108, 0x4210, 0x1ce7}); b.Palette(0, mk5look23::kClear2, {0}); b.Palette(0x22, 0xffa0aca0, {0, 0x1084, 0x318c, 0x294a});   // its key and a floor
        for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = uint16_t(i % 5 == 0 ? 0x2202 : 0x2101 + i % 3);
        b.video.CopyBackdrop(512, 512, true);
        if (wide) {   // the whole line drawn in the layer too: its margins are the layer's
            constexpr size_t W = mk5wide::kLayerWidth; b.video.EnableWide(); for (size_t c = 0; c < W; ++c) b.video.wide.pens[W + c] = uint16_t(c % 5 == 0 ? 0x2202 : 0x2101 + c % 3);
            b.video.wide.Draw(mk5wide::Kind::shadow, 0, int(W)); for (size_t c = 0; c < W; ++c) b.video.wide.Stamp(W + c);
        }
        const auto shot = [&](uint32_t on, uint32_t ready, bool slow) {
            window.Set(ready, slow); auto s = std::make_unique<mk2::Scanout>(true); s->stages = on; if (wide) s->EnableWidePresentation(); b.Frame(*s); b.Frame(*s); return s; };
        const auto shown = [&](const mk2::Scanout& s) { return wide ? s.wide_presentation() : s.presentation(); };
        const auto arena = [&](const mk2::Scanout& s) { return (wide ? s.wide_fighter_frame() : s.fighter_frame()).dressing.stage.arena; };
        const auto arcade = shot(0, mk2art::kAll, false); const auto picture = shown(*arcade);
        const auto scenery = [&](uint32_t c) { return std::find(arcade->pixels().begin(), arcade->pixels().end(), c) != arcade->pixels().end(); };
        check(wide ? picture.size() == 534 && std::all_of(picture.begin(), picture.end(), scenery) : picture.size() == 400 && picture == arcade->pixels(), (name + "off, the arcade's pixels").c_str());
        const auto late = shot(mk2art::kAll, mk2art::kAll & ~Bit(key.stage), false), slow = shot(mk2art::kAll, mk2art::kAll, true), ready = shot(mk2art::kAll, mk2art::kAll, false);
        check(shown(*late) == picture && !arena(*late), (name + "not ready in the window, the arcade's pixels").c_str());
        check(shown(*slow) == picture && !arena(*slow), (name + "a machine behind, the arcade's pixels").c_str());
        check(arena(*ready) == mk5stage::kStages2 + unsigned(key.stage), (name + "ready, the window's").c_str());
        check(ready->pixels() == arcade->pixels() && late->pixels() == arcade->pixels(), (name + "the arcade's raster stays").c_str());
    }
    check(stages == mk2art::kAll, "every stage was tried");
}
// The floor's first row is looked for under the HUD: eight pixels of its palette on the picture's first line, for a frame, are not it.
void art_floor_row() {
    constexpr unsigned w = 534, h = 254; std::vector<uint8_t> mask(w * h, uint8_t(16 * mk2art::kWallL)); std::vector<uint32_t> raw(w * h, 0x00605048u), shown = raw;
    std::fill(mask.begin() + 161 * w, mask.end(), uint8_t(16 * mk2art::kFloorL)); std::fill_n(mask.begin(), 8, uint8_t(16 * mk2art::kFloorL));
    mk2art::Frame f; f.stage = mk2art::Stage::lair; mk5stage::StagePass s; mk2art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), s);
    check(s.fall == 5, "art: stray floor pixels on the first line do not move the Lair's light");
    const auto hand = [&](mk2art::Stage stage) { f.stage = stage; mk2art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), s); };
    // The Tomb: no floor seen and its columns' palette on the first line, for a frame; then under its ceiling, the columns' tops lower.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kWallL)); std::fill_n(mask.begin(), 8, uint8_t(16 * mk2art::kMidL)); std::fill_n(mask.begin() + 97 * w + 40, 60, uint8_t(16 * mk2art::kMidL)); hand(mk2art::Stage::tomb);
    check(s.fall == 20, "art: stray column pixels on the first line do not move the Tomb's light");
    std::fill(mask.begin() + 203 * w, mask.end(), uint8_t(16 * mk2art::kFloorL)); hand(mk2art::Stage::tomb);
    check(s.fall == 0, "art: the Tomb's floor at its place, whatever the columns show");
    // The Pit II: its lanterns and teeth stand over the bridge. A jump moves all, a fall the bridge alone.
    const auto bridge = [&](int row) { std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kSkyL)); if (row < 0) return; std::fill(mask.begin() + row * int(w), mask.begin() + (row + 24) * int(w), uint8_t(16 * mk2art::kFloorL)); for (int y = std::max(0, row - 34); y < row; ++y) std::fill_n(mask.begin() + y * int(w) + 90, 20, uint8_t(16 * mk2art::kWallL)); hand(mk2art::Stage::pit2); };
    bridge(210); check(s.fall == 0 && s.wall == 0, "art: the Pit II's bridge at rest, its lantern over it"); bridge(222); check(s.fall == 12 && s.wall == 0, "art: a jump moves the whole Pit II");
    bridge(150); check(s.fall == 0 && s.wall == -60, "art: a fall moves the Pit II's bridge alone"); hand(mk2art::Stage::lair); check(s.wall == 0, "art: no other stage keeps the bridge's place");
    // A stage's first frame still shows the screen before: dark, nothing of it in front.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kFloorL)); f.fresh = true; hand(mk2art::Stage::tower); check(s.light == 0 && s.fade == 0 && std::none_of(s.kinds.begin(), s.kinds.end(), [](uint8_t k) { return k & mk5stage::kStageFront; }), "art: a stage's first frame is dark");
    f.fresh = false; hand(mk2art::Stage::tower); check(s.light == 1, "art: its second is lit");
    // A letter's dark edge is up there; from kGround on that colour is a fighter's shadow, on whatever it falls: a jump's was cut in two where the floor ends.
    std::fill(mask.begin(), mask.end(), uint8_t(16 * mk2art::kWallL | mk2art::kShadeL));
    for (unsigned stage = 1; stage < unsigned(mk2art::Stage::count); ++stage) { hand(mk2art::Stage(stage));
        check(s.kinds[size_t(150) * w + 200] & mk5stage::kStageFront && s.kinds[size_t(182) * w + 200] & mk5stage::kStageShadow && s.kinds[size_t(230) * w + 200] & mk5stage::kStageShadow, "art: a jump's shadow is whole up the wall, a letter's edge is no shadow"); }
}
// Who falls in the Pit II: the ground nears by the size its stone is drawn at; where he strikes it, only the red of that first page is blood, moved with the blow; then the page is held.
void art_pit_fall() {
    constexpr unsigned w = 534, h = 254; std::vector<uint8_t> mask(w * h, uint8_t(17 * mk2art::kFloorL)); std::vector<uint32_t> raw(w * h, 0x00605048u); mk2art::Work work;
    mk2art::Frame f; f.stage = mk2art::Stage::pit2; f.gpu = true; const mk2art::Planes p{raw.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0};
    const auto dab = [&](unsigned x, unsigned y, uint32_t c) { raw[y * w + x] = c; mask[y * w + x] = uint8_t(16 * mk2art::kFloorL); };
    const auto show = [&] { mk2art::Apply(f, p, raw.data(), work); mk2art::Splash(raw.data(), nullptr, f, work); }; const auto deep = [&](unsigned x, unsigned y) { return work.stage.colours[size_t(y) * w + x] >> 24; };
    f.step = 512; show(); check(work.stage.strike == .5f && work.stage.bolt == 0 && !work.stage.gore, "art: the Pit II's ground, far below");
    dab(200, 200, 0xffc80000u); f.step = 256 | mk2art::kPitBroken; show(); check(work.stage.strike == 1 && work.stage.bolt == 1 && work.stage.gore && deep(200, 200) == 150 && !deep(201, 200), "art: the red where he struck is blood");
    dab(300, 60, 0xffc80000u); dab(200, 203, 0xffc80000u); f.sway = 3; show(); check(!deep(300, 60) && deep(200, 203) == 150, "art: red letters over it are none, the blow moves the blood");
    f.held = true; const auto kinds = work.stage.kinds; mk2art::Apply(f, p, raw.data(), work); check(work.stage.kinds == kinds, "art: that page is held"); dab(20, 100, 0xff123456u); mk2art::Apply(f, p, raw.data(), work);
    check(work.stage.kinds[100 * w + 20] & mk5stage::kStageFront, "art: the continue's doors close over it");
}
// The fight's page, held after it: what the game moves on it stays behind the painted scenery until the next screen comes; then that shows, pixel by pixel.
void art_held_page() {
    constexpr unsigned w = 534, h = 254;
    for (const auto stage : {mk2art::Stage::deadpool, mk2art::Stage::tomb, mk2art::Stage::forest, mk2art::Stage::tower}) {
        std::vector<uint8_t> mask(w * h, uint8_t(17 * mk2art::kWallL)); std::vector<uint32_t> raw(w * h, 0x00605048u), shown = raw; mk2art::Work work;
        mk2art::Frame f; f.stage = stage; f.gpu = true; const auto apply = [&] { mk2art::Apply(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, raw.data(), work); };
        const auto put = [&](size_t x, uint32_t c) { for (size_t y = 100; y < 200; ++y) for (size_t i = 0; i < 100; ++i) { raw[y * w + x + i] = c; mask[y * w + x + i] = 0; } };
        const auto front = [&](size_t x) { return (work.stage.kinds[size_t(150) * w + x + 50] & mk5stage::kStageFront) != 0; };
        apply(); f.held = true; f.wait = true; put(100, 0x00112233u); apply(); check(!front(100), "art: the held page's own changes stay behind the scenery");
        f.wait = false; put(300, 0x00445566u); apply(); check(front(300) && !front(100), "art: the next screen shows over it, and nothing else");
    }
}
// Outside the fights the palettes alone name the stage: the one most of them are of; its floor alone counts as one.
void art_named() {
    using S = mk2art::Stage; unsigned found = 9;
    const auto named = [&](std::vector<uint32_t> held) { return mk2art::Named([&](unsigned s) { return s < held.size() ? held[s] : 0u; }, found); };
    check(named({}) == S::none && found == 0, "art: no palette, no stage");
    check(named({0xffaba3c0, 0, 0xffab99d0, 0xffabfab0}) == S::wasteland && found == 2, "art: the stage most palettes are of");
    check(named({0xffabfab0}) == S::pit2 && found == 1, "art: one palette names a stage, and says it is alone");
}
// The continue's doors: each comes in from the wide frame's end, the kept fight between them, and at rest today's frame stays.
void continue_doors() {
    using namespace mk2doors; constexpr int W = mk5wide::kLayerWidth, H = 254, M = mk5wide::kWideMargin;
    check(At(45 + 100, 488 - 94) == Doors{100, 94} && At(45 + 214, 488 - 208) == kRest, "doors: their columns from their trims");
    check(!At(45 + 100, 488 - 60) && !At(45 + 22, 488 - 16) && !At(45 + 220, 488 - 214), "doors: no other strips are the doors");
    const auto close = [&](Doors d) {
        mk2doors::Picture was, now; was.shown.assign(size_t(W) * H, 0xff0000ffu); now.shown.assign(size_t(W) * H, 0xff00ff00u);   // the fight; the arcade's scenery today
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (x >= M + d.left - kRest.left && x < M + d.left) now.shown[size_t(y) * W + x] = 0xffff0000u; else if (W - 1 - x >= M + d.right - kRest.right && W - 1 - x < M + d.right) now.shown[size_t(y) * W + x] = 0xffff0001u;
        Close(was, now, d, false, 7); return now.shown; };
    for (const int left : {25, 100, 190}) {
        const auto p = close({left, left - 6}); const uint32_t* row = p.data() + size_t(100) * W; int fight = 0, arcade = 0, first = W, last = -1;
        for (int x = 0; x < W; ++x) { arcade += row[x] == 0xff00ff00u; if (row[x] == 0xff0000ffu) { ++fight; first = std::min(first, x); last = x; } }
        check(!arcade, "doors: none of the arcade's scenery shows"); check(fight > 0 && last - first + 1 == fight && std::abs(first - (W - 1 - last)) < 8, "doors: the fight between them, in the middle");
        check(row[0] != 0xff0000ffu && row[W - 1] != 0xff0000ffu, "doors: they start at the wide frame's ends");
    }
    check(close(kRest)[size_t(100) * W] == 0xff00ff00u, "doors: at rest the frame is the game's own");
    // 4:3: the arcade's own columns, and its trim's palette tells a continue from the fight that left the camera at 0.
    check(At(3) == Doors{25, 19} && At(192) == kRest && !At(0) && !At(200), "doors: in 4:3 by the left strip alone");
    constexpr unsigned V = 400; mk2doors::Picture was, now; was.shown.assign(size_t(V) * H, 0xff0000ffu); now.shown.assign(size_t(V) * H, 0xffff0000u); was.fighters.dressing.stage.kinds.assign(was.shown.size(), 1);
    Cover(was, now, {25, 19}, V, 7); const auto& kinds = now.fighters.dressing.stage.kinds; int wrong = 0;
    for (size_t i = 0; i < now.shown.size(); ++i) { const unsigned x = unsigned(i % V); const bool door = x < 25 || x >= V - 19; wrong += (now.shown[i] == 0xffff0000u) != door || bool(kinds[i] & mk5stage::kStageFront) != door; }
    check(!wrong, "doors: in 4:3 they cover the painted stage, and the fight stays between them");
    std::array<uint32_t, 128> palettes{}; const bool fight = mk2::wide::Doors(palettes); palettes[90] = mk2::wide::kDoorTrim;
    check(!fight && mk2::wide::Doors(palettes), "doors: a continue is told by their palette");
}
// Between two rounds the page still being drawn is not shown.
void between_rounds() {
    Window window; window.Set(mk2art::kAll);
    for (const bool wide : {false, true}) {
        Board b(wide ? 250 : 52); b.Palette(0x21, 0xffaba3c0, {0, 0x2108, 0x4210}); b.Palette(0x22, 0xffab99d0, {0, 0x2108, 0x4210});
        const auto page = [&](uint16_t pen) { for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = pen; };
        mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation();
        const auto shown = [&] { return wide ? s.wide_presentation() : s.presentation(); };
        page(0x2102); b.Frame(s); b.Frame(s);
        b.board.vcount = 20; b.board.display_address = 0x10; s.Line(b.board, b.video); b.Mode(6); b.board.vcount = 21; s.Line(b.board, b.video);   // the mode changes while the frame is out
        const auto kept = shown();
        page(0x2101); b.Frame(s); check(shown() == kept, "between rounds: the frame before stays for one");
        b.Frame(s); check(shown() != kept, "between rounds: and for one alone");
        b.Mode(5); page(0x2102); b.Frame(s); b.board.vcount = 20; b.board.display_address = 0x10; s.Line(b.board, b.video); b.Mode(7); b.board.vcount = 21; s.Line(b.board, b.video); const auto last = shown();
        for (const unsigned slot : {0x21u, 0x22u}) { const size_t i = (mk2::wide::kPaletteTable + slot * mk2::wide::kPaletteEntry - 0x01000000) / 16; b.ram[i] = b.ram[i + 1] = 0; } page(0x2101);
        b.Frame(s); check(shown() == last, "after a fight: its page with the table cleared is not shown"); b.Frame(s); check(shown() != last, "after a fight: for one frame");
    }
}
// HDR: under a stage the window paints, the arcade's own sky, moon and lava light nothing (the scene says itself where it
// is lit); without it they do, as before.
void old_light_under_the_art() {
    const uint32_t was = mk5stage::gpu_stages.load();
    for (const auto stage : {mk2art::Stage::pit2, mk2art::Stage::armory}) for (const bool wide : {false, true}) for (const bool painted : {false, true}) {
        const bool pit = stage == mk2art::Stage::pit2; const uint32_t bit = 1u << (mk5stage::kStages2 + unsigned(stage) - 1);
        Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics;
        if (pit) {
            b.Palette(0x21, 0xffac1230, {0, 0x0c63, 0x5294}); b.Palette(0x22, 0xffafc270, {0, 0x0c63, 0x5294});
        } else { b.Palette(0x21, 0xffabd790, {0, 0x0c63, 0x5294}); b.Palette(0x22, 0xffabf580, {0, 0x0c63, 0x5294}); }
        b.Palette(0, mk5look23::kClear2, {0}); for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2102; b.video.CopyBackdrop(512, 512, true);
        mk5stage::gpu_stages = painted ? was | bit : was & ~bit;
        mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation(); b.Frame(s); std::vector<uint8_t> lit = s.emissive();
        if (wide) s.PresentWide([&](auto&, auto&, auto&, auto&, auto& e) { lit = e; });
        const auto n = std::count_if(lit.begin(), lit.end(), [](uint8_t v) { return v & 1; });
        check(painted ? n == 0 : n > 0, painted ? "HDR: the old scenery lights nothing under the painted stage" : "HDR: the old scenery lights without it");
    }
    mk5stage::gpu_stages = was;
}
// Kahn's end: the page of one colour between two stages is the painted sky's, in his mode alone and with the window's stages on.
void kahns_end_colour() {
    const uint32_t was = mk5stage::gpu_stages.load(), kahn = 1u << (mk5stage::kStages2 + unsigned(mk2art::Stage::kahn) - 1);
    for (const bool wide : {false, true}) for (const int step : {0, 1, 2}) {
        Board b(wide ? 250 : 52); b.Mode(step == 1 ? 4 : 11); b.video.palette_ram[0x2101] = 0x350d; for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2101;
        mk5stage::gpu_stages = step == 2 ? was & ~kahn : was | kahn; mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation(); b.Frame(s);
        const auto& p = wide ? s.wide_presentation() : s.presentation(); const auto n = [&](uint32_t c) { return std::count_if(p.begin(), p.end(), [&](uint32_t v) { return (v & 0xffffff) == c; }); };
        check(step ? n(0x6b426b) > 0 && !n(0xa86a4c) : !n(0x6b426b) && n(0xa86a4c) > 0, "Kahn's end: the page of one colour takes the new sky's");
    }
    mk5stage::gpu_stages = was;
}
// The Forest's planes are where their trunks are drawn, all along the arena, whatever the RAM's camera (some columns ahead) says.
void forest_planes() {
    bool found = true, noted = true;
    for (const bool narrow : {false, true}) for (int at = 65; at <= 798; at += 29) {
        std::array<int, 5> shift{}; std::vector<mk2art::Stand> stands;
        for (size_t p = 0; p < 5; ++p) {
            const auto& l = mk2art::kPlanes[p]; shift[p] = int(std::lround(narrow ? l.pace * 65 + l.narrow * float(at - 65) : l.pace * float(at)));
            for (const int home : l.trunks) if (const int a = home - shift[p]; home && a > -60 && a < (narrow ? 400 : 534)) stands.push_back({int16_t(a), uint8_t(p)});
        }
        const auto got = mk2art::Moor(at - (narrow ? 65 : 0) + 7, stands, narrow, [](const mk2art::Stand& s) { return int(s.left); });
        for (size_t p = 0; p < 5; ++p) if (std::any_of(stands.begin(), stands.end(), [&](const auto& s) { return s.plane == p; })) found &= got[p] == shift[p];
    }
    check(found, "art: every plane of the Forest is where its trunks are drawn, in 16:9 and in 4:3");
    const auto& l = mk2art::kPlanes[2]; std::array<uint16_t, 18> r{}; r[2] = uint16_t(l.art); r[3] = uint16_t(l.art >> 16); r[4] = 10; r[5] = 20; r[6] = l.width; r[7] = l.height; r[12] = 256;
    mk2art::Stands pages; mk2art::Note(pages, r, 0x8002, 3); mk2art::Note(pages, r, 0x8002, 3); r[7] ^= 1; mk2art::Note(pages, r, 0x8002, 3);
    noted = pages[0].empty() && pages[1].size() == 1 && pages[1][0] == mk2art::Stand{13, 2}; check(noted, "art: a trunk's draw is noted once, on its clip's page; another size is another art");
}
// The Pit II's bottom: the fall drops the arena's palettes, and the spikes' own is its key.
void art_at_the_pits_bottom() {
    Window window; window.Set(mk2art::kAll); Board b; b.Mode(9); b.Palette(3, 0xffafc270, {0, 0x2108, 0x4210}); b.Palette(4, 0xffa0aca0, {0, 0x2108});
    for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = i < 900 ? 0x0302 : 0x0401;
    mk2::Scanout on(true); on.stages = Bit(mk2art::Stage::pit2); b.Frame(on);
    check(on.fighter_frame().dressing.stage.arena == mk5stage::kStages2 + unsigned(mk2art::Stage::pit2), "art: the Pit II's bottom is told by the spikes' palette");
}
// The scenery under a fighter, layer and colour, is what is handed there without him; he keeps his own colour. The Forest's
// floor (0xffa0) is drawn by the round, without the scenery's mark: his own draw's pen tells what lies under him, also when
// his palette lies among the arenas', as a few fighters' do.
void art_under_a_fighter() {
    Window window; window.Set(mk2art::kAll);
    for (const bool wide : {false, true}) for (const uint32_t palette : {0xffaba700u, 0xffaba3c0u, 0xffa0aca0u}) for (const uint32_t own : {0xffaeb000u, 0xffac0000u}) {
        const bool marked = palette != 0xffa0aca0u; mk5stage::StagePass alone;
        for (const bool fighter : {false, true}) {
            Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics; b.video.EnableFighters();
            b.Palette(0x20, marked ? 0xffaba3c0 : 0xffabb2d0, {0, 0x2108}); b.Palette(0x21, palette, {0, 0x2108, 0x4210}); b.Palette(1, own, {0, 0, 0, 0x7c00});
            for (size_t i = 1024; i < 1536; ++i) b.video.vram[i] = 0x2102;
            if (marked) b.video.CopyBackdrop(1024, 512, true);
            constexpr uint32_t slot = 0x0102d6f0; b.video.BindFighter(slot); auto& dma = b.video.dma_registers;
            dma[4] = dma[17] = 510; dma[5] = dma[12] = dma[13] = 2; dma[6] = dma[7] = 1; dma[9] = 2; b.video.dma_palette = 0x2100; b.video.StartDma(0x800c, b.board, {}); dma[9] = 3; b.video.dma_palette = 0x0100;
            if (fighter) b.video.StartDma(0x800c, b.board, {}, false, b.video.FighterGeneration(slot));
            mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation(); b.Frame(s, 0x20); b.Frame(s, 0x20);
            const auto& f = wide ? s.wide_fighter_frame() : s.fighter_frame(); const auto& p = wide ? s.wide_presentation() : s.presentation(); const auto& stage = f.dressing.stage;
            if (!fighter) { alone = stage; check(stage.arena != 0, "art: the stage is handed to the window"); continue; }
            const size_t at = size_t(std::find(f.covered.begin(), f.covered.end(), 1) - f.covered.begin());
            check(f.serial && at < p.size() && (p[at] & 0xffffff) == (mk2::ExpandRgb555(0x7c00) & 0xffffff), "art: a fighter keeps his own colour");
            if (at >= p.size() || at >= alone.kinds.size()) { check(false, "art: the fighter is in the picture"); return; }
            check((stage.kinds.at(at) & 15) == (alone.kinds[at] & 15) && (stage.kinds.at(at) & 15) == (marked ? mk2art::LayerOf(mk2art::Stage::wasteland, palette, 2) : uint8_t(mk2art::kFloorL)) &&
                  (stage.colours.at(at) & 0xffffff) == (alone.colours[at] & 0xffffff), "art: the scenery under a fighter is the one drawn there");
        }
    }
}
// What lies under a fighter or his shadow is the last scenery drawn there, whatever is drawn beside it or over it since: a shadow
// next to a trunk is no trunk (24/12, the Forest).
void beneath_a_shadow() {
    Board b; b.video.EnableFighters(); auto& dma = b.video.dma_registers; const auto at = [](unsigned x) { return size_t(2) * 512 + x; };
    const auto draw = [&](unsigned x, unsigned slot, uint16_t pen) { dma[4] = dma[17] = uint16_t(x); dma[5] = dma[12] = dma[13] = 2; dma[6] = dma[7] = 1; dma[9] = pen; b.video.dma_palette = uint16_t(slot << 8); b.video.StartDma(0x800c, b.board, {}); };
    b.video.scenery_known = true; b.video.scenery_slots.fill(false); b.video.scenery_slots[0x21] = b.video.scenery_slots[0x22] = true;
    draw(100, 0x21, 3); draw(101, 0x22, 5); draw(100, 0x05, 1);   // the floor, a trunk beside it, the shadow on the floor
    check((b.video.vram[at(100)] & 0x7fff) == 0x0501 && (b.video.Beneath(at(100)) & 0x7fff) == 0x2103 && (b.video.Beneath(at(101)) & 0x7fff) == 0x2205, "art: under a shadow lies the floor it was drawn over");
    draw(100, 0x22, 6); check((b.video.Beneath(at(100)) & 0x7fff) == 0x2206, "art: scenery drawn over it later is the scenery there");
}
// The floor's blood of the stages the window paints: a splash is a mound of liquid in the colours' high byte, deeper where two lie.
void floor_blood() {
    std::vector<uint8_t> dot(20 * 6, 1); const mk5gore::Stamp stamp(dot.data(), 20, 6); constexpr unsigned w = 80, h = 40;
    std::vector<uint32_t> none(w * h, 0xff123456u), one = none, two = none, part = none, edge = none; const mk5gore::Stain s{30, 20, false, 0, 256};
    mk5gore::Pour(none, w, h, {}, &stamp); mk5gore::Pour(one, w, h, {s}, &stamp); mk5gore::Pour(two, w, h, {s, s}, &stamp);
    auto half = s; half.part = 128; mk5gore::Pour(part, w, h, {half}, &stamp); auto out = s; out.x = -15; out.y = 36; mk5gore::Pour(edge, w, h, {out}, &stamp);
    const auto depth = [&](const std::vector<uint32_t>& p, unsigned x, unsigned y) { return p[y * w + x] >> 24; };
    check(std::all_of(none.begin(), none.end(), [](uint32_t c) { return c == 0x123456u; }), "blood: a dry floor holds none");
    check(std::all_of(one.begin(), one.end(), [](uint32_t c) { return (c & 0xffffff) == 0x123456u; }), "blood: the scenery's colours stay");
    check(depth(one, 40, 23) > 90 && depth(one, 30, 23) < depth(one, 40, 23) && depth(one, 60, 23) < 14 && depth(one, 5, 5) == 0, "blood: a mound that thins out");
    check(depth(two, 40, 23) == std::min(255u, 2 * depth(one, 40, 23)) && depth(part, 40, 23) == depth(one, 40, 23) / 2, "blood: two lie deeper, one half fallen shallower");
    check(depth(edge, 0, 39) > 0, "blood: a splash across the picture's corner");
}
}

// Run-ahead (F6): a frame run from a snapshot and undone leaves the painted stage's clock and the frame held between two
// rounds as they were (the blood on its floor: mk2_save_state_tests).
void undone_frame() {
    const uint32_t was = mk5stage::gpu_stages.load(); mk5stage::gpu_stages = was | 1u << (mk5stage::kStages2 + unsigned(mk2art::Stage::armory) - 1);
    for (const bool wide : {false, true}) {
        std::vector<uint32_t> ticks[2], shown[2];
        for (const int ahead : {0, 1}) {
            Board b(wide ? 250 : 52); b.video.look_graphics = &kGraphics; b.Palette(0x21, 0xffabd790, {0, 0x0c63, 0x5294}); b.Palette(0x22, 0xffabf580, {0, 0x0c63, 0x5294});
            for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = 0x2102;
            mk2::Scanout s(true); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation();
            mk2::state::Snapshot kept; const auto fields = [&](auto& a) { a(b.video, s); };
            for (int k = 0; k < 6; ++k) {
                if (ahead) { kept.Save(fields); b.Frame(s); kept.Load(fields); }
                if (k == 4) b.Mode(6);
                b.Frame(s); const auto& f = wide ? s.wide_fighter_frame() : s.fighter_frame(); const auto& p = wide ? s.wide_presentation() : s.presentation();
                ticks[ahead].push_back(f.dressing.stage.arena ? f.dressing.stage.tick : 0); shown[ahead].insert(shown[ahead].end(), p.begin(), p.end());
            }
        }
        check(ticks[0].back() > 0 && ticks[0] == ticks[1], "run-ahead: the stage's clock counts a frame once"); check(shown[0] == shown[1], "run-ahead: the frames are the same");
    }
    mk5stage::gpu_stages = was;
}
// The attract's cuts: black for the page half wiped, the one of a single colour and the one in the next fight's palettes; a fight's own
// flash, the other modes, the arcade's raster and the arcade's edition stay.
void attract_cuts() {
    Window window;
    for (const uint32_t ready : {0u, mk2art::kAll}) for (const bool wide : {false, true}) for (const bool ahead : {false, true}) {
        window.Set(ready); Board b(wide ? 250 : 52); b.Mode(1);
        const auto page = [&](uint16_t pen, uint16_t other) { for (size_t i = 512; i < 1024; ++i) b.video.vram[i] = i % 2 ? pen : other; };
        const auto clear = [&] { for (const unsigned slot : {0x21u, 0x22u}) { const size_t i = (mk2::wide::kPaletteTable + slot * mk2::wide::kPaletteEntry - 0x01000000) / 16; b.ram[i] = b.ram[i + 1] = 0; } };
        const auto stage = [&] { b.Palette(0x21, 0xffaba3c0, {0, 0x2108, 0x4210}); b.Palette(0x22, 0xffab99d0, {0, 0x2108, 0x4210}); };
        const auto other = [&] { b.Palette(0x21, 0xffafa000, {0, 0x2108, 0x4210}); b.Palette(0x22, 0xffafb000, {0, 0x2108, 0x4210}); };
        mk2::Scanout s(true), arcade(false); s.stages = mk2art::kAll; if (wide) s.EnableWidePresentation();
        mk2::state::Snapshot kept; const auto fields = [&](auto& a) { a(b.video, s); };
        const auto black = [&] {
            if (ahead) { kept.Save(fields); b.Frame(s); kept.Load(fields); }
            b.Frame(s); b.Frame(arcade); const auto& p = wide ? s.wide_presentation() : s.presentation();
            check(s.pixels() == arcade.pixels() && arcade.presentation() == arcade.pixels(), "the attract's cuts: the arcade's raster and its edition stay");
            return std::all_of(p.begin(), p.end(), [](uint32_t c) { return !(c & 0xffffff); });
        };
        b.Palette(0, mk5look23::kClear2, {0}); stage(); page(0x2101, 0x2102); black();
        check(!black(), "the attract's cuts: a fight is shown");
        page(0x2102, 0x2102); check(!black(), "the attract's cuts: a fight's own flash is shown");
        page(0x2101, 0x2102); black(); clear(); check(black(), "the attract's cuts: a page that lost its palettes is not shown"); check(!black(), "the attract's cuts: for one frame, however long it stays");
        other(); page(0x2102, 0x2102); check(black(), "the attract's cuts: nor the next one's ground alone");
        page(0x2100, 0x2102); check(black(), "the attract's cuts: nor that ground half drawn");
        page(0x2101, 0x2102); check(!black(), "the attract's cuts: the next page is shown"); check(!black(), "the attract's cuts: and stays");
        stage(); check(black(), "the attract's cuts: nor a page in the next fight's palettes"); check(!black(), "the attract's cuts: for one frame");
        b.Mode(2); page(0x2102, 0x2102); check(!black(), "the attract's cuts: no other mode's page");
        b.Mode(1); stage(); page(0x2101, 0x2102); black(); check(!black(), "the attract's cuts: a fight again");
        mk2::state::Writer saved; saved(s); other(); black(); check(!black(), "the attract's cuts: a page after it");
        mk2::state::Reader back{saved.bytes.data(), saved.bytes.data() + saved.bytes.size()}; back(s); stage(); check(!black(), "the attract's cuts: a state loaded is no cut");
    }
}
int main() {
    try { arcade_in_reserve(); art_floor_row(); art_pit_fall(); art_held_page(); art_named(); continue_doors(); between_rounds(); attract_cuts(); undone_frame(); kahns_end_colour(); old_light_under_the_art(); forest_planes(); art_under_a_fighter(); art_at_the_pits_bottom(); beneath_a_shadow(); floor_blood(); }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
    if (failures) return 1;
    std::cout << "mk2 stage looks: ok\n";
    return 0;
}
