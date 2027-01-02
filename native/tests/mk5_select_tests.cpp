// MK1, MK2 and MK3 Remastered's select screens (mk5_select.hpp, mk2_select.hpp, mk3_select.hpp, mk5_select_sheet.hpp): following each, seeing its frame, the sheet and the lift. Made-up pixels, no ROM, no GPU.
#include "mk5_select_sheet.hpp"
#include "../mk2/mk2_select.hpp"
#include "../mk3/mk3_select.hpp"
#include "../mk2/mk2_scanout.hpp"
#include "../mk3/mk3_scanout.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using namespace mk5select;
void verify(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
unsigned rom(uint32_t at) {
    for (const uint32_t d : kDigits) { if (at == d) return 8; if (at == d + 16) return 12; if (at == d + 64 || at == d + 80) return at == d + 80 ? 0x200 : 0; }
    if (at == kStone) return 64;
    return (at * 2654435761u >> 17 & 0x7fff) | 0x0421;   // no black: See skips it
}
uint8_t gfx(size_t at) { return uint8_t(at * 2654435761u >> 13 | 1); }
// The arcade's frame: every row lit, each portrait as asked.
std::vector<uint32_t> frame(const Art& art, unsigned width, const std::array<uint8_t, kMost>& cell) {
    std::vector<uint32_t> f(size_t(width) * 254, 0xff101010); const int off = (534 - int(width)) / 2;
    for (unsigned i = 0; i < 7; ++i) for (unsigned y = 0; y < kHeight; ++y) for (unsigned x = 0; x < kWidth; ++x)
        f[size_t(kFacts[i].y + int(y)) * width + size_t(kFacts[i].x - off + int(x))] = cell[i] == kFlash ? 0xfff8f8f8 : art.cell[i + cell[i] * kCells].pixels[size_t(y) * kWidth + x];
    return f;
}
// MK2's: twelve portraits, its modes outliving it, its medal a part of its own.
void second() {
    std::vector<uint8_t> graphics(0xc00000); for (size_t i = 0; i < graphics.size(); ++i) graphics[i] = gfx(i);
    {
        // A white flash across the whole grid, with no arena painting.
        mk2::BootVideo video; mk2::BoardBootControls board;
        std::vector<uint16_t> slots(65536); slots[(mk2::wide::kMode - 0x01000000) / 16] = mk2select::kChoosing2;
        video.slot_ram = &slots; video.wide_rom = video.look_graphics = &graphics; video.palette_ram[0] = 0x7fff;
        auto& io = board.io; io[1] = 50; io[2] = 250; io[3] = 252; io[5] = 20; io[6] = 274; io[7] = 288; io[8] = 0xe410;
        const auto shown = [&](bool remastered) {
            mk2::Scanout out(remastered);
            for (unsigned y = 20; y <= 274; ++y) { board.vcount = y; out.Line(board, video); }
            return out.fighter_frame().dressing.stage.arena == kArena2;
        };
        mk5stage::gpu_stages = 1u << (kArena2 - 1);
        verify(shown(true) && !shown(false), "MK2: Remastered selection survives arcade scenery");
        mk5stage::gpu_slow = true; verify(!shown(true), "MK2: slow GPU keeps the arcade selection"); mk5stage::gpu_slow = false;
        mk5stage::gpu_stages = 0; verify(!shown(true), "MK2: wait for the selection shader");
    }
    const auto word = [](uint32_t at) { return uint16_t(at * 2654435761u >> 15); };
    std::map<uint32_t, unsigned> ram; const auto held = [&](uint32_t at) { const auto i = ram.find(at); return i == ram.end() ? 0u : i->second; };
    mk2select::Follow follow; const auto read = [&](unsigned mode) { follow.Read(mode, held, word, &graphics); };
    follow.Read(mk2select::kChoosing2, held, word, nullptr); verify(!follow.now, "MK2: no graphics, no screen");
    for (const unsigned mode : {2u, 3u, mk2select::kAfter}) { read(mode); verify(!follow.now, "MK2: another mode is not this screen"); }
    ram[mk2select::kFighter2[0]] = 9; ram[mk2select::kState2[0]] = 3; ram[mk2select::kFighter2[1]] = 0xffff; ram[mk2select::kState2[1]] = 3;
    read(mk2select::kChoosing2); verify(follow.now && follow.now.layout == &kSecond && follow.now.who[0] == 3 && follow.now.state == std::array<int, 2>{1, 0}, "MK2: P1 on the fourth, P2 out");
    ram[mk2select::kFighter2[1]] = 7; ram[mk2select::kState2[1]] = 4; read(mk2select::kChoosing2); verify(follow.now.who[1] == 11 && follow.now.state[1] == 2, "MK2: P2 confirmed the last");
    ram[mk2select::kState2[0]] = 0; read(mk2select::kLeaving2); verify(follow.now.state == std::array<int, 2>{1, 2}, "MK2: leaving, the cursors stay");
    const auto art = follow.now.art; for (unsigned i = 0; i < 24; ++i) verify(art->cell[i].width == 55 && art->cell[i].height == 70 && art->cell[i].pixels.size() == 55 * 70, "MK2: a portrait's size");
    verify(art->cell[3].pixels != art->cell[15].pixels && art->digit[0].width == 8 && art->digit[1].width == 10, "MK2: the confirmed colours, the numbers");
    const auto frame = [&](unsigned width, const std::array<uint8_t, kMost>& cell, unsigned shown) {
        std::vector<uint32_t> f(size_t(width) * 254, 0xff000000); const int off = (534 - int(width)) / 2;
        for (unsigned i = 0; i < shown; ++i) for (unsigned y = 0; y < 70; ++y) for (unsigned x = 0; x < 55; ++x)
            f[size_t(24 + 75 * (i / 4) + y) * width + size_t(150 + 60 * int(i % 4) - off + int(x))] = cell[i] == kFlash ? 0xfff8f8f8 : art->cell[i + 12 * cell[i]].pixels[size_t(y) * 55 + x];
        return f;
    };
    for (const unsigned width : {534u, 400u}) {
        mk2select::Follow f = follow; f.open = false; std::array<uint8_t, kMost> as{}; as[2] = kPicked; as[5] = kFlash;
        verify(!f.See(frame(width, as, 0).data(), width, 254), "MK2: the modes are not enough: the frame shows it");
        verify(f.See(frame(width, as, 12).data(), width, 254) && f.open && f.now.light == 1 && f.now.cell == as, "MK2: each portrait as the frame draws it");
        verify(f.See(frame(width, as, 3).data(), width, 254) && !f.open && f.now.light == 0, "MK2: the first frame without it is black");
        verify(!f.See(frame(width, as, 3).data(), width, 254), "MK2: then the next screen");
        verify(!f.See(frame(width, as, 12).data(), width, 200), "MK2: another picture's size");
    }
    follow.open = true; read(mk2select::kAfter); verify(bool(follow.now), "MK2: the ladder's first frame still shows it"); follow.open = false; read(mk2select::kAfter); verify(!follow.now, "MK2: gone in the ladder");
    Screen s; s.art = art; s.layout = &kSecond; s.light = 1; s.rows.fill(~0u); Maker maker; std::vector<uint8_t> mask(size_t(534) * 254, 0);
    uint8_t letter = 0; for (unsigned v = 1; v < 256 && !letter; ++v) if (mk5look23::ScreenLetter(uint8_t(v))) letter = uint8_t(v);
    mask[size_t(kSecond.band_top[0] + 5) * 534 + kBandLeft + 100] = mask[size_t(kSecond.band_top[0] + kSecond.rows) * 534 + kBandLeft + 100] = letter;   // the second: a cursor's frame, in the letters' palette
    maker.Make(s, mask, 534, 254, {}, [](const mk5presentation::FighterLayer& l) { verify(l.width == 55 && l.height == 70, "MK2: asked for whole"); return std::shared_ptr<const mk5presentation::LargeFighter>(); });
    for (unsigned i = 0; i < s.sheet.size(); ++i) { const auto& p = s.sheet[i]; verify(bool(p) == (i <= 24 || i == kSecond.stone), "MK2: its parts and no other"); if (p) verify(p->pixels.size() == size_t(p->width) * p->height && p->x + p->width <= kSecond.sheet_width && p->y + p->height <= kSecond.sheet_height, "MK2: every part, inside the sheet"); }
    verify(s.sheet[kSecond.stone] == art->stone && s.sheet[kSecond.stone]->x >= s.sheet[24]->width, "MK2: the medal beside the letters");
    const auto lit = [&](unsigned row) { const auto& p = *s.sheet[24]; return p.pixels[size_t(row * 8 + 4) * p.width + 100 * 8 + 4] == 0xffffffffu; }; verify(lit(5) && !lit(kSecond.rows), "MK2: the title's rows alone");
}
// MK3's: fifteen places, one the dragon's; the page before it, cleared, is black; its letters keep their light.
void third() {
    using namespace mk3select;
    std::vector<uint8_t> graphics(0x10000); for (size_t i = 0; i < graphics.size(); ++i) graphics[i] = gfx(i);
    const auto word = [](uint32_t at) -> uint16_t {
        for (unsigned d = 0; d < 2; ++d) if (at >= kDigit[d] && at < kDigit[d] + 112) return uint16_t(at == kDigit[d] ? 8 + 2 * d : at == kDigit[d] + 16 ? 12 : at == kDigit[d] + 64 ? 0x900 : 0);
        if (at >= kGrid && at < kGrid + 0x60 * 15) { const unsigned i = (at - kGrid) / 0x60, k = (at - kGrid) % 0x60; if (k == 0) return uint16_t(0x1000 * i); if (k == 16) return 0xff10; if (k == 0x40) return uint16_t(20 + i); }
        if (at >= 0xff100000 && at < 0xff10f000) { const unsigned i = (at - 0xff100000) >> 12, k = at & 0xfff; if (k == 64) return uint16_t(0x800 * i); if (k == 80 || k == 96) return 0; if (k == 112) return uint16_t(0x2000 * i); if (k == 128) return 0xff20; }
        return uint16_t(at * 2654435761u >> 15);
    };
    std::map<uint32_t, unsigned> ram; const auto held = [&](uint32_t at) { const auto i = ram.find(at); return i == ram.end() ? 0u : i->second; };
    mk3select::Follow follow; const auto read = [&](unsigned mode) { follow.Read(mode, held, word, graphics); };
    {
        auto out = std::make_unique<mk3::Scanout>();
        mk5stage::gpu_stages = 1u << (kArena3 - 1);
        out->ReadSelect(); verify(!out->select_.now, "MK3: Original has no Remastered layers");
        out->look_mode = [] { return kChoosing3; }; out->look_ram = held; out->look_rom = word; out->look_graphics = &graphics;
        out->ReadSelect(); verify(bool(out->select_.now), "MK3: Remastered selection survives arcade scenery");
        mk5stage::gpu_slow = true; out->ReadSelect(); verify(!out->select_.now, "MK3: slow GPU keeps the arcade selection"); mk5stage::gpu_slow = false;
        mk5stage::gpu_stages = 0; out->ReadSelect(); verify(!out->select_.now, "MK3: wait for the selection shader");
    }
    for (const unsigned mode : {2u, 9u, 13u}) { read(mode); verify(!follow.now, "MK3: another mode is not this screen"); }
    ram[kFighter3[0]] = 23; ram[kState3[0]] = 3; ram[kFighter3[1]] = 99; ram[kState3[1]] = 3;
    read(kChoosing3); verify(follow.now && follow.now.layout == &kThird && follow.now.who[0] == 3 && follow.now.state == std::array<int, 2>{1, 0}, "MK3: P1 on the fourth, P2 out");
    ram[kFighter3[1]] = 34; ram[kState3[1]] = 4; read(kChoosing3); verify(follow.now.who[1] == 14 && follow.now.state[1] == 2, "MK3: P2 confirmed the last");
    follow.open = true; ram[kState3[0]] = 0; read(13); verify(follow.now.state == std::array<int, 2>{1, 2}, "MK3: leaving, the cursors stay");
    follow.open = false; read(13); verify(!follow.now, "MK3: gone after it"); read(kChoosing3);
    const auto art = follow.art; for (unsigned i = 0; i < 30; ++i) verify(art->cell[i].width == 48 && art->cell[i].height == 59 && art->cell[i].pixels.size() == 48 * 59, "MK3: a portrait's size");
    verify(art->cell[3].pixels != art->cell[18].pixels && art->cell[kDragon].pixels == art->cell[15 + kDragon].pixels && art->digit[0].width == 8 && art->digit[1].width == 10, "MK3: the confirmed colours but the dragon's, the numbers");
    const auto frame = [&](unsigned width, const std::array<uint8_t, kMost>& cell, unsigned shown) {
        std::vector<uint32_t> f(size_t(width) * 254, 0xff000000); const int off = (534 - int(width)) / 2;
        for (unsigned i = 0; i < shown; ++i) for (unsigned y = 0; y < 59; ++y) for (unsigned x = 0; x < 48; ++x)
            f[size_t(kTops[i / 5] + int(y)) * width + size_t(kLeft + kAcross * int(i % 5) - off + int(x))] = cell[i] == kFlash ? 0xfff8f8f8 : art->cell[i + 15 * cell[i]].pixels[size_t(y) * 48 + x];
        return f;
    };
    for (const unsigned width : {534u, 400u}) {
        mk3select::Follow f = follow; f.open = false; std::array<uint8_t, kMost> as{}; as[2] = kPicked; as[5] = kFlash; as[14] = kPicked;
        std::vector<uint32_t> page(size_t(width) * 254); for (size_t i = 0; i < page.size(); ++i) page[i] = 0xff202020u + uint32_t(i % 7);
        verify(!f.See(page.data(), width, 254), "MK3: the page before it is the game's");
        for (unsigned y = 127; y < 254; ++y) std::fill_n(page.begin() + ptrdiff_t(y * width), (width - 400) / 2 + 56, 0xff000000u);
        verify(f.See(page.data(), width, 254) && !f.open && f.now.light == 0, "MK3: half cleared, black");
        std::fill(page.begin(), page.end(), 0xff0038f8u); verify(f.See(page.data(), width, 254) && f.now.light == 0, "MK3: cleared to a colour, black");
        verify(!f.See(frame(width, as, 0).data(), width, 254), "MK3: a black page is black already");
        verify(f.See(frame(width, as, 15).data(), width, 254) && f.open && f.now.light == 1 && f.now.cell == as, "MK3: each portrait as the frame draws it");
        verify(f.See(frame(width, as, 3).data(), width, 254) && !f.open && f.now.light == 0, "MK3: the first frame without it is black");
        verify(!f.See(frame(width, as, 3).data(), width, 254), "MK3: then the next screen");
        verify(!f.See(frame(width, as, 15).data(), width, 200), "MK3: another picture's size");
    }
    Screen s; s.art = art; s.layout = &kThird; s.rows.fill(~0u); Maker maker; std::vector<uint8_t> mask(size_t(534) * 254, 0); std::vector<uint32_t> shown(mask.size(), 0xffffffffu);
    uint8_t letter = 0; for (unsigned v = 1; v < 256 && !letter; ++v) if (mk5look23::ScreenLetter(uint8_t(v))) letter = uint8_t(v);
    for (unsigned y = 4; y < 9; ++y) for (unsigned x = 100; x < 120; ++x) { const size_t at = size_t(kThird.band_top[0] + y) * 534 + kBandLeft + x; mask[at] = letter; shown[at] = x < 110 ? 0xffc0c0c0u : 0xff404040u; }
    maker.Make(s, mask, 534, 254, shown, [](const mk5presentation::FighterLayer& l) { verify(l.width == 48 && l.height == 59, "MK3: asked for whole"); return std::shared_ptr<const mk5presentation::LargeFighter>(); });
    for (unsigned i = 0; i < s.sheet.size(); ++i) { const auto& p = s.sheet[i]; verify(bool(p) == (i <= 30), "MK3: thirty portraits and the letters"); if (p) verify(p->pixels.size() == size_t(p->width) * p->height && p->x + p->width <= kThird.sheet_width && p->y + p->height <= kThird.sheet_height, "MK3: every part inside the sheet"); }
    const auto lit = [&](unsigned x) { const auto& p = *s.sheet[30]; return p.pixels[size_t(6 * 8 + 4) * p.width + x * 8 + 4] & 255; }; verify(lit(105) == 0xc0 && lit(115) == 0x40 && lit(130) == 0, "MK3: the letters by their light");
}
}  // namespace

int main() try {
    second(); third();
    {
        using namespace mk5secret;
        for(const auto source:{0x15df130u,0x15e8de4u,0x15efae0u}){
            verify(skull(source,0,0) && !skull(0x15df688,0,0),"skull parts only, not the removed mask");
            for(unsigned pen:{34u,35u,36u,39u,47u,60u})
                verify(bone(pen)<20 || bone(pen)==63,"bone shade never reads a costume colour");
        }
        verify(skull(0x15e027c,28,0) && !skull(0x15e027c,45,4),"jaw above the collar");
        verify(skull(0x15e93fc,21,0) && skull(0x15e93fc,27,7) &&
               !skull(0x15e93fc,20,4) && !skull(0x15e93fc,21,8),"jaw alongside the shoulder");
        verify(skull(0x15f03aa,14,4) && skull(0x15f03aa,16,10) &&
               !skull(0x15f03aa,12,11) && !skull(0x15f03aa,14,12),"nape ends before the shoulder");
        verify(bareArm(0x15d7fea,7,8) && bareArm(0x15d7fea,43,25) &&
               !bareArm(0x15d7fea,16,25),"unmasking: preserve trim between the arms");
        verify(bareArm(0x15e027c,8,25) && bareArm(0x15e027c,53,24) &&
               !bareArm(0x15e027c,18,25),"upright: separate both arms from the vest");
        verify(bareArm(0x15e9b5e,12,7) && !bareArm(0x15e9b5e,13,0) &&
               bareArm(0x15f1334,25,18) && !bareArm(0x15f1334,28,43) &&
               !bareArm(0x15df688,0,0),"fire: protect arm highlights without changing trim or mask");
        for(unsigned pen=0;pen<64;++pen)
            verify(pen<34 || pen==63 ? skinShade(pen)==pen : skinShade(pen)>=20 && skinShade(pen)<34,
                   "bare arms retain skin and white, never costume shades");
        verify(fabric(32,1,1,3,3,[](int,int){return 56u;})==56,"isolated warm fleck in costume");
        verify(fabric(32,1,1,3,3,[](int x,int){return x?32u:56u;})==32,"keep skin at sleeve");
        verify(fabric(33,0,0,1,1,[](int,int){throw std::runtime_error("out of sprite");return 0u;})==33,"clip to component");
        for(unsigned human:{0u,1u})for(auto pick:{Green,Red}){
            Session ladder;
            ladder.unlocked=3;ladder.side[human].picked=pick;
            const auto cpu=1-human;
            std::vector<uint16_t> ram(0x5200);
            const auto slot=[&](unsigned a)->uint16_t&{return ram.at((a-0x01000000)/16);};
            slot(State[human])=1;slot(Fighter[human])=slot(Fighter[cpu])=Base;
            slot(0x01051190)=2;slot(0x01051a10)=8;
            verify(ladder.contestant(0,ram)==pick && ladder.contestant(1,ram)==pick,"both mirror bars have the same name");
            std::array<uint32_t,16> regs{};regs[13]=0x01000000;
            std::vector<uint8_t> rom(1<<20);
            const auto read=[&](unsigned a){return ladder.data(0,a,32,0,regs,ram,rom,0);};
            ram[2]=1+human;const auto base=read(0xffc83a20);
            ram[2]=1+cpu;const auto other=read(0xffc83a20);
            verify(base==(pick==Green?GreenPalette:RedPalette) && other==(pick==Green?RedPalette:GreenPalette),"mirror has a separate palette");
            const auto i=(base+63*16-0xff800000u)/8;
            const unsigned colour=pick==Green?0x03e0:0x7c00;
            rom[i]=uint8_t(colour);rom[i+1]=uint8_t(colour>>8);
            verify(read(other+63*16)==(0x7fff0000u|(pick==Green?22u<<5:22u<<10)),"dark mirror cloth, neutral highlight");
            slot(State[cpu])=1;
            verify(!ladder.contestant(cpu,ram),"a challenger keeps the chosen identity");
            slot(State[cpu])=0;slot(0x01051a10)=9;
            verify(!ladder.contestant(cpu,ram),"no mirror during endurance");
            ladder.credits();
            verify(!ladder.active() && !ladder.visible(human) && ladder.unlocked==3,"credits use the original cast without relocking");
        }
        Session game;
        const auto tick=[&](unsigned a,unsigned b){
            return game.poll(shared(a,b,~0u,false),[&](uint32_t at){
                if(at==0x01051190)return 4u;
                if(at==State[0] || at==State[1])return 3u;
                return Base;
            });
        };
        game.input(0,4,3,2,key(Left));
        verify(game.delta(0,2,1)==2,"the left corner requests the ninja preview");
        tick(0,key(Right));tick(0,0);
        Screen view;view.state={1,1};Secrets(view,game);
        verify(view.who[0]==8 && view.who[1]==9 && view.cell[8]==kLocked && view.cell[9]==kLocked,"two locked corners");
        verify(view.hide[0] && view.hide[1],"locked slots have no actor");
        for(unsigned i=0;i<std::size(red);++i){
            unsigned a=i<std::size(green)?key(green[i]):0,b=key(red[i]);
            for(int j=0;j<3;++j)verify(tick(a,b)==~0u,"code buttons never reach the cabinet");
            tick(0,0);
            verify(game.open(Green)==(i>=6) && game.open(Red)==(i==8),"held inputs count once, separately");
        }
        verify(tick(key(HighPunch),key(LowKick))==shared(key(HighPunch),key(LowKick),~0u,false),"confirm after release");
        verify(game.silent(Fighter[0]) && game.silent(Fighter[1]),"no base voice on either side");
        verify(game.breaking[0]>game.breaking[1] && game.breaking[1]>0,"each reveal starts on the last input");
        for(unsigned i=0;i<27;++i)tick(0,0);
        verify(!game.breaking[0] && !game.breaking[1],"neither reveal loops");
        for(unsigned p=0;p<2;++p)game.input(p,4,4,Base,0);
        view.state={2,2};Secrets(view,game);
        verify(view.cell[8]==kPicked && view.cell[9]==kPicked && game.visible(0)==Green && game.visible(1)==Red,"independent choices");
        {
            std::vector<uint16_t> ram(0x5200);
            auto& mode=ram[(0x1051190-0x1000000)/16];
            mode=9;
            std::vector<uint8_t> rom(1<<20);
            const auto put=[&](uint32_t address,unsigned c){
                const auto i=(address-0xff800000u)/8;
                rom.at(i)=uint8_t(c);rom.at(i+1)=uint8_t(c>>8);
            };
            constexpr unsigned gold=0x7e83,neutral=0x4210;
            put(0xffea50e0,gold);put(0xffea50f0,neutral);
            put(0xffea54f0,neutral);
            const auto read=[&](unsigned player,uint32_t address,unsigned width=32){
                return game.data(0xffc83250,address,width,0xffea50d0,{},ram,rom,player);
            };
            const auto left=read(0,0xfff9cf00),right=read(1,0xfff9cf00);
            verify(left!=right && left!=0xffea50d0 && right!=0xffea50d0,"challenge palettes are per contestant");
            verify(read(0,left+16)==(neutral<<16|0x0fe3) && read(1,right+16)==(neutral<<16|0x7c63),"challenge fabric and shared trim");
            verify(read(1,right+16,16)==0x7c63 && read(0,left+32,16)==neutral,"single challenge colour reads");
            verify(read(0,0xfff9ce80)==0xffea50d0 && read(1,0xfff9cf80)==0xffea50d0,"other sheets are untouched");
            mode=2;
            verify(read(0,0xfff9cf00)==0xffea50d0,"only during the challenge");
            mode=9;
            std::swap(game.side[0],game.side[1]);
            verify(read(0,0xfff9cf00)==right && read(1,0xfff9cf00)==left,"costumes follow players when reversed");
            std::swap(game.side[0],game.side[1]);
            game.input(0,1,0,Base,0);
            verify(read(0,0xfff9cf00)==0xffea50d0 && read(1,0xfff9cf00)==right,"a regular costume can share the challenge");
        }
        verify(game.visible(0)==Normal && game.unlocked==3 && Session{}.unlocked==0,"only the session retains unlocks");
        // Every entry, every single wrong button, both controllers. No clock-based shortcut.
        for(unsigned p=0;p<2;++p)for(unsigned from:{0u,2u,4u,6u}){
            const bool left=from<4;
            const auto choice=left?Green:Red;
            const Action enter=from==2?Left:from==4?Right:Down;
            const auto* code=left?green:red;
            const unsigned length=left?std::size(green):std::size(red);
            for(unsigned wrong=0;wrong<=length;++wrong)for(unsigned button=0;button<Count;++button){
                Session trial;
                auto press=[&](uint32_t value){
                    const auto result=trial.input(p,4,3,Base,value);
                    trial.input(p,4,3,Base,0);
                    return result;
                };
                trial.input(p,4,3,from,key(enter));
                verify(trial.side[p].cursor==choice,"enter corner from either neighbour");
                press(0);
                for(unsigned i=0;i<length;++i)press(key(i==wrong?Action(button):code[i]));
                const bool right=wrong==length || code[wrong]==button;
                verify(trial.unlocked==(right?unsigned(choice):0),"a mistyped code must stay locked");
                if(right){
                    verify(press(key(LowKick))==key(LowKick),"unlock leaves a separate confirm");
                    trial.input(p,4,4,Base,0);trial.input(p,2,1,Base,0);
                    verify(trial.visible(p)==choice && trial.visible(1-p)==Normal,"choice stays on its own side");
                    trial.input(p,4,3,from,0);
                    verify(!trial.visible(p) && trial.open(choice),"reselect drops the pick only");
                    trial.input(1-p,4,3,from,key(enter));
                    trial.input(1-p,4,3,Base,0);
                    verify(trial.visible(1-p)==choice,"other player can use session unlock");
                }
            }
            Session leaving;
            leaving.input(p,4,3,from,key(enter));leaving.input(p,4,3,Base,0);
            leaving.input(p,4,3,Base,key(code[0]));leaving.input(p,4,3,Base,0);
            leaving.input(p,4,3,Base,key(left?Right:Left));
            verify(!leaving.side[p].cursor && !leaving.side[p].progress,"leave mid-code");
            const unsigned neighbour=left?2:4;
            Screen moving;moving.state[p]=1;moving.who[p]=Base;Secrets(moving,leaving);
            verify(moving.who[p]==int(neighbour) && moving.hide[p]==left,"no jump to the base slot on exit");
            for(unsigned i=0;i<6;++i)leaving.input(p,4,3,neighbour,0);
            moving.who[p]=int(neighbour);Secrets(moving,leaving);
            verify(!moving.hide[p] && !leaving.silent(Fighter[p]),"ordinary actor and voice return");
            for(unsigned id=0;id<7;++id)for(unsigned button=0;button<Count;++button){
                if((id==0 || id==6) && button==Down)continue;
                if((id==2 && button==Left) || (id==4 && button==Right))continue;
                Session ordinary;
                verify(ordinary.input(p,4,3,id,key(Action(button)))==key(Action(button)),"ordinary choices pass through");
                verify(!ordinary.side[p].cursor && !ordinary.unlocked,"no accidental choice");
            }
        }
        Session timeout;
        timeout.input(1,4,3,Base,key(Right));
        timeout.input(1,13,1,Base,0);
        verify(!timeout.side[1].cursor && !timeout.visible(1),"timeout never grants a locked character");
        timeout.unlocked=Red;
        timeout.input(1,4,3,Base,key(Right));
        timeout.input(1,13,1,Base,0);
        verify(timeout.visible(1)==Red,"timeout keeps an unlocked choice through the fade");
        Session miss;
        miss.input(0,4,3,Base,key(Right));
        for(unsigned i=0;i<24;++i)miss.input(0,4,3,Base,key(Up));
        verify(!miss.side[0].cursor && miss.side[0].target==6,"a held up leaves the red corner");
    }
    // Follow
    std::map<uint32_t, unsigned> ram; unsigned dim = 1, stone = 128;
    const auto word = [&](uint32_t at) { const auto i = ram.find(at); return i == ram.end() ? 0u : i->second; };
    const auto pointer = [&](unsigned slot) { return slot == stone ? kStone : 0u; };
    const auto pen = [&](unsigned at) { verify(at >= 5 * 256 && at < 5 * 256 + 64, "the stone's own pens"); const unsigned c = rom(kStone + 16 + 16 * (at - 5 * 256)); return dim ? c : 0u; };
    Follow follow; const auto read = [&](unsigned mode) { follow.Read(mode, word, pointer, rom, pen, gfx); };
    read(kLeaving); verify(!follow.now, "the fade of another screen is not this one");
    stone = 5; for (const unsigned mode : {7u, 11u, kLeaving}) { read(mode); verify(!follow.now, "its palette on another screen is not this one"); }
    stone = 128;
    read(kChoosing); verify(!follow.now, "mode 4 before its palette is in use still shows the screen before");
    stone = 5; ram[kFighter[0]] = 3; ram[kState[0]] = 3; ram[kFighter[1]] = 0xffff; ram[kState[1]] = 3;
    read(kChoosing); verify(follow.now && follow.now.who[0] == 3 && follow.now.state == std::array<int, 2>{1, 0}, "P1 choosing, P2 out");
    ram[kFighter[1]] = 6; ram[kState[1]] = 4;
    read(kChoosing); verify(follow.now && follow.now.who[1] == 6 && follow.now.state[1] == 2, "P2 confirmed");
    read(kLeaving); verify(follow.now && follow.now.light == 1 && follow.now.who[0] == 3, "the fade keeps the cursors");
    dim = 0; read(kLeaving); verify(follow.now.light == 0, "black at its end");
    stone = 128; dim = 1; read(kLeaving); verify(follow.now && follow.now.light == 0, "its palette given back, the fade's last frames stay dark");
    read(7); verify(!follow.now && !follow.open, "gone in the fight");
    // A continue, a challenger, a coin after game over: again, whatever the fight left in memory and in whichever slot (22/12/2026).
    read(kChoosing); verify(!follow.now, "again mode 4, still the screen before");
    stone = 5; ram[kFighter[0]] = 0xffff; ram[kState[0]] = 1; ram[kFighter[1]] = 5; ram[kState[1]] = 3;
    read(kChoosing); verify(follow.now && follow.now.light == 1 && follow.now.who[1] == 5 && follow.now.state == std::array<int, 2>{0, 1}, "the second choice, P2 alone");
    read(7); verify(!follow.now, "gone again");
    const auto art = follow.art; verify(art->digit[0].width == 8 && art->digit[1].height == 12, "the numbers' sizes");

    // See, in the wide frame and in the arcade's
    for (const unsigned width : {534u, 400u}) {
        Screen s; s.art = art; std::array<uint8_t, kMost> as{kPlain, kPicked, kFlash, kPlain, kPicked, kPlain, kFlash}; auto f = frame(*art, width, as);
        See(s, f.data(), width, 254, false); verify(s.cell == as, "each portrait as the frame draws it"); verify(s.rows[0] == ~0u && s.rows[7] == ~0u >> 2, "every row in");
        std::fill(f.begin() + ptrdiff_t(100 * width), f.end(), 0xff000000u); s.cell.fill(kPlain);
        See(s, f.data(), width, 254, false); verify(s.rows[3] == 0xfu && s.rows[4] == 0, "the strips still to come are dark"); verify(s.cell[2] == kPlain && s.cell[1] == kPicked, "a portrait not in keeps what it had");
        See(s, f.data(), width, 254, true); verify(s.rows[7] == ~0u, "leaving, every row stays");
    }

    // The sheet
    Screen s; s.art = art; s.rows.fill(~0u); Maker maker; std::vector<uint8_t> mask(size_t(534) * 254, 0); bool ready = false; unsigned asked = 0;
    const auto find = [&](const mk5presentation::FighterLayer& l) {
        ++asked; std::shared_ptr<mk5presentation::LargeFighter> p; verify(l.smooth && l.width == kWidth && l.height == kHeight, "asked for as a fighter's layer");
        if (ready && l.pixels == art->cell[4].pixels) { p = std::make_shared<mk5presentation::LargeFighter>(); p->width = (kWidth + 4) * 8; p->height = (kHeight + 4) * 8; p->pixels.assign(size_t(p->width) * p->height, 0x80402010u); }
        return std::shared_ptr<const mk5presentation::LargeFighter>(p);
    };
    maker.Make(s, mask, 534, 254, {}, find); const auto first = s.sheet;
    for (unsigned i = 0; i < first.size(); ++i) {
        if (i == kCells + kMedal || i > 2 * kCells) { verify(!first[i], "one medal, no part past the letters"); continue; }
        const auto& p = *first[i]; verify(p.pixels.size() == size_t(p.width) * p.height && p.x + p.width <= kFirst.sheet_width && p.y + p.height <= kFirst.sheet_height, "a part inside the sheet");
    }
    Picture flat{4, 4, std::vector<uint32_t>(16, 0xff336699)}; const auto wide = Larger(flat); verify(wide.size() == 32 * 32 && std::all_of(wide.begin(), wide.end(), [](uint32_t c) { return c == 0xff336699; }), "a flat picture stays flat");
    maker.Make(s, mask, 534, 254, {}, find); verify(s.sheet == first, "nothing new, nothing uploaded");
    ready = true; maker.Make(s, mask, 534, 254, {}, find); verify(s.sheet[4] != first[4] && s.sheet[3] == first[3], "the Hi-Res picture takes its portrait's place alone");
    verify(s.sheet[4]->pixels[0] == 0xff7f3f1fu, "whole: its coverage divided out");
    asked = 0; maker.Make(s, mask, 534, 254, {}, find); verify(asked == 2 * kCells - 2, "a portrait with its picture is asked for no more");
    uint8_t letter = 0; for (unsigned v = 1; v < 256 && !letter; ++v) if (mk5look23::ScreenLetter(uint8_t(v))) letter = uint8_t(v);
    mask[size_t(kFirst.band_top[0] + 5) * 534 + kBandLeft + 100] = letter; const auto before = s.sheet; maker.Make(s, mask, 534, 254, {}, find);
    const auto lit = [&] { const auto& p = *s.sheet[2 * kCells]; return p.pixels[size_t(5 * 8 + 4) * p.width + 100 * 8 + 4] == 0xffffffffu; };
    verify(s.sheet[2 * kCells] != before[2 * kCells] && lit(), "a letter of the title, at 8x");
    s.light = .5f; std::fill(mask.begin(), mask.end(), uint8_t(0)); maker.Make(s, mask, 534, 254, {}, find); verify(lit(), "the fade keeps its letters");
    Screen narrow; narrow.art = art; narrow.rows.fill(~0u); std::vector<uint8_t> small(size_t(400) * 254, 0); small[size_t(kFirst.band_top[0] + 5) * 400 + 100] = letter;
    s = narrow; maker.Make(s, small, 400, 254, {}, find); verify(lit(), "4:3: the same column of the sheet");

    // Both shader and software paths use the same two secret cells.
    {
        Screen corners;corners.art=art;corners.rows.fill(~0u);corners.who={8,9};corners.state={1,1};
        for(unsigned w:{400u,534u}){
            std::vector<uint32_t> pixels(size_t(w)*254);
            corners.cell[8]=corners.cell[9]=kLocked;Fallback(corners,w,pixels);
            const auto locked=pixels;
            corners.cell[8]=corners.cell[9]=kPlain;Fallback(corners,w,pixels);
            verify(locked!=pixels && pixels[w/2-112+127*w]==0x30ff54 && pixels[w/2+68+127*w]==0xff3828,"fallback draws both corners and selectors");
            auto cracked=corners;cracked.breaking={7,12};
            auto shards=pixels;Fallback(cracked,w,shards);
            verify(shards!=pixels && shards!=locked,"the relief breaks before revealing both portraits");
            float constants[20]{};Constants(constants,cracked,0,w);
            verify(!std::memcmp(constants+10,cracked.breaking.data(),8),"both reveal clocks reach the shader");
            mk5presentation::FighterFrame poses;poses.dressing.stage.select=corners;poses.layers.resize(2);
            poses.opaque_order.assign(size_t(w)*254,UINT64_MAX);
            for(unsigned p=0;p<2;++p){
                auto& l=poses.layers[p];l.x=int(w/2)+(p?150:-150);l.y=180;l.width=l.height=1;
                l.pixels={0xff000000u|art->cloth[0].yellow};
            }
            auto hidden=poses;
            auto mask=corners;mask.cell[8]=mask.cell[9]=kLocked;
            Pose(hidden,w,mask);
            verify(!hidden.layers[0].pixels[0] && !hidden.layers[1].pixels[0],"both locked actors are transparent");
            Pose(poses,w,corners);Lift(poses,w);
            for(unsigned p=0;p<2;++p){
                const auto& l=poses.layers[p];
                verify(l.pixels[0]==(0xff000000u|(p?art->cloth[0].red:art->cloth[0].green)),"the standing fighter uses its palette");
                verify(w==400 || !poses.opaque_order[size_t(l.y)*w+l.x],"wide preview is not clipped at the old screen edge");
            }
        }
    }
    // Lift
    mk5presentation::FighterFrame fighters; fighters.layers.resize(1); fighters.layers[0].y = 100; fighters.opaque_order.assign(size_t(10) * 20, 0); fighters.opaque_order[10 * kLift + 3] = 7;
    Lift(fighters, 10); verify(fighters.layers[0].y == 96 && fighters.opaque_order.size() == 200 && fighters.opaque_order[3] == 7 && fighters.opaque_order[199] == 0, "the fighters and their order, four rows up");
    {   // the other screens (mk5_screens.hpp): the noise is numpy's default_rng(47).random(), the sheets'; each game's atlas; what is followed
        mk5screens::Random random(47); for (const double want : {.741801995, .753668817, .465180538}) verify(std::abs(random.Next() - want) < 1e-8, "the sheets' noise");
        for (const unsigned arena : {mk5screens::kArena2, mk5screens::kArena3}) { auto a = mk5screens::Build(arena); verify(a.width == 4096 && a.height <= 4096 && a.pixels.size() == size_t(a.width) * a.height, "the atlas is whole"); if (arena == mk5screens::kArena2) { mk5screens::Shape s; s.dark.back() = 1; a.Put(s); } }
        mk5screens::Follow f; std::vector<uint32_t> page(400 * 254, 0xff000000u); f.Read(mk5screens::kPresents, 300); verify(!f.See(page, 5) && f.light == 256, "its palettes come before its page");
        std::fill_n(page.begin(), 1000, 0xffffffffu); verify(f.See(page, 7) && f.See(page, 9) && f.since == 7, "its page: it starts here");
        f.Read(mk5screens::kPresents, 20); std::fill(page.begin(), page.end(), 0xff000000u); verify(f.See(page, 11) && f.since == 7, "faded out, it is still there");
        f.Read(mk5screens::kSound, 256); verify(!f.See(page, 12), "another screen waits for its page"); f.Read(mk5screens::kNone, 256); verify(!f.See(page, 13), "no screen");
        page.assign(page.size(), 0xff0000ffu); f.Read(mk5screens::kSound, 256); verify(f.See(page, 14), "the plate's page"); f.Read(mk5screens::kKontinues, 256); verify(f.See(page, 15) && f.screen == mk5screens::kSound, "its palettes go before its page: it stays");
        page[0] = 0xffffffffu; verify(!f.See(page, 16), "a whole page is not the letters' screen, though its palette is there");
        std::fill(page.begin() + 600, page.end(), 0xff000000u); verify(f.See(page, 17) && f.screen == mk5screens::kKontinues && f.since == 17, "the letters' screen");
        verify(f.See(page, 9) && f.since == 9, "a state from before");
    }
    std::cout << "select screen: ok\n"; return 0;
} catch (const std::exception& e) { std::cerr << "select screen: " << e.what() << '\n'; return 1; }
