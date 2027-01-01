#pragma once
#include "mk5_hud_8x.hpp"
#include "mk5_select.hpp"
#include <cmath>
// The select screen's sheet (mk5_select.hpp), made on the composing thread: the portraits as shown and as confirmed, the
// medal, then the letters (title, credits, the players' numbers), all at 8x. A portrait takes its Hi-Res Art picture when
// the store has one (asked for as a fighter's layer, so the same tool draws it), else its own pixels made larger.
namespace mk5select {
inline constexpr unsigned kBandRows = 22, kBandH = kBandRows * kScale;
static_assert(kFirst.sheet_width == kCells * kWidth * kScale && kFirst.sheet_height == kFirst.letters + 3 * kBandH && kSecond.sheet_width == 12 * 55 * kScale && kSecond.sheet_height == kSecond.letters + 3 * kBandH && kThird.sheet_width == 15 * 48 * kScale && kThird.letters == 2 * 59 * kScale && kThird.sheet_height == kThird.letters + 3 * kBandH);
inline constexpr unsigned kBandLeft = 67, kDigitStep = 32;   // the frame's column the title's and the credits' bands start at
// Catmull-Rom at 8x, an axis at a time.
inline std::vector<uint32_t> Larger(const Picture& p) {
    const auto pass = [](const std::vector<float>& a, unsigned w, unsigned h) {   // each row 8 times as long, the axes turned
        std::vector<float> o(size_t(w) * kScale * h * 3);
        for (unsigned x = 0; x < w * kScale; ++x) {
            const float at = (float(x) + .5f) / kScale - .5f; const int from = int(std::floor(at)); const float t = at - float(from);
            const float k[4] = {((-.5f * t + 1) * t - .5f) * t, (1.5f * t - 2.5f) * t * t + 1, ((-1.5f * t + 2) * t + .5f) * t, (.5f * t - .5f) * t * t};
            for (unsigned y = 0; y < h; ++y) for (unsigned c = 0; c < 3; ++c) { float v = 0; for (int i = 0; i < 4; ++i) v += k[i] * a[(size_t(y) * w + size_t(std::clamp(from - 1 + i, 0, int(w) - 1))) * 3 + c]; o[(size_t(x) * h + y) * 3 + c] = v; }
        }
        return o;
    };
    std::vector<float> a; a.reserve(p.pixels.size() * 3);
    for (const uint32_t v : p.pixels) for (const int s : {16, 8, 0}) a.push_back(float(v >> s & 255));
    a = pass(pass(a, p.width, p.height), p.height, p.width * kScale);
    std::vector<uint32_t> o(a.size() / 3);
    for (size_t i = 0; i < o.size(); ++i) { o[i] = 0xff; for (unsigned c = 0; c < 3; ++c) o[i] = o[i] << 8 | uint32_t(std::clamp(a[i * 3 + c] + .5f, 0.f, 255.f)); }
    return o;
}
struct Maker {
    decltype(Screen::sheet) sheet; std::array<bool, 2 * kMost> large{}; std::vector<uint8_t> letters;
    // find(layer): its 8x picture or null (LargeStore::Find). mask: the frame's letters (mk5look23::ScreenLetter). shown: its
    // pixels: MK3's letters keep their light, whose dark edge is their shadow.
    template <class Find> void Make(Screen& s, const std::vector<uint8_t>& mask, unsigned width, unsigned height, const std::vector<uint32_t>& shown, Find&& find) {
        const Layout& of = *s.layout; const unsigned kLetters = 2 * of.cells;
        for (unsigned i = 0; i < 2 * of.cells; ++i) {
            const Picture& p = s.art->cell[i]; if (large[i] || !p.width) continue;   // MK1's medal has no second
            const unsigned kCellW = of.width * kScale, kCellH = of.height * kScale; mk5presentation::FighterLayer layer; layer.width = p.width; layer.height = p.height; layer.smooth = true; layer.pixels = p.pixels;
            const std::shared_ptr<const mk5presentation::LargeFighter> art = find(layer);
            if (!art && sheet[i]) continue;
            auto to = std::make_shared<Patch>(Patch{i % of.cells * kCellW, i / of.cells * kCellH, kCellW, kCellH, {}});
            constexpr unsigned m = unsigned(mk5presentation::fighter_margin) * kScale;
            if (art && art->width == kCellW + 2 * m && art->height == kCellH + 2 * m) {
                to->pixels.resize(size_t(kCellW) * kCellH); large[i] = true;
                for (unsigned y = 0; y < kCellH; ++y) for (unsigned x = 0; x < kCellW; ++x) {
                    // Its soft border is a fighter's: the cell is whole to its edge.
                    const uint32_t c = art->pixels[size_t(std::clamp(y, 4u, kCellH - 5) + m) * art->width + std::clamp(x, 4u, kCellW - 5) + m], a = std::max(c >> 24, 1u);
                    uint32_t v = 0xff; for (const int b : {16, 8, 0}) v = v << 8 | std::min((c >> b & 255) * 255 / a, 255u); to->pixels[size_t(y) * kCellW + x] = v;
                }
            } else if (!sheet[i]) to->pixels = Larger(p);
            else continue;
            sheet[i] = std::move(to);
        }
        if (mask.size() == size_t(width) * height) {
            const int off = (534 - int(width)) / 2; std::vector<uint8_t> now(size_t(2) * kBandRows * 400 + 8, 0);
            for (unsigned b = 0; b < 2; ++b) for (unsigned y = 0; y < kBandRows; ++y) {
                const unsigned row = of.band_top[b] + y; if (row >= height || y >= of.rows || !(s.rows[row / 32] >> (row % 32) & 1)) continue;
                for (unsigned x = 0; x < 400; ++x) {
                    const size_t at = size_t(row) * width + size_t(int(x + kBandLeft) - off); const uint8_t is = mk5look23::ScreenLetter(mask[at]);
                    now[(size_t(b) * kBandRows + y) * 400 + x] = of.arena == kArena3 && shown.size() == mask.size() ? is ? uint8_t(shown[at] >> 8) : uint8_t(0) : is;
                }
            }
            if (s.light >= 1 && now != letters) { letters = std::move(now); Write(*s.art, of); }   // the fade's letters stay as they were
        }
        if (!sheet[kLetters]) { letters.assign(size_t(2) * kBandRows * 400 + 8, 0); Write(*s.art, of); }
        if (s.art->stone) sheet[of.stone] = s.art->stone;
        s.sheet = sheet;
    }
private:
    void Write(const Art& art, const Layout& of) {
        const unsigned kLineW = of.line;
        auto to = std::make_shared<Patch>(Patch{0, of.letters, kLineW, 3 * kBandH, {}}); to->pixels.assign(size_t(kLineW) * 3 * kBandH, 0xff000000u);
        const auto put = [&](std::vector<uint32_t> a, unsigned w, unsigned h, unsigned x0, unsigned y0) {
            for (unsigned k = 1; k < kScale; k *= 2) a = mk5presentation::Scale2x(a, w * k, h * k);
            for (unsigned y = 0; y < h * kScale; ++y) for (unsigned x = 0; x < w * kScale; ++x) if (a[size_t(y) * w * kScale + x]) to->pixels[size_t(y0 + y) * kLineW + x0 + x] = 0xffffffffu;
        };
        for (unsigned b = 0; b < 2; ++b) { std::vector<uint32_t> a(size_t(kBandRows) * 400); for (size_t i = 0; i < a.size(); ++i) a[i] = letters[size_t(b) * a.size() + i];
            if (of.arena == kArena3) { for (auto& v : a) v = v << 16 | v << 8 | v; a = Larger({400, kBandRows, std::move(a)}); for (unsigned y = 0; y < kBandH; ++y) std::copy_n(a.begin() + ptrdiff_t(size_t(y) * 3200), 3200, to->pixels.begin() + ptrdiff_t(size_t(b * kBandH + y) * kLineW)); continue; }
            put(std::move(a), 400, kBandRows, 0, b * kBandH); }
        for (unsigned d = 0; d < 2; ++d) {   // in the middle of its square
            const Picture& p = art.digit[d]; if (p.width > 26 || p.height > 20) continue;
            std::vector<uint32_t> a(size_t(kDigitStep) * kBandRows); const unsigned x0 = (kDigitStep - p.width) / 2, y0 = (kBandRows - p.height) / 2;
            for (unsigned y = 0; y < p.height; ++y) for (unsigned x = 0; x < p.width; ++x) a[size_t(y0 + y) * kDigitStep + x0 + x] = p.pixels[size_t(y) * p.width + x] != 0;
            put(std::move(a), kDigitStep, kBandRows, d * kDigitStep * kScale, 2 * kBandH);
        }
        sheet[2 * of.cells] = std::move(to);
    }
};
// The fighters stand on the painted floor, kLift rows above the arcade's, whose feet touch the frame's last row.
inline constexpr unsigned kLift = 4;
inline void Pose(mk5presentation::FighterFrame& f, unsigned width,const Screen& select) {
    for(auto& l:f.layers){
        const unsigned p=l.x+int(l.width/2)<int(width/2)?0:1;
        const int id=select.who[p];
        if(!select)continue;
        if(select.hide[p] || (id>=int(mk5secret::First) && select.cell[id]==kLocked)){
            std::fill(l.pixels.begin(),l.pixels.end(),0);
            continue;
        }
        if(id<int(mk5secret::First))continue;
        for(auto& pixel:l.pixels){
            if(!(pixel>>24))continue;
            for(const auto& ink:select.art->cloth){
                const uint32_t rgb=pixel&0xffffff;
                if(rgb==ink.yellow || rgb==ink.alternate){
                    pixel=(pixel&0xff000000)|(id==int(mk5secret::First)?ink.green:ink.red);break;
                }
            }
        }
    }
}
inline void Lift(mk5presentation::FighterFrame& f, unsigned width) {
    const auto& select=f.dressing.stage.select;
    for(auto& l:f.layers){
        l.y-=int(kLift);
        if(width==534)l.x+=l.x+int(l.width/2)<267?-59:59;
    }
    // The stone screen is drawn behind every preview. Its new side columns
    // extend past the original 400-pixel clip in widescreen.
    if(width==534 && select)std::fill(f.opaque_order.begin(),f.opaque_order.end(),0);
    const size_t n = size_t(kLift) * width;
    if (f.opaque_order.size() > n) { std::move(f.opaque_order.begin() + ptrdiff_t(n), f.opaque_order.end(), f.opaque_order.begin()); std::fill(f.opaque_order.end() - ptrdiff_t(n), f.opaque_order.end(), 0); }
}
// Keep all nine choices visible while the shader warms up or after the slow GPU fallback.
inline void Fallback(const Screen& s,unsigned width,std::vector<uint32_t>& pixels){
    if(!s || width<400 || pixels.size()<width*254)return;
    const int mid=int(width)/2;
    const auto put=[&](int x,int y,uint32_t c){
        if(!(s.rows[y/32]>>(y%32)&1))return;
        const auto dim=[&](unsigned shift){return unsigned(float(c>>shift&255)*s.light)<<shift;};
        pixels[size_t(y)*width+x]=dim(16)|dim(8)|dim(0);
    };
    for(int y=30;y<=223;++y)for(int x=-184;x<184;++x){
        const int edge=std::min({184+x,183-x,y-30,223-y});
        const unsigned grain=unsigned(11*x+17*y+x*y)&7u;
        const unsigned shade=edge<2?31:edge<4?117:edge<6?55:edge<8?37:66+grain;
        put(mid+x,y,shade*0x010101);
    }
    // The original floor has a separate, baked-in silhouette below each actor.
    for(unsigned p=0;p<2;++p)if(s.hide[p])
        for(unsigned y=224;y<254;++y)for(unsigned x=0;x<width/2-92;++x)
            pixels[y*width+(p?width-1-x:x)]=pixels[y*width+mid-90+x%16];
    for(unsigned i=0;i<kCells;++i){
        const bool bottom=i>=8 || (i>=2 && i<=4);
        const int column=i<8?(kFacts[i].x-235)/67:(i==8?-2:2);
        const int x=mid+column*45-20,y=bottom?129:66;
        const unsigned cell=s.cell[i]==kLocked?kMedal:i+(s.cell[i]==kPicked?kCells:0);
        const auto& pic=s.art->cell[cell];
        if(!pic.width)continue;
        const bool a=s.state[0] && s.who[0]==int(i),b=s.state[1] && s.who[1]==int(i);
        for(int v=-2;v<54;++v)for(int u=-2;u<43;++u){
            uint32_t c=a && (!b || u+v<46)?0x30ff54:b?0xff3828:0x19191c;
            if(u>=0 && u<41 && v>=0 && v<52)c=s.cell[i]==kFlash?0xffffff:pic.pixels[size_t(v*74/52)*59+u*59/41];
            if(i>=8 && s.cell[i]==kLocked && u>=0 && u<41 && v>=0 && v<52)
                c=((c>>16&255)*85/100<<16)|((c>>8&255)*85/100<<8)|(c&255)*85/100;
            if(i>=8 && s.breaking[i-8] && u>=0 && u<41 && v>=0 && v<52){
                const float t=std::clamp((float(s.breaking[i-8])-3)/23,0.f,1.f);
                const float x=(u-20)/41.f,y=(v-25.5f)/52-.56f*t*t,r=std::sqrt(x*x+y*y);
                const float a=std::atan2(y,x)*2.22817f+7+.18f*std::sin(31*r);
                const float travel=t*(.43f+.062f*((int(std::floor(a))+14)*7%11)+.44f*t);
                const float edge=std::abs(a-std::round(a))*r*.45f;
                if(r>travel && edge>.002f+.025f*t){
                    const int sx=int(59*(.5f+x*(1-travel/r))),sy=int(74*(.5f+y*(1-travel/r)));
                    if(sx>=0 && sx<59 && sy>=0 && sy<74)
                        c=edge<.013f+.025f*t?(i==8?0xacffb4:0xffae80):s.art->cell[kMedal].pixels[sy*59+sx];
                }
            }
            put(x+u,y+v,c);
        }
        for(unsigned p=0;p<2;++p)if(p?b:a){
            const auto& digit=s.art->digit[p];
            for(unsigned v=0;v<digit.height;++v)for(unsigned u=0;u<digit.width;++u)
                if(digit.pixels[size_t(v)*digit.width+u])put(x+int(u)+(p?39-int(digit.width):2),y+2+int(v),p?0xff3828:0x30ff54);
        }
    }
}
// The shader's constants (its cbuffer U) but the first two, its target's size.
inline void Constants(float* c, const Screen& s, uint32_t tick, unsigned width) {
    const uint32_t cells = [&] {
        uint32_t v = (uint32_t(s.hide[0])<<30) | (uint32_t(s.hide[1])<<31);
        for (unsigned i = 0; i < kMost; ++i) v |= uint32_t(s.cell[i]) << (2 * i);
        return v;
    }();
    c[2] = float(tick) / 54.7f; c[3] = float(width) / 534 * (8.f / 9); const int cur[4] = {s.who[0], s.who[1], s.state[0], s.state[1]};
    std::memcpy(c + 4, cur, sizeof cur); c[8] = s.light; std::memcpy(c + 9, &cells, 4); std::memcpy(c + 10,s.breaking.data(),8); std::memcpy(c + 12, s.rows.data(), 32);
}
}  // namespace mk5select
