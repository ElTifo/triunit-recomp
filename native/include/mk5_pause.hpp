#pragma once
#include "mk5_draw_record.hpp"
#include "mk5_hud_8x.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>
// The pause: Mk5Window::Pump(true) holds the game's thread between two of its frames, so nothing of the game moves, is lost or
// read. The pause's message: PAUSED in the game's own large letters, cut from the player's ROM when the game is first paused.
namespace mk5pause {
// A game's table of letters (A first, a pointer each, to: width, height, two offsets, the picture's graphics bit, its DMA word):
// address-only facts of each revision. fold: what MK1's pictures' addresses carry above the graphics; command: their bits a pixel.
struct Letters { uint32_t table, fold; uint16_t command; uint16_t kept; uint32_t colour; };   // kept: the pen of a letter's own shadow
inline constexpr Letters kLetters[3] = {{0xffcdaf10, 0x02000000, 0x6000, 15, 0xffde28}, {0xffa21730, 0, 0x1000, 15, 0xffde28}, {0xffab0ce0, 0, 0x4000, 1, 0xffffff}};
struct Picture { unsigned width = 0, height = 0; std::vector<uint32_t> pixels; };   // 0xAARRGGBB, straight alpha
// What the window reads as it pauses; the game sets it before its window opens (game 0: this program has no pause).
struct Source { unsigned game = 0; const std::vector<uint8_t>*program = nullptr, *graphics = nullptr; bool remastered = false; };
inline Source source;
// The word at `large_scale` in the look of the game's Remastered texts (mk5presentation::ScreenGlyph), or as the arcade draws its own.
inline Picture Word(unsigned game, const std::vector<uint8_t>& program, const std::vector<uint8_t>& graphics, bool remastered) {
    const Letters& set = kLetters[game - 1]; constexpr unsigned edge = 2, gap = 1;
    const auto word = [&](uint32_t bit) { const size_t at = size_t(bit - 0xff800000u) / 8; return bit >= 0xff800000u && at + 1 < program.size() ? uint32_t(program[at] | program[at + 1] << 8) : 0u; };
    const auto pair = [&](uint32_t bit) { return word(bit) | word(bit + 16) << 16; };
    std::vector<mk5draw::Piece> letters; unsigned width = 2 * edge, height = 0;
    for (const char c : {'P', 'A', 'U', 'S', 'E', 'D'}) {
        const uint32_t at = pair(set.table + 32u * uint32_t(c - 'A')); const uint16_t w = uint16_t(std::min(word(at), 32u)), h = uint16_t(std::min(word(at + 16), 32u));
        letters.push_back(mk5draw::Decode({pair(at + 64) - set.fold, 0, w, h, set.command}, graphics));
        width += w + gap; height = std::max<unsigned>(height, h);
    }
    const unsigned rows = height + 2 * edge; std::vector<uint32_t> in(size_t(width) * rows); unsigned x = edge, tall = 0;
    for (const auto& l : letters) {
        for (unsigned v = 0; v < l.height; ++v) for (unsigned u = 0; u < l.width; ++u) {
            const uint16_t pen = l.pixels[size_t(v) * l.width + u]; if (!pen || pen == mk5draw::kAbsent) continue;
            const uint32_t lit = game == 3 ? 0x010101u * std::min(255u, (pen + 1u) * 16u) : set.colour;   // MK3's letters are drawn in greys
            in[size_t(v + edge) * width + x + u] = pen == set.kept ? 1u : 0x01000000u | lit;
            if (pen != set.kept) tall = std::max(tall, v + 1);
        }
        x += l.width + gap;
    }
    if (!remastered) { for (auto& p : in) p = p > 1 ? 0xff000000u | (p & 0xffffff) : p ? 0xff000000u : 0u; return {width, rows, std::move(in)}; }
    if (game == 3) {   // greys: their softened field cut smooth, over the same field of the letters and their shadow, a little wider
        constexpr unsigned s = mk5presentation::large_scale; Picture out{width * s, rows * s, std::vector<uint32_t>(size_t(width) * rows * s * s)};
        const auto step = [](float v, float a, float b) { const float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); };
        for (unsigned y = 0; y < out.height; ++y) for (unsigned x = 0; x < out.width; ++x) {
            const float at[2] = {(float(x) + .5f) / s - .5f + 1, (float(y) + .5f) / s - .5f + 1}; const int u = int(at[0]) - 1, v = int(at[1]) - 1;
            const auto weight = [](float t, int k) { return (k == 0 ? t * (t * (2 - t) - 1) : k == 1 ? t * t * (3 * t - 5) + 2 : k == 2 ? t * (t * (4 - 3 * t) + 1) : t * t * (t - 1)) / 2; };
            float letter = 0, all = 0;
            for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) if (const int c = u - 1 + i, r = v - 1 + j; c >= 0 && r >= 0 && c < int(width) && r < int(rows)) {
                const float w = weight(at[0] - float(u + 1), i) * weight(at[1] - float(v + 1), j); const uint32_t o = in[size_t(r) * width + size_t(c)];
                if (o > 1) letter += w * float(o & 255) / 255;
                all += o ? w : 0.f;
            }
            const float lit = step(letter, .4f, .52f), dark = step(all, .1f, .22f), a = std::max(lit, dark); if (a <= 0) continue;
            const uint32_t c = mk5presentation::ScreenRamp(0xffffff, std::clamp((float(y) / s - edge) / float(tall), 0.f, 1.f)); uint32_t d = uint32_t(a * 255 + .5f) << 24;
            for (unsigned b = 0; b < 24; b += 8) d |= uint32_t(float(c >> b & 255) * lit / a) << b;
            out.pixels[size_t(y) * out.width + x] = d;
        }
        return out;
    }
    in.push_back(edge << 16 | tall);
    const auto art = mk5presentation::ScreenGlyph(in, width, rows, uint8_t(game)); return {art->width, art->height, art->pixels};
}
}
