// The three games' emissives (mk5_look23.hpp): a frame's arena by its key palette, its rules by palette and index (a pen outside the
// indices stays plain); no key, no arena; the projectiles, whatever the arena.
#include "mk5_look23.hpp"
#include "mk5_finish.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const std::string& m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const std::string& m) { need(c, m); ++checks; }
void negative(bool c, const std::string& m) { need(c, m); ++negatives; }
}  // namespace

int main() {
    using namespace mk5look23;
    try {
        // Real palette identities, arbitrary colours. The same colour next door on a
        // portrait or a code symbol is not part of the frame, even during a fade.
        const auto table=[](unsigned i){return i==3?0xffaeeda0u:i==25?0xffac63f0u:0u;};
        const auto duel=[](unsigned i){return i==3?0xffcc2180u:i==2?0xffcc25a0u:0u;};
        const auto climb=mk5finish::Read2(7,table),vs=mk5finish::Read3(9,duel);
        negative(!mk5finish::Read2(7,[](unsigned i){return i==3?0xffaeeda0u:0u;}).active,"no mountain in a fight");
        negative(!mk5finish::Read3(4,duel).active,"select retains its own artwork");
        negative(!mk5finish::Read3(3,duel).active,"no duel colours left on a continue");
        const auto booked=[](unsigned i){return i==1?0xffcd4980u:i==2?0xffcd4870u:0u;};
        const uint32_t top[]={0x0201,0x0103};
        check(mk5finish::Read3(1,booked,top,1).active,"an unused HUD bank leaves the prologue visible");
        negative(!mk5finish::Read3(1,booked,top,2).active,"no caption in the demo fight");
        const auto epilogue=[](unsigned i){return i==1?0xfff9c630u:i==2?0xffcd4870u:i==3?0xffc53e00u:0u;};
        const uint32_t skyline[]={0x0301,0x0102};
        const auto menu=mk5finish::Read3(12,epilogue,skyline,2);
        check(menu.active && menu.Of(0x0102,42)==mk5finish::Keep && menu.Of(0x0301,180)==mk5finish::Basalt &&
              menu.Of(0x0202,180)==mk5finish::Ink,"the endings menu shows the campaign epilogue");
        negative(!mk5finish::Read3(12,epilogue,skyline,1).active && !mk5finish::Read3(12,epilogue,skyline+1,1).active,
                 "booked palettes alone never recolour service screens");
        const auto picture=[](unsigned i){return i==3?0xffc53470u:0u;};
        const auto shown=mk5finish::Read3(12,picture,skyline,1);
        check(shown.active && shown.mode==11 && shown.walled(),"the endings menu shows an ending's picture as in the campaign");
        negative(!mk5finish::Read3(12,picture,skyline+1,1).active,"a wall only booked leaves the service screens alone");
        check(mk5finish::Read2(1,[](unsigned i){return i==1?0xffaf3130u:i==25?0xffaca7e0u:0u;}).active,
              "the HUD bank stays booked on biographies");
        const auto portrait=mk5finish::Read2(1,[](unsigned i){return i==2?0x05966f70u:i==25?0xffaca7e0u:0u;});
        std::array<uint32_t,6> wall;
        wall.fill(0x505060);
        portrait.Row(6,80,[](unsigned x,int dy=0){return x==2 || (x==5 && dy==-1)?0x0201:0x1901;},
                     wall.data(),nullptr,[](unsigned){return false;});
        check(wall[2]==0x505060 && wall[1]>wall[0] && wall[3]>wall[4] && wall[5]>wall[4],
              "silver on the wall on both axes, never on the portrait");
        const auto closing=mk5finish::Read2(11,[](unsigned i){return i?0u:0xffafe5a0u;});
        std::array<uint32_t,4> caption{0xffffff,0,0xff,0xffff00};
        closing.Row(4,120,[](unsigned i,int=0){return i==3?12:1;},caption.data(),nullptr,[](unsigned){return false;});
        check(closing.active && (caption[0]&255)>(caption[0]>>16) && !caption[1] && caption[2]>255 && caption[3]!=0xffff00,
              "ending: cool white, black fade, blue bevel and gold");
        for(bool amber:{false,true}){
            auto page=mk5finish::Read3(11,[](unsigned i){return i==2?0xffcd4870u:0u;});
            std::vector<uint32_t> pens(400*254,0x2301);
            const auto colour=[&](uint32_t pen){return pen==0x2301?0x403850u:amber?0xe84010u:0x1040e8u;};
            for(int y=16;y<152;++y)std::fill_n(&pens[400*y+60],280,0x0101);
            auto broken=page;
            page.Picture(400,254,pens.data(),colour);
            auto line=[&](unsigned x,int=0){return pens[400*70+x];};
            std::array<uint32_t,400> row;
            for(unsigned i=0;i<400;++i)row[i]=colour(line(i));
            page.Row(400,70,line,row.data(),nullptr,[](unsigned){return false;});
            check(row[60]==colour(line(60)) && row[59]!=row[50] && ((row[59]>>16)>(row[59]&255))==amber,
                  "ending: reflect the photo on the rim alone");
            pens[400*30+59]=0x0101;
            broken.Picture(400,254,pens.data(),colour);
            negative(!broken.right,"no invented border when a picture is incomplete");
        }
        {
            // The ending reuses the biography wall. Its recess is six pixels
            // left of centre and can contain more than one palette.
            auto page=mk5finish::Read3(11,[](unsigned i){return i==3?0xffc53ab0u:0u;});
            std::vector<uint32_t> pens(400*254,0x0301);
            for(int y=15;y<143;++y)std::fill_n(&pens[400*y+69],250,y<80?0x0101:0x0201);
            check(page.slot[3]==mk5finish::Bio,"ending: recognise the shared wall");
            page.Picture(400,254,pens.data(),[](uint32_t p){return p==0x0301?0x403850u:0x206090u;});
            check(page.left==69 && page.right==319 && page.top==15 && page.bottom==143 &&
                  page.slot[3]==mk5finish::Graphite && page.warmth<0,"ending: keep the off-centre frame");
        }
        {   // MK2's ending: the page's black over the wall's first rows and MK3's short last ones take the row's own stone.
            constexpr int W=400,H=254;
            const auto stone=mk5finish::Read2(11,[](unsigned i){return i==3?0xffaca7e0u:0u;});
            const auto at=[](int x,int y){return size_t(y)*W+size_t(x);};
            std::vector<uint16_t> pens(size_t(W)*H,0x0301);std::vector<uint32_t> row(size_t(W)*H,0x506070);
            const auto hole=[&](int x,int y){pens[at(x,y)]=0;row[at(x,y)]=0;};
            for(int y=0;y<8;++y)for(int x=340;x<382;++x)hole(x,y);
            for(int y=200;y<H;++y)for(int x=389;x<W;++x)hole(x,y);
            for(int y=100;y<120;++y)for(int x=150;x<200;++x)hole(x,y);   // a picture not drawn yet
            check(stone.walled() && !climb.walled(),"wall: only a page of stone");
            const auto shown=row;bool own=true;
            mk5finish::Patch(W,H,[&](int x,int y){return stone.Kind(pens[at(x,y)],shown[at(x,y)]);},
                             [&](int x,int y,int from){own&=pens[at(from,y)]==0x0301;row[at(x,y)]=row[at(from,y)];});
            size_t black=0;for(const uint32_t c:row)black+=!c;
            check(own && black==1000,"wall: its stone fills the notches at the edges and no black inside");
        }
        for(const auto& f:{climb,vs}){
            check(f.active,"tablets: frame found");
            std::array<uint32_t,400> row,back;
            row.fill(0xff807060);back.fill(0x40807060);row[4]=0xff000000;back[2]=0x40202020;
            f.Row(400,33,[](unsigned x,int=0){return uint16_t(x==1?0x0201:0x0301);},row.data(),back.data(),[](unsigned x){return x!=2;});
            check(row[0]!=0xff807060 && (row[0]&0xffffff)==(back[0]&0xffffff) && (back[0]>>24)==0x40,"tablets: finish follows the matching layer");
            check(row[1]==0xff807060 && back[2]==0x40202020 && row[4]==0xff000000,"tablets: unrelated layer, symbol and black preserved");
        }
        // A frame: slot 0 the clear, slot 2 the Bridge's sky (its key and a palette of its rules).
        const uint32_t sky = kEmitKeys3[2].palette;
        const auto read = [](uint32_t clear, uint32_t slot2) { return Read(kEmitKeys3, kEmitRules3, [=](unsigned s) { return s == 0 ? clear : s == 2 ? slot2 : 0u; }); };
        const auto none = read(kClear3, 0), g = read(kClear3, sky);
        negative(!none && none.Of(0x0214) == kPlain, "no key, no arena");
        check(g.look == Look::sunset && g.Of(0x0214) == kEmit, "the Bridge's sky glows");
        negative(g.Of(0x0201) == kPlain && g.Of(0x003f) == kPlain && g.Of(0x8214) == kPlain, "its other pens stay");
        negative(!read(kClear2, kEmitKeys2[0].palette), "an MK2 key opens no MK3 arena");
        // Projectiles (Emissive's anywhere): lit with or without an arena key, by their slot's palette and indices alone;
        // a keyed scenery rule still holds beside them.
        {
            static constexpr Key keys[] = {{0x100, Look::pit1}};
            static constexpr Rule scene[] = {{Look::pit1, 0x200, kEmit, Bits({4})}};
            static constexpr Rule any[] = {{Look::any, 0x300, kEmit, 0}, {Look::any, 0x400, kEmit, Bits({2})}};
            const auto keyless = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : s == 5 ? 0x400 : s == 6 ? 0x200 : 0; });
            check(keyless && keyless.Of(0x0311) == kEmit && keyless.Of(0x0502) == kEmit, "a projectile glows in an arena with no key");
            negative(keyless.Of(0x0503) == kPlain && keyless.Of(0x0604) == kPlain && keyless.Of(0x8311) == kPlain && keyless.Of(0x0711) == kPlain,
                     "outside its indices, a scenery rule with no key, a blank pen or another slot stay plain");
            const auto keyed = Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; });
            check(keyed.Of(0x0604) == kEmit && keyed.Of(0x0311) == kEmit && keyed.Of(0x0605) == kPlain, "scenery and projectile lit together");
            negative(!Emissive(keys, scene, any, [](unsigned) -> uint32_t { return 0x999; }), "no projectile and no key: nothing lit");
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 3 ? 0x300 : 0; }, [](unsigned, uint32_t) { return false; }),
                     "a slot whose colours are not its palette's (a stale pointer) stays plain");
            // Outside HDR ARCADE the window clears emissive_wanted: no rules, so no mask is built (SDR frames unchanged).
            emissive_wanted = false;
            negative(!Emissive(keys, scene, any, [](unsigned s) -> uint32_t { return s == 1 ? 0x100 : s == 3 ? 0x300 : s == 6 ? 0x200 : 0; }),
                     "no emissive rules outside HDR ARCADE");
            emissive_wanted = true;
        }
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << " (after " << checks << " checks)\n";
        return 1;
    }
    std::cout << "mk5_look23_tests: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
}
