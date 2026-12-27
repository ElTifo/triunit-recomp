#pragma once
#include "../include/mk5_draw_record.hpp"
#include "../include/mk5_select.hpp"
// MK3 Remastered's select screen (27/12/2026, the user's pick by the sheet: marble slabs, a steel frame, the cursors as tubes
// of light): the facts mk5_select.hpp's sheet is made from, read from the game's own RAM, program and graphics (a cache for
// the picture; not state, and nothing goes back).
namespace mk3select {
using namespace mk5select;
inline constexpr unsigned kChoosing3 = 4;   // the game's mode; it leaves by 9 or 13, which start while the screen still shows
inline constexpr uint32_t kFighter3[2] = {0x01060a10, 0x010615c0}, kState3[2] = {0x01060980, 0x01061530};   // RAM: under the cursor; 3 choosing, 4 confirmed
// The grid, five across from its upper left: 0x60 bits a place: the portrait's header (width, height, two offsets, graphics
// bit, command, palette), two words, the fighter's number. The seventh place is the dragon, no fighter's.
inline constexpr uint32_t kGrid = 0xff9e9c50, kConfirmed = 0xff9f3ef0;   // the palettes once confirmed, by the fighter's number
inline constexpr unsigned kDragon = 7;
inline constexpr int kLeft = 136, kAcross = 53, kTops[3] = {37, 102, 167};   // in the 534-column frame
inline constexpr uint32_t kDigit[2] = {0xffc93170, 0xffc93200};   // the players' numbers in the font: headers; its pens under 4 are their shadow

// word(bit): a word of the program.
template <class Word> std::shared_ptr<const Art> Load(Word&& word, const std::vector<uint8_t>& graphics) {
    const auto wide_word = [&](uint32_t at) { return uint32_t(word(at)) | uint32_t(word(at + 16)) << 16; };
    const auto rgb = [&](uint32_t palette, unsigned pen) { const unsigned c = word(palette + 16 + 16 * pen); const auto wide = [](unsigned v) { return v << 3 | v >> 2; }; return 0xff000000u | wide(c >> 10 & 31) << 16 | wide(c >> 5 & 31) << 8 | wide(c & 31); };
    const auto pens = [&](uint32_t header, unsigned w, unsigned h) { return mk5draw::Decode({wide_word(header + 64), 0, uint16_t(w), uint16_t(h), uint16_t(word(header + 96))}, graphics).pixels; };
    auto art = std::make_shared<Art>();
    for (unsigned i = 0; i < kThird.cells; ++i) {
        const uint32_t header = wide_word(kGrid + 0x60 * i); const auto p = pens(header, kThird.width, kThird.height);
        for (unsigned k = 0; k < 2; ++k) {
            const uint32_t palette = k && i != kDragon ? wide_word(kConfirmed + 32 * word(kGrid + 0x60 * i + 0x40)) : wide_word(header + 112);
            Picture& to = art->cell[i + kThird.cells * k]; to = {kThird.width, kThird.height, std::vector<uint32_t>(p.size())};
            for (size_t n = 0; n < p.size(); ++n) to.pixels[n] = rgb(palette, p[n]);
        }
    }
    for (unsigned d = 0; d < 2; ++d) {
        const unsigned w = std::min<unsigned>(word(kDigit[d]), 26), h = std::min<unsigned>(word(kDigit[d] + 16), 20); art->digit[d] = {w, h, {}};
        for (const uint16_t pen : pens(kDigit[d], w, h)) art->digit[d].pixels.push_back(pen != mk5draw::kAbsent && pen >= 4);
    }
    return art;
}
struct Follow {
    std::shared_ptr<const Art> art; Screen now; std::array<uint8_t, kMost> fighter{}; bool open = false;   // open: the last frame showed it
    template <class Ram, class Word> void Read(unsigned mode, Ram&& ram, Word&& word, const std::vector<uint8_t>& graphics) {
        if (mode != kChoosing3 && !open) { now = {}; return; }
        if (!art) { art = Load(word, graphics); for (unsigned i = 0; i < kThird.cells; ++i) fighter[i] = uint8_t(word(kGrid + 0x60 * i + 0x40)); }
        now.art = art; now.layout = &kThird;
        if (mode != kChoosing3) return;   // leaving, the cursors stay as they were
        for (unsigned p = 0; p < 2; ++p) {
            const unsigned who = ram(kFighter3[p]), state = ram(kState3[p]); now.state[p] = 0;
            for (unsigned i = 0; i < kThird.cells; ++i) if (fighter[i] == who) { now.who[p] = int(i); now.state[p] = state == 3 ? 1 : state == 4 ? 2 : 0; }
        }
    }
    // Whether the finished frame shows it, asked of its pixels: the mode outlives it on both sides. The first frame without it is
    // black, and so is the page before it once the game clears it (whole, its pen is a flash of blue).
    bool See(const uint32_t* shown, unsigned width, unsigned height) {
        if (!now || height < 254 || width < 400) return open = false;
        const int off = (534 - int(width)) / 2; unsigned seen = 0;
        for (unsigned i = 0; i < kThird.cells; ++i) {
            std::array<unsigned, 3> hit{}; unsigned n = 0;
            for (unsigned y = 0; y < kThird.height; y += 2) for (unsigned x = y / 2 % 2; x < kThird.width; x += 2) {
                const uint32_t c = shown[size_t(kTops[i / 5] + int(y)) * width + size_t(kLeft + kAcross * int(i % 5) - off + int(x))] & 0xffffff; const size_t at = size_t(y) * kThird.width + x; ++n;
                hit[kPlain] += c == (now.art->cell[i].pixels[at] & 0xffffff); hit[kPicked] += c == (now.art->cell[i + kThird.cells].pixels[at] & 0xffffff);
                hit[kFlash] += (c & 255) > 200 && (c & 255) == (c >> 8 & 255) && (c & 255) == (c >> 16);
            }
            const auto best = std::max_element(hit.begin(), hit.end()); seen += *best * 2 > n;
            if (*best * 4 > n) now.cell[i] = uint8_t(best - hit.begin());   // a fighter may stand over a good part of one
        }
        const bool was = open; open = seen >= 9; now.rows.fill(~0u); now.light = open ? 1.f : 0.f;
        if (!open && !was && (shown[0] & 0xffffff)) {   // the game clears the page before from its lower left corner
            const uint32_t* corner = shown + size_t(150) * width + (width - 400) / 2;
            for (unsigned i = 0; i < 100 * 32; ++i) if ((corner[size_t(i / 32) * width + i % 32] ^ *corner) & 0xffffff) return false;
            return true;
        }
        return open || was;
    }
};
}  // namespace mk3select
