// MK3 Remastered: the floor splashes stay on the arena floor for the whole fight and are cleared when a new fight
// starts, as MK1 (mk5_live_video.cpp) and MK2 (mk2_video.hpp). Presentation only: read-only on the program's state,
// never writes video RAM, palette or registers; the pixels are the program's own splash frame, decoded from the user's
// graphics ROM (EnableFloorBlood, mk3_dma.hpp). Facts (addresses only) from the read-only probes of plan 2026-11-19
// (stage A, routes match, r1fin00/01, r2t0, r2e2, r3s00):
// - kFrame: header of the splash frame that rests on the floor (35 x 11). The other frames deleted by the same
//   routine end in the air (drops) and are not kept.
// - kLandings: the two frames before it, as the drop meets the floor (the list that ends at ffa6b120); kGrown: how much of the pool
//   has fallen by each, of 256, as MK1 and MK2.
// - kEnqueue: the object walker stages the draw; A10 = video RAM XY of its first pixel (page, camera and flip
//   applied), A5 = page, A4 = camera.
// - kKeep: the splash object deletes itself (A8); the stain stays at the world position of its last staged draw.
// - kRound with A0 = 1: the round counter store of round 1 (a new fight); kArenaSwitch: the arena store of the
//   in-fight arena change. Both clear.
// - kWalk with A0 = kWorldList: the world-object pass; its first staged entry (cursor A1 - 0C0h) is composed when the
//   pump pops it, after the scenery. Page @kPage, camera A4, clip A14 (first) / A13 (past the last, the walker's
//   reject test); arena shown while @kArenaShown != 0.
// The program's fades (the screen fading to black between rounds, the arena darkening behind a finishing move) rewrite the
// arena's palette, even while no pass runs, as the stain keeps the colours of its keep: as MK1/MK2 (mk5_blood_shade.hpp),
// each stain pixel also keeps the pen of the video RAM word it first covered and that pen's brightness then, and the
// scanout's Present dims every stain of the frame by those same pens through the palette of that VBLANK against their
// brightness then (never brightened). Without a palette change the ratio is 1 and the colours are the kept ones,
// exactly, whatever the program draws under the stain later.
// With the blood DIP off the program never creates the splash, so nothing is kept.
#pragma once
#include "mk5_blood_shade.hpp"
#include "mk5_draw_record.hpp"
#include "mk5_gore.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace mk3 {

struct FloorBlood {
    static constexpr uint32_t kFrame = 0xffc83cb0, kLandings[] = {0xffc83bd0, 0xffc83c40}, kEnqueue = 0xff804410, kKeep = 0xffa6aaf0, kRound = 0xff811430,
        kArenaSwitch = 0xff90ebe0, kWalk = 0xff805060, kWorldList = 0x0105dc10, kPage = 0x0105d7c0, kArenaShown = 0x01062100;
    static constexpr int kWidth = 35, kHeight = 11;
    static constexpr uint16_t kGrown[] = {110, 200};
    static constexpr uint32_t kMark = 0x00800000;   // a presentation pen holding an RGB555 colour instead of a palette index
    using Colors = std::array<uint16_t, 16>;         // 4-bit frame: palette slot + 0..15
    struct Staged { int16_t x = 0, y = 0; bool flip = false; };   // world position of the first pixel column/row
    struct Pass { uint32_t cursor = 0, page = 0, camera = 0, clip_start = 0, clip_end = 0; bool shown = false; };
    // Per splash pixel, the floor it first covered: pen | mk5blood::kTaken (0 = not drawn yet) and its Sum then.
    struct Stain { Colors colors{}; std::array<uint16_t, kWidth * kHeight> pen{}; std::array<uint8_t, kWidth * kHeight> floor{}; };

    std::vector<uint8_t> shape;   // kWidth x kHeight palette indices from the ROM (not state); empty = disabled
    std::unordered_map<uint32_t, Staged> staged;   // splash objects drawn since their creation
    std::map<std::tuple<int16_t, int16_t, bool>, Stain> stains;
    std::vector<uint16_t> layer;   // per video RAM word: RGB555 | 0x8000, 0 = no stain
    std::vector<uint16_t> pens;    // per video RAM word under a stain: its Stain::pen (0 = never dimmed)
    std::vector<uint8_t> floor;    // and its Stain::floor
    Pass pass;
    // The painted stages' floor blood (mk5_gore.hpp; not state: made again by each world pass): each page's splashes, none of
    // them covered (video RAM columns, page lines), kept and still falling (slot: the palette of the arcade's own picture where
    // it already lies flat, over the same place; 0xffff: none), and the splash as a depth. landings: the place of each of kLandings against kFrame's.
    struct Splash { mk5gore::Stain stain; uint16_t slot = 0xffff; uint32_t object = 0; };
    std::array<std::vector<Splash>, 2> pools;
    std::vector<Splash> beyond;   // the wide pass's, in the world: the walker leaves out what falls past the arcade's edges (Beyond)
    std::tuple<std::array<std::vector<Splash>, 2>, std::vector<Splash>, bool> kept;   // pools, beyond and liquid, as Fields (mk3_save_state.hpp) lists them
    struct Landing { int x = 0, flipped = 0, y = 0; }; std::array<Landing, 2> landings;
    mk5gore::Stamp stamp;
    uint32_t source = 0; bool liquid = false;   // source: kFrame's picture in the graphics; liquid: a painted stage is shown, the arcade's flat splash is no fighter's part (Scanout::Bleed takes it off)

    // F4 (not state: after a load a stain stays at 4x until the next pass): the stains' pictures for the frame record, by
    // content (mk5draw::MakeStain); per video RAM word under a stain its tag ((picture + 1) << 16 | its offset in the
    // picture's box); the Book's order when the wide pass laid them; record: the draw record is on (mk3::Wide::Stains).
    mutable std::unordered_map<uint64_t, uint32_t> kinds;
    mutable std::vector<mk5draw::Stain> pictures;
    std::vector<uint32_t> tag;
    mutable uint64_t order = 0;
    mutable bool record = false;
    uint32_t Tag(const Colors& colors, bool flip) const {
        const auto five = [](unsigned v) { v &= 31; return (v << 3) | (v >> 2); };
        std::vector<uint32_t> argb(size_t(kWidth) * kHeight, 0u);
        for (int y = 0; y < kHeight; ++y) for (int x = 0; x < kWidth; ++x) {
            const auto v = shape[size_t(y) * kWidth + size_t(flip ? kWidth - 1 - x : x)];
            if (v) { const uint16_t c = colors[v]; argb[size_t(y) * kWidth + size_t(x)] = 0xff000000u | five(c >> 10) << 16 | five(c >> 5) << 8 | five(c); }
        }
        auto s = mk5draw::MakeStain(std::move(argb), uint16_t(kWidth), uint16_t(kHeight));
        const auto [at, fresh] = kinds.try_emplace(s.key, uint32_t(pictures.size()));
        if (fresh) pictures.push_back(std::move(s));
        return (at->second + 1) << 16;
    }
    uint32_t TagAt(size_t i) const { return i < tag.size() ? tag[i] : 0u; }
    bool enabled() const { return !shape.empty(); }
    uint16_t At(size_t i) const { return layer.empty() ? 0 : layer[i]; }
    // Whether VRAM's 512 words from `first` hold any stain (the scanout tests a line's pixels only then).
    bool Row(size_t first) const { return !layer.empty() && std::any_of(layer.begin() + first, layer.begin() + first + 512, [](uint16_t b) { return b != 0; }); }
    uint16_t Pen(size_t i) const { return pens.empty() ? 0 : pens[i]; }
    uint8_t Floor(size_t i) const { return floor.empty() ? 0 : floor[i]; }
    void Mask(size_t i) { if (!layer.empty()) layer[i] = 0; }
    void Mask(size_t i, size_t n) { if (!layer.empty()) std::fill_n(layer.begin() + ptrdiff_t(i), n, uint16_t(0)); }
    void Clear() {
        staged.clear(); stains.clear(); pass.cursor = 0; for (auto& p : pools) p.clear(); beyond.clear();
        std::fill(layer.begin(), layer.end(), uint16_t(0)); std::fill(pens.begin(), pens.end(), uint16_t(0));
        std::fill(floor.begin(), floor.end(), uint8_t(0));
    }

    // A splash the object walker stages, in the world; object 0: it is none, or not on the floor yet.
    template<class Word> Splash Falling(const uint32_t* a, Word&& word) {
        const uint32_t o = a[0], frame = o & 15 ? 0 : word(o + 0x1a0) | uint32_t(word(o + 0x1b0)) << 16;
        const size_t falls = size_t(std::find(std::begin(kLandings), std::end(kLandings), frame) - std::begin(kLandings));
        if (!enabled() || (frame != kFrame && falls == landings.size())) return {};
        const bool flip = word(o + 0xf0) & 0x10;   // the DMA start is the right column when mirrored
        const int x = int16_t(a[10]) - int16_t(a[5]) + int16_t(a[4]), y = int16_t(a[10] >> 16) - int16_t(a[5] >> 16) + int16_t(a[4] >> 16);
        if (frame != kFrame) { const Landing& at = landings[falls]; return {{int16_t(x + (flip ? at.flipped : at.x)), int16_t(y + at.y), flip, 0, kGrown[falls]}, 0xffff, o}; }
        staged[o] = {int16_t(x - (flip ? kWidth - 1 : 0)), int16_t(y), flip};
        return {{staged[o].x, staged[o].y, flip}, uint16_t(word(o + 0x140) & 0x7f00), o};
    }
    template<class Word> void Beyond(const uint32_t* a, Word&& word) { if (const Splash s = Falling(a, word); s.object) beyond.push_back(s); }
    void Lay(Splash s, uint32_t page, uint32_t camera) {
        s.stain.x = int16_t(s.stain.x - int16_t(camera) + int16_t(page)); s.stain.y = int16_t(s.stain.y - int16_t(camera >> 16));
        auto& pool = pools[page >> 24 & 1]; pool.erase(std::remove_if(pool.begin(), pool.end(), [&](const Splash& p) { return p.object && p.object == s.object; }), pool.end()); pool.push_back(s);
    }

    // Before every TMS instruction (DmaLayers::Step); ram: main RAM words, palette: palette RAM.
    void Step(uint32_t pc, const uint32_t* a, const std::vector<uint16_t>& ram, const std::vector<uint16_t>* palette) {
        if (!enabled()) return;
        const auto word = [&](uint32_t bit) -> uint16_t {
            const size_t i = (bit - 0x01000000) / 16;
            return bit >= 0x01000000 && i < ram.size() ? ram[i] : 0;
        };
        const auto splash = [&](uint32_t o) { return !(o & 15) && (word(o + 0x1a0) | uint32_t(word(o + 0x1b0)) << 16) == kFrame; };
        switch (pc) {
        case kRound: if (a[0] == 1) Clear(); break;
        case kArenaSwitch: Clear(); break;
        case kEnqueue:
            if (const Splash s = Falling(a, word); s.object) Lay(s, a[5], a[4]);
            break;
        case kKeep:
            if (const auto it = staged.find(a[8]); it != staged.end() && splash(a[8]) && palette) {
                const size_t slot = word(a[8] + 0x140) & 0x7f00;   // the slot is freed with the object: keep its colours
                auto& stain = stains[{it->second.x, it->second.y, it->second.flip}];
                for (size_t k = 0; k < stain.colors.size(); ++k) stain.colors[k] = (*palette)[slot + k];
                staged.erase(it);
            }
            break;
        case kWalk:
            if (a[0] == kWorldList) pass = {a[1] - 0xc0, uint32_t(word(kPage)) | uint32_t(word(kPage + 0x10)) << 16, a[4], a[14], a[13],
                                            word(kArenaShown) != 0};
            if (a[0] == kWorldList) {
                pools[pass.page >> 24 & 1].clear();
                if (pass.shown) {
                    for (const auto& [pose, stain] : stains) Lay({{std::get<0>(pose), std::get<1>(pose), std::get<2>(pose)}}, pass.page, pass.camera);
                    for (const Splash& s : beyond) Lay(s, pass.page, pass.camera);
                }
                beyond.clear();
            }
            break;
        }
    }
    // A DMA popped by the pump with this queue cursor (DmaLayers::Begin): the world pass's first entry composes over
    // `vram` (the words stored so far, DmaLayers::stored), whose pens are the floor references, with their brightness
    // through `palette` (null: never dimmed).
    void Pump(uint32_t cursor, const std::vector<uint16_t>& vram, const std::vector<uint16_t>* palette) {
        if (!pass.cursor || pass.cursor != cursor) return;
        pass.cursor = 0;
        Draw(pass, vram, palette);
    }
    void Draw(const Pass& p, const std::vector<uint16_t>& vram, const std::vector<uint16_t>* palette) {
        const int page_x = uint16_t(p.page), page_y = int(p.page >> 16);
        if (page_y != 0 && page_y != 256) return;
        if (pens.size() != layer.size()) { pens.assign(layer.size(), 0); floor.assign(layer.size(), 0); }
        std::fill_n(layer.begin() + page_y * 512, 256 * 512, uint16_t(0));
        std::fill_n(pens.begin() + page_y * 512, 256 * 512, uint16_t(0));
        std::fill_n(floor.begin() + page_y * 512, 256 * 512, uint8_t(0));
        if (record) { tag.resize(layer.size()); std::fill_n(tag.begin() + page_y * 512, 256 * 512, 0u); }
        if (!p.shown) return;
        const int camera_x = int16_t(p.camera), camera_y = int16_t(p.camera >> 16);
        const int left = int16_t(p.clip_start), top = int16_t(p.clip_start >> 16), right = int16_t(p.clip_end), bottom = int16_t(p.clip_end >> 16);
        for (auto& [pose, stain] : stains) {
            const auto [origin_x, origin_y, flip] = pose;
            const uint32_t picture = record ? Tag(stain.colors, flip) : 0u;
            for (int dy = 0; dy < kHeight; ++dy) {
                const int y = origin_y - camera_y + dy;
                if (y < top || y >= bottom || y >= 256) continue;
                for (int dx = 0; dx < kWidth; ++dx) {
                    const int x = origin_x - camera_x + dx;
                    const size_t k = size_t(dy) * kWidth + size_t(flip ? kWidth - 1 - dx : dx);
                    if (!shape[k] || x < left || x >= right || x + page_x >= 512) continue;
                    const size_t i = size_t(page_y + y) * 512 + size_t(page_x + x);
                    if (palette && !stain.pen[k]) {
                        stain.pen[k] = uint16_t(vram[i] | mk5blood::kTaken);
                        stain.floor[k] = uint8_t(mk5blood::Sum((*palette)[vram[i] & 0x7fff]));
                    }
                    layer[i] = uint16_t(stain.colors[shape[k]] | 0x8000);
                    pens[i] = stain.pen[k]; floor[i] = stain.floor[k];
                    if (picture) tag[i] = picture | uint32_t(dy * kWidth + dx);
                }
            }
        }
    }
};

} // namespace mk3
