// MK3 2.1 (Wolf-Unit) scanout: the screen bitmap as MAME 0.280 builds it, line by line, from live video RAM.
// Contract (S = decoder-research/upstream/tms34010.cpp, SCR = decoder-research/upstream/screen.cpp, V = sources/
// midtunit_v.cpp, W = sources/midwunit.cpp): the scanline timer calls screen().update_partial(vcount) inside the
// visible area before DPYADR's DUDATE step (S:1094-1097, VideoTiming::update_partial); update_partial renders
// [last_partial_scan, vcount] clipped to the visible area (SCR:628-700) through tms340x0_ind16, which draws only the
// clip's first row (S:1168-1196) with get_display_params (S:1137-1155) and midtunit scanline_update (V:845-855):
// pens = VRAM & 0x7fff from HEBLNK to HSBLNK - 1, black pen elsewhere in the clip and on a disabled display. The
// scanline-0 timer resets last_partial_scan (SCR:902). The ind16 bitmap goes through the xRGB_555 palette (W:643) at
// the primary screen's frame_update in vblank_begin (SCR:1153-1162): Present() takes the palette RAM at that point.
// Geometry: 506 x 289 raw, visible 101..500 x 20..273, 1 pixel per 8 MHz clock (W:625-647).
// Not modelled (reject): an HSBLNK past the bitmap width. Frame skipping and render liveness (SCR:633-647) are
// assumed off/live, as for the reference captures.
// Compared with the Original (tools/mk3/test_scanout_original.py): every VBLANK from reset to the native `jogo`
// frontier, visible RGB equal frame by frame (as screen_device::pixels sees it) and palette RAM equal at each VBLANK.
// Remastered layer 2 (presentation only): with `layers` attached, each rendered row also keeps the backdrop pen of
// every pixel (DmaLayers::Backdrop) and Present() resolves it through the same palette into `backdrop`; `pens`,
// `frame` and the hashes are computed exactly as without it. Each row also samples layers->fighters through
// mk5presentation::FighterCapture (as MK2's scanout, with pens instead of colours); Present() completes `fighters`
// through the same palette (serial 0 = no fighter layer this frame or a row the capture cannot follow).
// Floor blood (mk3_blood.hpp): a visible word under a stain of layers->blood is the stain's colour in `presentation`
// (the frame the Remastered window shows), unflagged in `backdrop` and in the fighters' underlay; `frame` stays canonical.
// Present dims the frame's stains by their FloorBlood floor pens through the VBLANK palette against those pens'
// brightness then (mk5blood::Shade, as MK1/MK2), so the program's palette fades take them along and nothing drawn
// under a stain later (a shadow) does.
// The painted stages (mk3_art.hpp) are the window's: it gets each pixel's layer beside these colours, the arcade's own.
#pragma once
#include "mk3_art.hpp"
#include "../include/mk5_storm.hpp"
#include "mk3_select.hpp"
#include "mk3_dma_observer.hpp"
#include "mk3_video.hpp"
#include "../include/mk5_projectiles.hpp"
#include "../mk2/mk2_doors.hpp"
#include "../include/mk5_hud_pens.hpp"
#include "../include/mk5_finish.hpp"
#include "mk3_widescreen.hpp"
#include "../include/mk5_wide.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <vector>

namespace mk3 {

struct Scanout {
    using V = VideoTiming;
    static constexpr int kWidth = V::kWidth, kHeight = V::kHeight, kLeft = V::kVisLeft, kRight = V::kVisRight;
    static constexpr int kTop = V::kVisTop, kBottom = V::kVisBottom;
    static constexpr int kFrameWidth = kRight - kLeft + 1, kFrameHeight = kBottom - kTop + 1;   // 400 x 254
    static constexpr uint16_t kBlackPen = 0x8000;   // palette black_pen(): outside the 32768 palette entries

    std::vector<uint16_t> pens = std::vector<uint16_t>(size_t(kWidth) * kHeight, kBlackPen);   // the ind16 bitmap
    std::vector<uint32_t> frame = std::vector<uint32_t>(size_t(kFrameWidth) * kFrameHeight);  // 0x00RRGGBB, visible area
    int last_partial_scan = 0;
    uint64_t frames = 0, lines = 0;
    // Host observer after every Present (window, audio pump, hashes); it reads the frame and never feeds back.
    std::function<void(const Scanout&)> presented;
    DmaLayers* layers = nullptr;
    mk5presentation::FighterCapture fighter_work;
    mk5presentation::FighterFrame fighters;
    std::vector<uint32_t> row_pens = std::vector<uint32_t>(kFrameWidth), row_back = std::vector<uint32_t>(kFrameWidth);
    std::vector<uint32_t> backdrop_pens, backdrop;   // pen | DmaLayers::kScenery; 0x00RRGGBB | kSceneryRgb (visible area)
    std::vector<uint32_t> presentation_pens, presentation;   // visible area: pen or FloorBlood::kMark | RGB555; 0x00RRGGBB
    std::vector<uint16_t> presentation_floor_pen;   // visible area: FloorBlood floor pen and brightness of a stained pixel
    std::vector<uint8_t> presentation_floor;
    std::vector<uint16_t> row_blood = std::vector<uint16_t>(kWidth);
    std::vector<uint16_t> row_floor_pen = std::vector<uint16_t>(kWidth);
    std::vector<uint8_t> row_floor = std::vector<uint8_t>(kWidth);
    static constexpr uint32_t kSceneryRgb = 0x80000000u;   // mk5stage::scenery
    // Rgb of every palette entry as the last Present saw the palette (not state), and 0 at kBlackPen.
    std::vector<uint16_t> rgb_palette; uint64_t palettes = 0;
    std::vector<uint32_t> colours = std::vector<uint32_t>(size_t(kBlackPen) + 1);
    const uint32_t* Colours(const std::vector<uint16_t>& palette) {
        if (rgb_palette != palette) {
            rgb_palette = palette; ++palettes;
            for (size_t i = 0; i < size_t(kBlackPen) && i < palette.size(); ++i) colours[i] = Rgb(palette[i]);
        }
        return colours.data();
    }
    // On a painted stage the blood in the air is the wet blood of its floor (mk5blood::Wet): the presentation's colours, not `frame`'s.
    std::vector<uint32_t> wet_; const uint32_t* tinted_ = nullptr;
    void Wet(const std::vector<uint16_t>& palette) {
        tinted_ = colours.data(); if (!art_ || !look_slot) return;
        for (unsigned s = 0; s < 128; ++s) if (look_slot(s) == mk5blood::kMk3) {
            if (tinted_ != wet_.data()) { wet_ = colours; tinted_ = wet_.data(); }
            for (unsigned i = s << 8; i < (s + 1) << 8 && i < kBlackPen; ++i) wet_[i] = Rgb(mk5blood::Wet(palette[i]));
        }
    }
    // What the Remastered layers read of the board: look_slot(s), the ROM palette a slot holds (mk3::SlotPalette), and
    // look_rom(bit), a program ROM word; none: no painted stage, no HUD marks.
    std::function<uint32_t(unsigned)> look_slot;
    std::function<uint16_t(uint32_t)> look_rom;
    std::function<unsigned()> look_mode; std::function<uint16_t(uint32_t)> look_ram; const std::vector<uint8_t>* look_graphics = nullptr;   // the game's mode, a word of its RAM, its graphics: the select screen's (Remastered)
    std::function<bool()> look_fight;   // a fight's mode (mk3::wide::FightMode): the HUD's gate (Remastered)
    uint8_t look_arena = 0; uint16_t look_sky = 0;   // look_arena: the last frames that showed a fight (InFight), a bit each, the newest lowest. look_sky: read by nothing since the looks by pen left (26/12/2026). The save states hold their bytes
    // The painted stages: `stages` from the product (MK3_DARK_STAGES, one bit an arena; 0: none); look_camera: the world camera's
    // column and row at the VBLANK. The page shown was drawn with the camera of the VBLANK before (19/12 probe, 1,326 frames), so
    // that one places the stage (not state: the first frame after a load stands a few columns off).
    uint32_t stages = 0;
    mk3art::Sides sides_;
    std::array<mk3art::Lamps, 2> lamps_;   // the arcade's frame, the wide one
    struct { unsigned arena = 0; int wall = 0; float strike = 0; int bolt = 0, head = 0; } planes_;   // where the wide picture set the planes last (a cache, not state)
    mk3art::Frame art_;   // the painted stage of the frame (mk3_art.hpp): the window's, in the fighters' dressing
    mk5storm::Storm storm;
    mk5storm::Thunder thunder;
    bool Scenery(size_t a) const { return backdrop_pens[(a / kFrameWidth + kTop) * kWidth + a % kFrameWidth + kLeft] & DmaLayers::kScenery; }   // it shows there
    mk3art::Dot StageDot(size_t a) const {   // the arcade frame's pixel
        const uint32_t under = backdrop_pens[(a / kFrameWidth + kTop) * kWidth + a % kFrameWidth + kLeft];
        const bool stain = presentation_pens[a] & FloorBlood::kMark, covered = a < fighters.covered.size() && fighters.covered[a];
        // (what is shown there is the backdrop's own pen: the open sky, which no scenery draws)
        if (stain) return {};   // the stage's own liquid (Bleed) lies there: its neighbour's layer
        return {(under & 0xffff) < kBlackPen ? int(under & 0x7fff) : -1, !(under & DmaLayers::kScenery) && !covered && ((under ^ presentation_pens[a]) & 0x7fff), !covered && (under & DmaLayers::kShade)};
    }
    std::vector<FloorBlood::Splash> gore_;   // the floor's splashes of the page shown, in the arcade's frame
    void Bleed(mk5presentation::FighterFrame& f, const std::vector<uint32_t>& shown, unsigned width, int move) const {
        auto& s = f.dressing.stage;
        if (s.gore = s.arena && layers && !gore_.empty(); !s.gore) return;
        std::vector<mk5gore::Stain> stains;
        for (const auto& [stain, slot, object] : gore_) {
            stains.push_back(stain); auto& g = stains.back(); g.x = int16_t(g.x + move);
            if (slot != 0xffff) for (int k = 0; k < FloorBlood::kWidth * FloorBlood::kHeight; ++k) if (layers->blood.shape[size_t(k)]) {   // the arcade's picture of it is no pixel there: the floor shows, and the feet it covered
                const int c = k % FloorBlood::kWidth, x = g.x + (g.flip ? FloorBlood::kWidth - 1 - c : c), y = g.y + k / FloorBlood::kWidth;
                if (x < 0 || y < 0 || x >= int(width) || y >= kFrameHeight) continue;
                const size_t i = size_t(y) * width + size_t(x);
                if ((shown[i] & ~kWideFlags) < 0x8000 && (shown[i] & 0x7f00) == slot) { s.kinds[i] &= uint8_t(~mk5stage::kStageFront); if (i < f.opaque_order.size()) f.opaque_order[i] = 0; }
            }
        }
        mk5gore::Pour(s.colours, width, kFrameHeight, stains, &layers->blood.stamp);
    }
    mk3select::Follow select_;   // the select screen, painted by the window (mk3_select.hpp)
    void ReadSelect() {
        if (look_mode && look_ram && look_rom && look_graphics && !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (mk5select::kArena3 - 1) & 1))
            select_.Read(look_mode(), look_ram, look_rom, *look_graphics);
        else { select_.now = {}; select_.open = false; }
        ReadScreen();
    }
    mk5screens::Follow other_;   // the film's page, which it paints a background for (mk5_screens.hpp)
    void ReadScreen() {
        bool photo = false, words = false;
        if (look_mode && look_slot && look_rom && look_mode() == 1 && !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (mk5screens::kArena3 - 1) & 1))
            for (unsigned i = 0; i < 90; ++i) { const uint32_t p = look_slot(i); photo |= p == 0xffcd43d0; words |= p == 0xfff66780; }
        other_.Read(photo && words ? mk5screens::kFilm : mk5screens::kNone, 256);
    }
    void ShowSelect(mk5presentation::FighterFrame& f, const std::vector<uint32_t>& shown, unsigned width) {
        if (!select_.now && other_.See(shown, frames)) {
            auto& s = f.dressing.stage; s = {}; s.arena = mk5screens::kArena3; s.screen = other_.screen; s.tick = uint32_t(frames - other_.since); s.colours = shown; s.kinds.assign(shown.size(), 0); return;
        }
        if (!select_.now || !select_.See(shown.data(), width, unsigned(kFrameHeight))) return;
        if (select_.now.light == 0) f.layers.clear();
        auto& s = f.dressing.stage; s = {}; s.arena = mk5select::kArena3; s.tick = uint32_t(frames); s.select = select_.now; s.colours = shown; s.kinds.assign(shown.size(), 0);
    }
    std::function<std::array<int, 2>()> look_camera;
    std::function<bool()> look_stage;   // an arena is on the screen (mk3::wide::OnStage; unset: yes): else no picture behind it, but a painted stage stays, where it stood, until its pixels go (the continue screen's doors close over it)
    std::array<int, 2> camera_{}, stood_{};   // stood_: the camera of the page shown, the VBLANK before's
    std::optional<std::array<int, 2>> built_;   // the camera the last page was drawn with (Built): a blow's shake moves the game's own after that, a frame before it shows; unset (no host tells): the game's own
    int rose_ = 0;   // its column before an uppercut's passage set it (mk3art::Hand)
    std::tuple<mk3art::Frame, std::vector<FloorBlood::Splash>, std::array<int, 2>, std::array<int, 2>, int, std::optional<std::array<int, 2>>, mk3select::Follow> kept_;   // as Fields (mk3_save_state.hpp) lists them
    // The emissives (mk5look23::kEmitKeys3 and kProjectiles3, HDR ARCADE): the frame's, read at Present by look_slot alone (Original too); per
    // visible pixel, 1 over an emissive pen not under a stain, and the wide frame's (empty: none). Presentation only, not state.
    mk5look23::Emits emit_;
    std::vector<uint8_t> emissive, wide_emissive;
    mk5look23::HudFrame hud_;   // the fight's HUD pens (mk5look23::ReadHud): bits 1..7 of the mask
    mk5look23::HudFrame screen_;   // a chosen screen's text pens (mk5look23::kScreen3, Remastered): bits 4..7 of the mask
    std::array<uint16_t, kHeight> page_line_{};   // a screen line's page line (the HUD's band)

    // Widescreen (mk3_wide.hpp, Remastered presentation): each visible line also takes its line of the 16:9 layer, the
    // arcade's 400 columns at its centre, as pen codes resolved through the VBLANK palette like the frame. A line whose
    // raster is not the arcade's (blanked, another tap) shows black sides.
    // wide_source: each wide pixel's arcade column where its pen is the arcade's own at that column (the world's column
    // with the window's offset, the HUD's without), so the Remastered layers of that column apply; kRaw where only the
    // layer has it (margins, an offset window, a block the arcade has not drawn yet); kBlank on a blanked line.
    static constexpr int kWideWidth = mk5wide::kLayerWidth;
    static constexpr uint32_t kWideColour = 0x10000, kWideMasked = 0x20000, kWideSentinel = 0x30000, kWideBlank = 0x40000;   // pen codes above the palette's (kWideColour: the colour below it, its slot << 24)
    static constexpr int16_t kRaw = -1, kBlank = -2;
    static constexpr uint8_t kWideFresh = 32, kWideSoft = 64;   // mk3::Wide::kFresh, kSoft
    static constexpr uint32_t kWideSoftFlag = 0x100000;        // on a pen code: a pixel past a far backdrop's end, shown soft
    static constexpr uint32_t kWideShade = 0x200000, kWideFlags = kWideSoftFlag | kWideShade;   // kWideShade: a margin pixel under a fighter's floor shadow (the painted stage makes it)
    static constexpr int kWideShort = 16;
    const mk5wide::Layer<uint16_t>* wide = nullptr;
    bool wide_present = false;
    std::function<unsigned()> wide_dim;   // the game's fade at the VBLANK, of 256 (mk3::Wide::Dim), for the colours the layer took from the ROM
    // The draw record of the wide frame (mk5_draw_record.hpp; TRIUNIT_DRAW_RECORD), sampled with it; not state (a load
    // drops the frame begun). wide_fades: each palette slot's fade at the VBLANK (mk3::Wide::Fades).
    mk5draw::Sampler draw_sampler; mutable mk5draw::Frame draw_frame_;
    std::function<void(std::array<uint16_t, 128>&)> wide_fades;
    // F2: each slot's ROM palette when exact (mk3::Wide::Exact) and the blocks' contexts made since (mk3::Wide::Contexts).
    std::function<void(mk5draw::Frame&)> wide_exact;
    std::function<std::vector<mk5draw::Context>()> wide_contexts;
    std::function<bool()> wide_fight;   // the build is a fight's (the frame record's fight)
    const mk5draw::Frame& draw_frame() const { draw_frame_.Resolve(); return draw_frame_; }   // the last complete wide frame's record (serial 0: none)
    const mk5draw::Frame& draw_record() const { return draw_frame_; }   // the same as sampled (mk5draw::Frame::raw): the window resolves its copy on its own thread
    static constexpr uint16_t kOpen = 0xfffe;
    std::vector<uint16_t> wide_under;   // beside wide_pens: the scenery's pen a draw over it covers (mk5wide::Layer::kOver; from 0x8000: none known); kOpen: none lies there
    std::vector<uint32_t> wide_pens, wide_frame;   // kWideWidth x kFrameHeight: pen codes; 0xffRRGGBB (raw colours, soft sides)
    std::vector<int16_t> wide_source;
    std::vector<uint16_t> wide_blood;              // the floor stain on a kRaw pixel (RGB555 | 8000h; 0: none)
    int wide_shift_work = 0, wide_shift = 0;       // the frame's window offset: arcade column x is wide column x + 67 - shift
    bool wide_whole_work = false, wide_whole = false, wide_soft_work = false, wide_soft = false;
    // Diagnostics of the last presented frame: arcade-column pixels that differ from VRAM (0 when the wide camera is the
    // arcade's), of them the ones a fresh draw filled, and the margin audit (mk5wide::Layer::debug).
    uint64_t wide_centre_work = 0, wide_centre = 0, wide_filled_work = 0, wide_filled = 0;
    mk5wide::Audit wide_audit_work, wide_audit;
    std::vector<uint32_t> wide_presentation, wide_backdrop;   // 0xffRRGGBB; 0x00RRGGBB | kSceneryRgb
    mk5presentation::FighterFrame wide_fighters;
    // Save-state fields: the lines taken so far (a state is saved inside a frame); a state saved with widescreen and read
    // without it is passed over, one saved without it leaves the wide frame as it stands until the next one.
    template<class A> void WideFields(A& a) {
        if constexpr (A::reading) draw_sampler.valid = false;
        bool saved = wide != nullptr;
        a(saved);
        if (!saved) return;
        if (wide) { a(wide_pens, wide_source, wide_blood, wide_shift_work, wide_whole_work, wide_soft_work, wide_centre_work, wide_filled_work); return; }
        std::vector<uint32_t> pens_; std::vector<int16_t> source_; std::vector<uint16_t> blood_;
        int shift_ = 0; bool whole_ = false, soft_ = false; uint64_t centre_ = 0, filled_ = 0;
        a(pens_, source_, blood_, shift_, whole_, soft_, centre_, filled_);
    }
    void EnableWide(const mk5wide::Layer<uint16_t>* layer, bool present) {
        wide = layer; wide_present = present;
        const size_t n = size_t(kWideWidth) * kFrameHeight;
        wide_pens.assign(n, kWideBlank); wide_source.assign(n, kBlank); wide_blood.assign(n, 0); wide_frame.assign(n, 0xff000000u);
    }
    // Run-ahead (F6): this frame is run again after a button changed and the one after it is shown in its place. Only what the
    // next frames read is kept up, no picture is made: `frame`, `presentation`, the fighters and the wide frame stay the last shown one's.
    bool unseen = false;
    void WideLine(int y, bool on, size_t row_base, unsigned col, const std::vector<uint16_t>& vram) {
        const auto& layer = *wide;
        const bool have = on && layer.Enabled() && (col & 0x1ff) == unsigned(mk5wide::kMargin);   // the row's low bits ride above the tap
        const unsigned page = unsigned(row_base >> 17) & 1;
        if (!y) {
            wide_shift_work = have ? layer.page_shift[page] : 0; wide_whole_work = have && layer.page_whole[page];
            wide_soft_work = have && layer.page_soft[page];
            wide_centre_work = wide_filled_work = 0; wide_audit_work = {};
            if (layer.book.On()) draw_sampler.Begin(layer.book, size_t(kWideWidth) * kFrameHeight, kFrameHeight); else draw_sampler.valid = false;
        }
        const bool record = draw_sampler.valid;
        if (record) draw_sampler.Row(layer.book, size_t(y), uint16_t(row_base >> 9));
        const int shift = wide_shift_work;
        const size_t base = (row_base >> 9) * size_t(kWideWidth), line = size_t(y) * kWideWidth;
        const uint16_t* row = vram.data() + row_base;
        const uint16_t* pens = have ? layer.pens.data() + base : nullptr;
        const uint8_t* marks = have ? layer.fixed.data() + base : nullptr;
        const uint16_t* stains = have && !layer.blood.empty() ? layer.blood.data() + base : nullptr;
        const uint16_t* under = have && !layer.under.empty() ? layer.under.data() + base : nullptr;
        if (under || !wide_under.empty()) wide_under.resize(size_t(kWideWidth) * kFrameHeight, kOpen);
        uint32_t* out = wide_pens.data() + line;
        int16_t* sources = wide_source.data() + line;
        uint16_t* bloods = wide_blood.data() + line;
        // The record's stain test, per pixel, only on a line that holds a stain (most hold none).
        const bool stained = record && ((layers && layers->blood.Row(row_base)) || (stains && std::any_of(stains, stains + kWideWidth, [](uint16_t s) { return s != 0; })));
        for (int x = 0; x < kWideWidth; ++x) {
            const int hud = x - mk5wide::kWideMargin;
            if (!have) {   // the arcade's line between black sides
                const bool arcade = on && hud >= 0 && hud < kFrameWidth;
                out[x] = arcade ? uint32_t(row[(col + unsigned(hud)) & 0x1ff] & 0x7fff) : kWideBlank;
                sources[x] = arcade ? int16_t(hud) : kBlank; bloods[x] = 0;
                if (!wide_under.empty()) wide_under[line + size_t(x)] = kOpen;
                if (record) draw_sampler.Blank(line + size_t(x), arcade);
                continue;
            }
            const uint16_t pen = pens[x];
            const bool shown = layer.Shown(base + size_t(x));
            const int at = !shift || (marks[x] & mk5wide::Layer<uint16_t>::kFixed) ? hud : hud + shift;
            const bool same = at >= 0 && at < kFrameWidth && (pen & 0x7fff) == (row[(col + unsigned(at)) & 0x1ff] & 0x7fff) && !(pen & 0x8000);
            if (hud >= 0 && hud < kFrameWidth && !wide_whole_work && (pen & 0x7fff) != (row[(col + unsigned(hud)) & 0x1ff] & 0x7fff))
                ++(marks[x] & kWideFresh ? wide_filled_work : wide_centre_work);
            const bool soft = shown && (marks[x] & kWideSoft) && (hud < 0 || hud >= kFrameWidth);
            out[x] = !shown ? (layer.debug && !layer.written[base + size_t(x)] ? kWideSentinel : kWideMasked)
                            : (pen & 0x8000 && !layer.rom_palette[page].empty() ? kWideColour | uint32_t(pen >> 8 & 127) << 24 | layer.rom_palette[page][pen & 0x7fff] : uint32_t(pen & 0x7fff)) |
                              (soft ? kWideSoftFlag : !same && layer.Shadow(base + size_t(x)) ? kWideShade : 0);
            sources[x] = same && shown && !soft ? int16_t(at) : kRaw;
            if (!wide_under.empty()) wide_under[line + size_t(x)] = under && marks[x] & mk5wide::Layer<uint16_t>::kOver ? under[x] : kOpen;
            bloods[x] = !same && shown && !soft && stains ? stains[x] : uint16_t(0);
            if (record) draw_sampler.Pixel(layer.book, line + size_t(x), base + size_t(x), pen, shown);
            // A floor stain shown there (the presenter's, over the draw the record names) is no draw's: no 8x block covers it.
            if (stained && shown && !soft && (same ? layers && layers->blood.At(row_base + ((col + unsigned(at)) & 0x1ff)) : stains && stains[x])) {
                draw_sampler.Generated(line + size_t(x));
                // F4: where the stain's picture stands (mk5presentation::PlaceStains)
                const size_t own = base + size_t(x);
                if (const uint32_t tag = same ? layers->blood.TagAt(row_base + ((col + unsigned(at)) & 0x1ff)) : own < layer.blood_tag.size() ? layer.blood_tag[own] : 0u) {
                    auto& s = draw_sampler.work.stain; if (s.empty()) s.assign(draw_sampler.work.writer.size(), 0u); s[line + size_t(x)] = tag; }
            }
        }
        if (have) layer.AuditRow(wide_audit_work, unsigned(row_base >> 9));
    }
    // The picture's rows, shared out among the game's thread and its helpers: each row is written by one of them alone.
    template<class Row> static void Rows(Row&& row) { mk5stage::ForRows(unsigned(kFrameHeight), row, mk5stage::kBandRows / 2, mk5stage::RowWorkers::Game); }
    void PresentWide(const mk5blood::Shade& shade) {
        std::atomic<bool> softs{false};
        std::atomic<unsigned> dims{0};   // 0: not measured yet
        const auto faded = [&](unsigned c) {
            unsigned dim = dims.load(std::memory_order_relaxed);
            if (!dim) dims = dim = wide_dim ? std::max(1u, wide_dim()) : 256u;
            return dim >= 256 ? uint16_t(c) : uint16_t(((c >> 10 & 31) * dim >> 8) << 10 | ((c >> 5 & 31) * dim >> 8) << 5 | ((c & 31) * dim >> 8));
        };
        Rows([&](unsigned y) { uint32_t flags = 0; for (size_t i = size_t(y) * kWideWidth, end = i + kWideWidth; i < end; ++i) {
            const uint32_t code = wide_pens[i] & ~kWideFlags;
            flags |= wide_pens[i];
            wide_frame[i] = 0xff000000u | (code < 0x8000 ? tinted_[code] : (code & 0xf0000) == kWideColour ? Rgb(mk5blood::Slots::Booked(art_ && wide->booked_pointer[code >> 24 & 127] == mk5blood::kMk3, faded(code & 0x7fff))) : code == kWideSentinel ? 0xff00ffu : 0u);
        } if (flags & kWideSoftFlag) softs.store(true, std::memory_order_relaxed); });
        const bool soft = softs;
        // A far backdrop's soft sides (mk3::Wide::SoftBackdrop): the plane's own columns, mirrored, shown sharp and dimmed.
        if (soft) mk5wide::SoftBackdropSides(wide_frame.data(), unsigned(kFrameHeight), [&](size_t i) { return (wide_pens[i] & kWideSoftFlag) != 0; });
        // A page with soft sides whose margins already hold what each arcade line ends in (the game filled it whole: a
        // finisher's white flash, a wipe, black) is shown as it is.
        bool filled = wide_soft_work;
        for (int y = 0; y < kFrameHeight && filled; ++y) {
            const uint32_t* line = wide_frame.data() + size_t(y) * kWideWidth;
            for (int x = 0; x < mk5wide::kWideMargin && filled; ++x)
                filled = line[x] == line[mk5wide::kWideMargin] && line[mk5wide::kWideMargin + mk5wide::kVisible + x] == line[mk5wide::kWideMargin + mk5wide::kVisible - 1];
        }
        // A picture that stops up to kWideShort columns short of the arcade's edge on a straight edge (the power-on
        // advisory's bars, 16 columns short on the right: mk5wide::StraightEnd, lines that end short, 9 in 10 of them at
        // one column) starts its soft side where it ends, as MK1's select screen does (mk5wide::SoftMargins, join).
        // Dark ragged ends (the continue screen's doors closing) stay the arcade's.
        // (Where painted stages fill the page the margins keep the build's own pixels: a passage's falling stones, what flies in the Pit's fall; the rest is painted.)
        const auto dot = [&](size_t i) {
            // (past the wide camera's stop the counters stand elsewhere over the scenery than the arcade's do, by each plane its own way: what they cover there; a scenery that stands as still, the Graveyard's moon, covers nothing)
            const bool over = i < wide_under.size() && wide_under[i] != kOpen; const int covered = over && wide_under[i] < 0x8000 ? int(wide_under[i]) : -1;
            if (wide_source[i] >= 0) {
                const size_t a = i / kWideWidth * kFrameWidth + size_t(wide_source[i]);
                if (wide_shift_work && over && wide_source[i] == int(i % kWideWidth) - mk5wide::kWideMargin && !Scenery(a)) return mk3art::Dot{covered, true};
                mk3art::Dot d = StageDot(a);
                if (wide_shift_work && covered >= 0 && d.pen >= 0 && art_.Of(d.pen) != mk3art::kOut) d.pen = covered;   // (a fighter stands with the world, what is behind him by its plane's own way)
                return d;
            }
            if (covered >= 0) { const bool shade = wide_pens[i] & kWideShade; return mk3art::Dot{covered, !shade, shade}; }
            const uint32_t code = wide_pens[i] & ~kWideFlags;
            const uint32_t layer = (code & 0xf0000) == kWideColour && wide ? uint32_t(art_.Booked(wide->booked_pointer[code >> 24 & 127])) : 0u;
            return mk3art::Dot{code < 0x8000 ? int(code) : -1, false, (wide_pens[i] & kWideShade) != 0, layer ? layer << 24 | (wide_frame[i] & 0xffffff) : 0u, (code & 0xf0000) >= kWideMasked}; };
        for (const auto& [to, from] : patched_) {
            const size_t line = to / kFrameWidth * kWideWidth + mk5wide::kWideMargin, i = line + to % kFrameWidth;
            wide_frame[i] = wide_frame[line + from % kFrameWidth]; wide_source[i] = int16_t(from % kFrameWidth); wide_blood[i] = 0;
            if (draw_sampler.valid) draw_sampler.Generated(i);
        }
        const auto grown = [&](size_t i, int column) { wide_source[i] = int16_t(column); wide_blood[i] = 0; if (draw_sampler.valid) draw_sampler.Generated(i); };
        if (wide_soft_work && look_mode && NoScenery() && !InFight()) mk5wide::CloseEnds(wide_frame.data(), unsigned(kFrameHeight), grown, mk5wide::kWideMargin);
        if (wide_soft_work && !filled && (art_.stage == mk3art::Stage::none || art_.low || (art_.risen && art_.above == mk3art::Stage::none)) &&
            !(look_mode && NoScenery() && mk5wide::FlatMargins(wide_frame.data(), unsigned(kFrameHeight), grown)))
            mk5wide::SoftMargins(wide_frame.data(), unsigned(kFrameHeight), mk5wide::StraightEnd(wide_frame.data(), unsigned(kFrameHeight), kWideShort), [&](size_t i) { wide_source[i] = kRaw; wide_blood[i] = 0;
                if (draw_sampler.valid) draw_sampler.Generated(i); }, kWideShort, art_.low ? mk3art::Foot(art_, kWideWidth, kFrameHeight, art_.Fall(stood_[1]), dot) : 0);
        if (draw_sampler.valid && wide_fades) wide_fades(draw_sampler.work.fade);
        if (draw_sampler.valid && wide_exact) wide_exact(draw_sampler.work);
        if (draw_sampler.valid && !draw_sampler.work.stain.empty() && layers) {   // F4: the stains' pictures, their place among the draws, a fade
            draw_sampler.work.stains = layers->blood.pictures; draw_sampler.work.stain_order = layers->blood.order; draw_sampler.work.stain_shade = shade.Factor(); }
        draw_sampler.Complete(wide->book, frames + 1, draw_frame_, wide_contexts ? wide_contexts() : std::vector<mk5draw::Context>{}, wide_fight && wide_fight());   // serial 0 when the frame has no record
        wide_shift = wide_shift_work; wide_whole = wide_whole_work; wide_soft = wide_soft_work;
        wide_centre = wide_centre_work; wide_filled = wide_filled_work; wide_audit = wide_audit_work;
        if (!wide_present || presentation.size() != frame.size()) return;
        const size_t n = wide_frame.size();
        const int move = mk5wide::kWideMargin - wide_shift;
        const bool scenery = backdrop.size() == frame.size(), actors = fighters.serial != 0, actor_backdrop = actors && !fighters.backdrop.empty();
        auto& f = wide_fighters;
        wide_presentation.resize(n); wide_backdrop.resize(scenery ? n : 0);
        f.serial = fighters.serial; f.layers.resize(actors ? fighters.layers.size() : 0);   // assigned below: the pixels' buffers stay
        f.underlay.resize(actors ? n : 0); f.backdrop.resize(actor_backdrop ? n : 0); f.opaque_order.resize(actors ? n : 0); f.covered.resize(actors ? n : 0);
        // The emissive mask: the arcade frame's by column, the layer's pens elsewhere (a soft side's mirrored pixel: its pen's).
        // shortcut: a menu's soft sides (SoftMargins) keep their pens' marks; no emissive arena shows them.
        const bool lit = emissive.size() == frame.size();
        wide_emissive.assign(lit ? n : 0, 0);
        Rows([&](unsigned y) {
            for (size_t x = 0, arcade = size_t(y) * kFrameWidth, i = size_t(y) * kWideWidth; x < size_t(kWideWidth); ++x, ++i) {
                const int source = wide_source[i];
                if (source >= 0) {
                    const size_t a = arcade + size_t(source);
                    const auto take = [&](auto n) {   // the arcade's pixels, n in a row
                        for (size_t k = 0; k < n; ++k) wide_presentation[i + k] = 0xff000000u | presentation[a + k];
                        if (lit) std::copy_n(&emissive[a], n, &wide_emissive[i]);
                        if (scenery) std::copy_n(&backdrop[a], n, &wide_backdrop[i]);
                        if (actors) {
                            std::copy_n(&fighters.underlay[a], n, &f.underlay[i]); std::copy_n(&fighters.opaque_order[a], n, &f.opaque_order[i]); std::copy_n(&fighters.covered[a], n, &f.covered[i]);
                            if (actor_backdrop) std::copy_n(&fighters.backdrop[a], n, &f.backdrop[i]);
                        }
                    };
                    uint32_t broken = x + 16 > size_t(kWideWidth);
                    if (!broken) for (size_t k = 0; k < 16; ++k) broken |= uint32_t(wide_source[i + k] - source) ^ uint32_t(k);
                    if (broken) take(std::integral_constant<size_t, 1>{}); else { take(std::integral_constant<size_t, 16>{}); i += 15; x += 15; }
                    continue;
                }
                const uint32_t raw = wide_frame[i];
                const uint32_t stain = wide_blood[i] ? 0xff000000u | Rgb(mk5blood::Dim(uint16_t(wide_blood[i] & 0x7fff), shade.now, shade.then)) : 0;
                const uint32_t shown = stain ? stain : raw, back = source == kRaw && !stain ? (raw & 0xffffff) | kSceneryRgb : 0;
                wide_presentation[i] = shown;
                if (const uint32_t code = wide_pens[i] & ~kWideFlags; lit) wide_emissive[i] = !stain && code < 0x8000 && emit_.Of(uint16_t(code)) == mk5look23::kEmit;
                if (scenery) wide_backdrop[i] = back;
                if (actors) {
                    f.underlay[i] = shown & 0xffffff; f.opaque_order[i] = UINT64_MAX; f.covered[i] = 0;
                    if (actor_backdrop) f.backdrop[i] = back;
                }
            }
        });
        for (size_t k = 0; k < f.layers.size(); ++k) { f.layers[k] = fighters.layers[k]; f.layers[k].x += move; }   // the fighters are world
        if (actors) mk5presentation::ShowBeyond(f, wide_source.data(), wide_presentation.data(), move, kFrameWidth, kWideWidth, kFrameHeight);
        if (scenery) mk5wide::SeamBackdrop(wide_source.data(), wide_presentation.data(), wide_backdrop.data(), kWideWidth, kFrameHeight);
        if (actor_backdrop) mk5wide::SeamBackdrop(wide_source.data(), f.underlay.data(), f.backdrop.data(), kWideWidth, kFrameHeight);
        const bool own = wide && wide_whole;   // the planes keep the arcade's place on a page copied from it
        mk3art::Hand(art_, kWideWidth, kFrameHeight, stood_[0], rose_, move, [&](int part, int camera) { return own ? wide->PlaneOff(part, camera, wide_shift) : 0; }, art_.Fall(stood_[1]), uint32_t(frames), colours.data(), dot, f.dressing.stage);
        // A round's end drops the arena's limits, which the planes' places come from, while the page stays as it was drawn.
        if (auto& p = f.dressing.stage; own && p.arena) {
            if (wide->fight) planes_ = {p.arena, p.wall, p.strike, p.bolt, p.head};
            else if (planes_.arena == p.arena && planes_.wall == p.wall) { p.strike = planes_.strike; p.bolt = planes_.bolt; p.head = planes_.head; }
        }
        lamps_[1].Find(f.dressing.stage, kWideWidth, 0);
        sides_.Keep(art_, kWideWidth, kFrameHeight, move, kFrameWidth, f.dressing.stage);
        Bleed(f, wide_pens, kWideWidth, move);
        ShowSelect(f, wide_presentation, unsigned(kWideWidth));
    }
    bool NoScenery() const { return art_.stage == mk3art::Stage::none && art_.above == mk3art::Stage::none && !art_.risen; }   // plain bands are a screen's, never a stage's
    // A fight's mode, or the attract's demo fights: under an arena's limits, which the attract's pages can keep, and with an arena's palette held.
    bool Fighting() const {
        if (look_fight && look_fight()) return true;
        if (!look_stage || !look_stage() || !look_slot) return false;
        for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = look_slot(s)) for (const auto& k : mk3art::kKeys) if (k.palette == p) return true;
        return false;
    }
    bool InFight() const { return (look_arena & 3) || Fighting(); }   // and the frame after: a picture can leave the screen after its palettes
    std::vector<std::pair<size_t, size_t>> patched_;   // the frame's pixels that took the wall's own stone, and from where (mk5finish::Patch)
    void ResetPartial() { last_partial_scan = 0; }   // scanline-0 timer: reset_partial_updates

    // update_partial(vcount) with the TMS registers and video RAM at that instant.
    void Line(int vcount, const std::array<uint16_t, 32>& io, const std::vector<uint16_t>& vram) {
        if (vcount < last_partial_scan) return;   // already rendered
        const int top = std::max(kTop, last_partial_scan), bottom = std::min(kBottom, vcount);
        if (top > bottom) return;
        last_partial_scan = bottom + 1;
        ++lines;
        uint16_t* dest = &pens[size_t(top) * kWidth];
        int heblnk = io[V::HEBLNK], hsblnk = io[V::HSBLNK];   // m_pixperclock = 1
        size_t row_base = 0; unsigned row_col = 0;
        const bool enabled = io[V::DPYCTL] & 0x8000;
        if (enabled) {   // enabled: midtunit_video_device::scanline_update
            if (hsblnk > kWidth) throw std::runtime_error("MK3 scanout: HSBLNK past the screen bitmap is not modelled");
            uint16_t dpyadr = io[V::DPYADR];
            if (!(io[V::DPYCTL] & 0x0400)) dpyadr ^= 0xfffc;
            const unsigned rowaddr = dpyadr >> 4, coladdr = ((dpyadr & 0x007c) << 4) | (io[V::DPYTAP] & 0x3fff);
            const uint16_t* src = &vram[(rowaddr << 9) & 0x3fe00];
            unsigned col = coladdr << 1;
            row_base = (rowaddr << 9) & 0x3fe00; row_col = col; page_line_[size_t(top)] = uint16_t(rowaddr & 0x1ff);
            if (layers) {
                if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
                uint32_t* back = &backdrop_pens[size_t(top) * kWidth];
                const size_t base = (rowaddr << 9) & 0x3fe00;
                if (top == kTop) { gore_ = layers->blood.pools[base >> 17 & 1]; for (auto& [g, slot, object] : gore_) { g.x = int16_t(g.x - int(col & 0x1ff)); g.y = int16_t(g.y - int(rowaddr & 0xff)); } }
                if (!unseen) std::fill(row_blood.begin(), row_blood.end(), uint16_t(0));
                // A stain's floor is read where there is one (a byte store in the loop makes every vector be read again).
                if (!unseen) for (int x = heblnk, c = int(col); x < hsblnk; ++x, ++c) {
                    back[x] = layers->Backdrop(base + (c & 0x1ff), src[c & 0x1ff]);
                    row_blood[x] = layers->blood.At(base + (c & 0x1ff));
                    if (row_blood[x]) back[x] = FloorBlood::kMark | (row_blood[x] & 0x7fffu);
                }
                if (!unseen) for (int x = heblnk, c = int(col); x < hsblnk; ++x, ++c) if (row_blood[x]) {
                    row_floor_pen[x] = layers->blood.Pen(base + (c & 0x1ff)); row_floor[x] = layers->blood.Floor(base + (c & 0x1ff));
                }
            }
            for (int x = heblnk; x < hsblnk; ++x) dest[x] = src[col++ & 0x1ff] & 0x7fff;
        } else heblnk = hsblnk = kRight + 1;
        for (int x = kLeft; x < heblnk && x <= kRight; ++x) dest[x] = kBlackPen;
        for (int x = std::max(hsblnk, kLeft); x <= kRight; ++x) dest[x] = kBlackPen;
        if (unseen) { if (layers) layers->Flush(); return; }
        if (layers) {
            if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
            uint32_t* back = &backdrop_pens[size_t(top) * kWidth];
            for (int x = kLeft; x <= kRight; ++x) if (x < heblnk || x >= hsblnk) back[x] = kBlackPen;
            if (top == kTop) fighter_work.Begin(kFrameWidth, kFrameHeight);
            if (!enabled) std::fill(row_blood.begin(), row_blood.end(), uint16_t(0));
            if (presentation_pens.empty()) presentation_pens.assign(frame.size(), kBlackPen);
            if (presentation_floor.empty()) { presentation_floor_pen.assign(frame.size(), 0); presentation_floor.assign(frame.size(), 0); }
            const size_t line = size_t(top - kTop) * kFrameWidth;
            const uint16_t* stains = row_blood.data() + kLeft;
            const uint16_t* floor_pens = row_floor_pen.data() + kLeft;
            const uint8_t* floors = row_floor.data() + kLeft;
            const uint16_t* shown = dest + kLeft;
            const uint32_t* behind = back + kLeft;
            uint32_t* out_pens = row_pens.data();
            uint32_t* out_back = row_back.data();
            uint32_t* kept_pens = presentation_pens.data() + line;
            uint16_t* kept_floor_pens = presentation_floor_pen.data() + line;
            uint8_t* kept_floors = presentation_floor.data() + line;
            for (int x = 0; x < kFrameWidth; ++x) {
                const uint16_t stain = stains[x];
                const uint32_t pen = stain ? FloorBlood::kMark | (stain & 0x7fffu) : shown[x];
                out_pens[x] = kept_pens[x] = pen;
                out_back[x] = stain ? pen : (behind[x] & 0xffff) | (behind[x] & DmaLayers::kScenery ? kSceneryRgb : 0);
                kept_floor_pens[x] = stain ? floor_pens[x] : uint16_t(0);
                kept_floors[x] = stain ? floors[x] : uint8_t(0);
            }
            layers->Flush();
            fighter_work.Line(layers->fighters, unsigned(top - kTop), row_base, row_col, row_pens.data(), row_back.data(),
                              [](uint16_t pen) { return uint32_t(pen); }, enabled && heblnk == kLeft && hsblnk == kRight + 1, wide_present ? mk5presentation::fighter_reach : mk5presentation::fighter_margin);
        }
        if (wide) WideLine(top - kTop, enabled && heblnk == kLeft && hsblnk == kRight + 1, row_base, row_col, vram);
    }

    // vblank_begin -> frame_update: the visible area through the palette (xRGB_555, pal5bit expansion).
    std::chrono::steady_clock::time_point present_from{};   // for the slow frames' record (mk3_preview_main.cpp), not state
    void ReadCamera() { if (layers && look_rom && look_camera) { stood_ = camera_; if (!look_stage || look_stage() || !art_) camera_ = built_ ? *built_ : look_camera(); } }
    void Built() { if (look_camera) built_ = look_camera(); }   // the host, as the game begins to draw a page (mk3::wide::kQueueReset)
    void ReadArt(const std::vector<uint16_t>& palette) {
        if (look_mode) look_arena = uint8_t(look_arena << 1 | int(Fighting()));
        art_.Read(look_slot && look_rom && look_camera && (!look_stage || look_stage() || art_) ? stages : 0, look_slot, look_rom, palette); layers->blood.liquid = bool(art_);
        // Advance once per game frame, including held frames, before either aspect ratio takes the picture.
        static_assert(mk5stage::kStages3 + unsigned(mk3art::Stage::soul) == mk5storm::Storm::soul);
        art_.storm = storm.Frame(frames, mk5stage::kStages3 + unsigned(art_.stage), look_mode && look_mode() == 2);
        thunder.Frame(storm, frames);
        if (!art_.Apart(stood_[1])) rose_ = stood_[0];
    }
    void Present(const std::vector<uint16_t>& palette) {
        present_from = std::chrono::steady_clock::now();
        if (unseen) {
            ReadCamera(); if (layers) ReadArt(palette);
            ++frames;
            if (presented) presented(*this);
            return;
        }
        const uint32_t* colour = Colours(palette);   // a pen is a palette entry or kBlackPen
        Rows([&](unsigned y) {
            const uint16_t* const row = &pens[size_t(y + kTop) * kWidth + size_t(kLeft)];
            for (size_t x = 0; x < size_t(kFrameWidth); ++x) frame[size_t(y) * kFrameWidth + x] = colour[row[x]];
        });
        Wet(palette); colour = tinted_;
        mk5blood::Shade shade;
        emit_ = look_slot ? mk5look23::Emissive(mk5look23::kEmitKeys3, mk5look23::kEmitRules3, mk5look23::kProjectiles3, look_slot) : mk5look23::Emits{};
        if (art_.stage >= mk3art::Stage::graveyard) emit_.scene = {};   // painted: its lights are its own, not where the arcade's shine
        hud_ = look_rom && look_fight && look_fight()
            ? mk5look23::ReadHud(mk5look23::kHud3, mk5look23::kHudBand3, 3, look_slot, look_rom, [&](unsigned pen) { return palette[pen]; }) : mk5look23::HudFrame{};
        screen_ = look_rom && look_fight   // the font's palette is loaded only while its text shows (11/12 probe): no mode key
            ? mk5look23::ReadHud(mk5look23::kScreen3, 256, 3, look_slot, look_rom, [&](unsigned pen) { return palette[pen]; }) : mk5look23::HudFrame{};
        if (emit_ || hud_ || screen_) {   // the HUD's kind and fade above the emissive bit
            emissive.assign(frame.size(), 0);
            const bool stains = layers && presentation_pens.size() == frame.size();
            for (size_t r = 0; r < size_t(kFrameHeight); ++r) {
                const size_t y = r + kTop; const bool hud_line = hud_.Line(page_line_[y]);
                if (!emit_ && !hud_line && !screen_) continue;   // a line with no mark keeps its 0s
                for (size_t x = 0, i = r * kFrameWidth; x < size_t(kFrameWidth); ++x, ++i) {
                    const uint16_t pen = pens[y * kWidth + x + kLeft];
                    emissive[i] = stains && (presentation_pens[i] & FloorBlood::kMark) ? 0
                        : uint8_t((emit_ && emit_.Of(pen) == mk5look23::kEmit) | (hud_line ? hud_.Of(pen) : 0) | screen_.Of(pen));
                }
            }
        } else emissive.clear();
        ReadCamera();
        if (layers) {
            if (backdrop_pens.empty()) backdrop_pens.assign(pens.size(), kBlackPen);
            if (presentation_pens.empty()) presentation_pens.assign(frame.size(), kBlackPen);
            if (presentation_floor.empty()) { presentation_floor_pen.assign(frame.size(), 0); presentation_floor.assign(frame.size(), 0); }
            // this frame's stains: their floor pens through the VBLANK palette and then
            for (size_t i = 0; i < frame.size(); ++i)
                if (presentation_pens[i] & FloorBlood::kMark) shade.Cover(presentation_floor_pen[i], presentation_floor[i], palette.data());
            // A pen's colour: a stain's, black, or the palette's.
            const auto rgb = [&](uint32_t pen) {
                return pen & FloorBlood::kMark ? Rgb(mk5blood::Dim(uint16_t(pen & 0x7fff), shade.now, shade.then)) : (pen & 0xffff) == kBlackPen ? 0 : colour[pen & 0x7fff];
            };
            presentation.resize(frame.size());
            backdrop.resize(frame.size());
            const uint32_t* const shown_pens = presentation_pens.data(); uint32_t* const shown = presentation.data();
            auto finish = look_mode && look_ram ? mk5finish::Read3(look_mode(), [&](unsigned slot) {
                const uint32_t at = mk3::wide::kPaletteTable + slot * mk3::wide::kPaletteEntry;
                return uint32_t(look_ram(at)) | uint32_t(look_ram(at + 16)) << 16;
            },shown_pens,kFrameWidth*mk5look23::kHudBand3) : mk5finish::Frame{};
            finish.Picture(kFrameWidth, kFrameHeight, shown_pens, rgb);
            // A row of what is behind the pixels shown (`pens_`, `flag` a mark of theirs kept as kSceneryRgb): most show their own, the
            // same pen at the same place, so 16 at a time are taken as such and only a block with another pen looks at each. (The
            // observer's other marks name no colour: they are not compared.)
            const auto under = [&](uint32_t* to, const uint32_t* pens_, uint32_t flag, size_t y) {
                static_assert(kFrameWidth % 16 == 0); constexpr uint32_t kPen = FloorBlood::kMark | 0xffff;
                const uint32_t *const own = shown_pens + y * kFrameWidth, *const row = shown + y * kFrameWidth;
                for (size_t from = 0; from < size_t(kFrameWidth); from += 16) {
                    uint32_t was[16], now[16], other = 0;
                    for (size_t i = 0; i < 16; ++i) { was[i] = pens_[from + i]; other |= (was[i] ^ own[from + i]) & kPen; }
                    for (size_t i = 0; i < 16; ++i) now[i] = row[from + i] | ((was[i] & flag) ? kSceneryRgb : 0);
                    std::memcpy(to + from, now, sizeof now);
                    if (other) for (size_t i = 0, x = from; i < 16; ++i, ++x) if (const uint32_t pen = was[i] & kPen; pen != (own[x] & kPen))
                        to[x] = rgb(pen) | (was[i] & flag ? kSceneryRgb : 0);
                }
            };
            Rows([&](unsigned line) { const size_t y = line;   // a row of both, while its pens are at hand
                const uint32_t *const row_pens_ = shown_pens + y * kFrameWidth, *const behind = &backdrop_pens[(y + kTop) * kWidth + kLeft];
                uint32_t *const row = shown + y * kFrameWidth, *const back = &backdrop[y * kFrameWidth];
                for (size_t x = 0; x < size_t(kFrameWidth); ++x) row[x] = rgb(row_pens_[x]);
                if (finish.active) finish.Row(kFrameWidth, line, [&](unsigned x, int = 0) {
                    return uint16_t(row_pens_[x] & FloorBlood::kMark ? kBlackPen : row_pens_[x]);
                }, row, nullptr, [](unsigned) { return false; });
                under(back, behind, DmaLayers::kScenery, y);
            });
            patched_.clear();
            if (finish.active && finish.walled())
                mk5finish::Patch(kFrameWidth, kFrameHeight, [&](int x, int y) {
                    const uint32_t pen = shown_pens[size_t(y) * kFrameWidth + size_t(x)];
                    return pen & FloorBlood::kMark ? uint8_t(0) : finish.Kind(uint16_t(pen), rgb(pen));
                }, [&](int x, int y, int from) {
                    const size_t line = size_t(y) * kFrameWidth, to = line + size_t(x), a = line + size_t(from);
                    patched_.push_back({to, a}); presentation[to] = presentation[a]; backdrop[to] = backdrop[a];
                });
            if (look_mode && NoScenery() && !(wide && wide_present)) {
                const auto grown = [&](size_t i, int column) { backdrop[i] = backdrop[i / kFrameWidth * kFrameWidth + size_t(column)]; };
                if (!mk5wide::FlatMargins(presentation.data(), unsigned(kFrameHeight), grown, 0) && !InFight()) mk5wide::CloseEnds(presentation.data(), unsigned(kFrameHeight), grown, 0);
            }
            fighter_work.Complete(frames + 1, fighters);
            if (fighters.serial) {
                Rows([&](unsigned y) {
                    const size_t at = size_t(y) * kFrameWidth;
                    if (!fighters.underlay.empty()) under(&fighters.underlay[at], &fighters.underlay[at], 0, y);
                    if (!fighters.backdrop.empty()) under(&fighters.backdrop[at], &fighters.backdrop[at], kSceneryRgb, y);
                });
                for (auto& l : fighters.layers) for (uint32_t& v : l.pixels) if (v >> 24) v = 0xff000000u | rgb(v);
            }
            ReadArt(palette); ReadSelect();
            if (wide && wide_present) fighters.dressing.stage.arena = 0;   // the window paints the wide frame's
            else {
            mk3art::Hand(art_, kFrameWidth, kFrameHeight, stood_[0], rose_, mk5wide::kWideMargin, [](int, int) { return 0; }, art_.Fall(stood_[1]), uint32_t(frames), colour, [&](size_t i) { return StageDot(i); }, fighters.dressing.stage);
            lamps_[0].Find(fighters.dressing.stage, kFrameWidth, mk5wide::kWideMargin);
            sides_.Keep(art_, kFrameWidth, kFrameHeight, 0, kFrameWidth, fighters.dressing.stage);
            Bleed(fighters, presentation_pens, kFrameWidth, 0);
            ShowSelect(fighters, presentation, unsigned(kFrameWidth));
            }
        }
        if (wide) PresentWide(shade);
        CloseDoors();
        ++frames;
        if (presented) presented(*this);
    }
    // The continue screen's doors close from above and below over the fight's frozen page. By then the fight is over for the painted stage and the
    // fighters, and what stands past the arcade's 400 columns lost its palettes to the doors: the fight's last whole frame stays behind them instead,
    // as MK2's (mk2_doors.hpp), and past the 400 columns their edge goes on in black, as the screen they end in. Presentation only, not state.
    mk2doors::Picture before_doors_; std::vector<uint16_t> doors_page_; bool doors_shut_ = false;
    void CloseDoors() {
        if (!layers || !look_stage || !look_mode || look_mode() != unsigned(mk2doors::kMode)) { before_doors_ = {}; return; }
        const bool w = wide && wide_present; auto &shown = w ? wide_presentation : presentation, &behind = w ? wide_backdrop : backdrop;
        auto& lit = w ? wide_emissive : emissive; auto& f = w ? wide_fighters : fighters;
        if (look_stage()) { before_doors_ = {shown, behind, lit, f, w ? draw_frame_ : mk5draw::Frame{}}; doors_page_ = pens; doors_shut_ = false; return; }
        if (!before_doors_) return;
        constexpr int W = kFrameWidth, H = kFrameHeight, kGap = 6;   // kGap: rows a door may have alike with the page under it
        const auto changed = [&](int x, int y) { const size_t i = size_t(y + kTop) * kWidth + size_t(x + kLeft); return pens[i] != doors_page_[i]; };
        std::array<int, W> top{}, low{}; int rest = 0; bool shut = true;   // each column's rows between the doors; none once they shut
        if (!doors_shut_) for (int x = 0; x < W; ++x) {
            int a = 0, b = H;
            for (int y = 0; y < H && y < a + kGap; ++y) if (changed(x, y)) a = y + 1;
            for (int y = H - 1; y >= a && y >= b - kGap; --y) if (changed(x, y)) b = y;
            for (int y = a; y < b; ++y) rest += changed(x, y);
            top[size_t(x)] = a; low[size_t(x)] = b; shut &= a >= b;
        }
        if (!shut && rest > W * H / 16) { before_doors_ = {}; return; }   // another page, not the doors
        doors_shut_ = shut;   // the page keeps the fight's sides a few frames more: they stay black until the mode is over
        if (before_doors_.record.serial) before_doors_.record.Resolve();
        ++before_doors_.fighters.dressing.stage.tick;   // the painted stage goes on moving
        mk2doors::Picture out = before_doors_; auto& r = out.record;
        const int wide_width = int(shown.size() / size_t(H)), margin = (wide_width - W) / 2; const size_t n = shown.size(); const bool record = r.serial && r.writer.size() == n;
        out.fighters.serial = out.fighters.serial && out.fighters.underlay.size() == n ? frames + 1 : 0;
        for (int y = 0; y < H; ++y) for (int x = -margin; x < W + margin; ++x) {
            const size_t c = size_t(std::clamp(x, 0, W - 1)), i = size_t(y * wide_width + x + margin); if (y >= top[c] && y < low[c]) continue;
            out.Door(i, int(c) == x ? 0xff000000u | presentation[size_t(y * W + x)] : 0xff000000u);
            if (record) { r.writer[i] = mk5draw::kGenerated; r.under[i] = mk5draw::kUnknown; r.pen[i] = 0; }
        }
        if (record) { r.serial = frames + 1; r.Mark(); r.count = {}; for (const uint32_t id : r.writer) ++r.count[std::min<uint32_t>(id, mk5draw::kFirst)]; } else r = {};
        shown = std::move(out.shown); behind = std::move(out.backdrop); lit = std::move(out.lit); f = std::move(out.fighters); if (w) draw_frame_ = std::move(r);
    }
    // Self-check of `fighters`: its layers over the underlay at 1x (opaque order kept) must give `presentation`; mismatched pixels.
    uint64_t FighterMismatched() const {
        if (!fighters.serial) return 0;
        std::vector<uint32_t> img = fighters.underlay;
        for (const auto& l : fighters.layers)
            for (unsigned y = 0; y < l.height; ++y) for (unsigned x = 0; x < l.width; ++x) {
                const int fx = l.x + int(x), fy = l.y + int(y);
                const uint32_t v = l.pixels[size_t(y) * l.width + x];
                if (!(v >> 24) || fx < 0 || fy < 0 || fx >= kFrameWidth || fy >= kFrameHeight) continue;
                const size_t i = size_t(fy) * kFrameWidth + size_t(fx);
                if (fighters.opaque_order[i] < l.order) img[i] = v;
            }
        uint64_t n = 0;
        for (size_t i = 0; i < img.size(); ++i) n += (img[i] & 0xffffff) != presentation[i];
        return n;
    }
    static uint32_t Rgb(uint16_t c) {
        const auto five = [](unsigned v) { v &= 31; return (v << 3) | (v >> 2); };
        return five(c >> 10) << 16 | five(c >> 5) << 8 | five(c);
    }
};

} // namespace mk3
