// MK1's painted stages through the scanout: which frames are the window's to paint (mk5_art.hpp) and the reserve, the
// arcade's own stage, on every pixel, where the painted one is off, not ready or the GPU is slow;
// a fade to black stays black; what the frame handed to the window says. Built with -fno-access-control (the scanline
// observer).
#include "mk5_scanout.hpp"
#include "mk5_live_video.hpp"
#include "mk5_save_state.hpp"
#include "mk5_widescreen.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_stage_gpu.hpp"
#include "mk5_arena_notice.hpp"
#include <iostream>
#include <stdexcept>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const char* m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const char* m) { need(c, m); ++checks; }
void negative(bool c, const char* m) { need(c, m); ++negatives; }
uint32_t expand(uint16_t c) { const auto e = [](unsigned v) { return (v << 3) | (v >> 2); }; return e(c >> 10 & 31) << 16 | e(c >> 5 & 31) << 8 | e(c & 31); }

constexpr unsigned kWidth = 80, kRows = 40, kLeft = 90, kTop = 100;
constexpr unsigned kKeySlot = 3, kSkySlot = 0, kMountainSlot = 5, kFighterSlot = 9;
constexpr uint16_t kSky = 0x003f, kMountain = kMountainSlot << 8 | 4, kFighter = kFighterSlot << 8 | 4, kSkyFull = 0x539f;

struct Rig {
    Mk5MemoryBuffers memory; ResetTrace cpu{}; Mk5IrqEpoch epoch{}; BootDiState di;
    std::unique_ptr<Mk5IrqController> irq; std::unique_ptr<Mk5LiveVideo> video; std::unique_ptr<Mk5Scanout> screen;
    const VerifiedMk5Program& program;
    uint16_t Rom(uint32_t bit) const { const size_t at = (bit - 0xff800000u) / 8; return uint16_t(program.bytes.at(at) | program.bytes.at(at + 1) << 8); }
    void Hold(unsigned slot, uint32_t palette) {   // the slot table entry (kPaletteTable) and the palette RAM loaded from the ROM
        const uint32_t entry = mk5widescreen::kPaletteTable + slot * mk5widescreen::kPaletteEntry;
        memory.ram[(entry - 0x01000000) / 16] = uint16_t(palette); memory.ram[(entry + 16 - 0x01000000) / 16] = uint16_t(palette >> 16);
        memory.ram[(entry + 0x20 - 0x01000000) / 16] = 1;
        const unsigned count = std::min(unsigned(Rom(palette)), 256u);
        for (unsigned k = 0; k < count; ++k) memory.palette[slot * 256 + k] = Rom(palette + 16 + 16 * k);
    }
    Rig(const VerifiedMk5Program& p, const VerifiedMk5GlyphBank& g, bool remastered, uint32_t key, bool wide=false) : program(p) {
        cpu.a[15] = 0x01000200;
        auto& io = epoch.io;
        io[1] = 0; io[2] = io[3] = kWidth / 2; io[5] = 0; io[6] = uint16_t(kRows); io[7] = 288; io[8] = 0xe400; io[27] = kLeft / 2;
        if(wide){io[2]=io[3]=mk5wide::kVisible/2; io[27]=mk5wide::kMargin/2;}
        epoch.quanta_to_next_scanline = 1;
        irq = std::make_unique<Mk5IrqController>(p, cpu, memory, epoch);
        if (remastered) video = std::make_unique<Mk5LiveVideo>(g, cpu, memory, *irq, di, &p);
        screen = std::make_unique<Mk5Scanout>(*irq, memory, video.get());
        if (key) Hold(kKeySlot, key);
        Hold(kSkySlot, 0xffe9f870); Hold(kMountainSlot, 0xffe848a0);
        memory.palette[kSky] = kSkyFull; memory.palette[kFighter] = 0x7c00;
        // Rows: the sky (top half), then mountains, a fighter's pen in one column.
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x)
            memory.vram[(kTop + y) * 512 + x] = x == kLeft + 40 ? kFighter : y < kRows / 2 ? kSky : kMountain;
    }
    void Present() { for (unsigned v = 0; v <= kRows; ++v) irq->scanline_observer_(Mk5ScanlineEvent{v, uint16_t(v), uint16_t((kTop + v) << 4), false}, epoch.io); }
    uint32_t At(unsigned x, unsigned y) const { return screen->pixels()[y * kWidth + x] & 0xffffff; }
};
}

int main(int argc, char** argv) try {
    need(argc == 2, "pass the MK1 L5.0 ROM directory");
    check(mk5state::SlotName(false,false)=="slot1.state" && mk5state::SlotName(true,false)=="slot1-remastered.state",
          "the launcher's save files keep their paths");
    check(mk5state::SlotName(false,true)=="slot1-reset-clock.state" && mk5state::SlotName(true,true)=="slot1-remastered-reset-clock.state",
          "reset timing has separate save files in both editions");
    {
        using namespace std::chrono;
        mk5stagegpu::Ladder ladder;
        mk5stage::ArenaNotice notice(true), disabled(false);
        std::vector<uint32_t> overlay;
        const auto start=steady_clock::time_point{}+seconds(10);
        mk5stagegpu::Guard verySlow;
        bool fallback=false;
        for(int n=0;n<=17;++n)fallback=verySlow.Frame(600000,start+milliseconds(600*n));
        check(fallback,"measured 600 ms GPU frames are not idle gaps");
        mk5stagegpu::Guard uneven;
        bool switched=false;
        for(int n=0;n<420;++n)switched|=uneven.Frame(n%5==4?1000:32000,start+milliseconds(32*n));
        check(!switched,"80 percent overall cannot replace 80 percent in each second");
        notice.Draw(overlay,400,254,start);
        check(overlay.empty(),"no GPU warning while shaders load");
        ladder.Judge(50000);ladder.Judge(1000);
        for(unsigned i=0;ladder.rung<mk5stagegpu::kLastRung&&i<100;++i)ladder.Judge(50000);
        check(ladder.rung==mk5stagegpu::kLastRung,"the GPU has reached the lowest resolution");
        auto now=start;
        const auto sample=[&](unsigned us){ladder.Judge(us,now);now+=milliseconds(50);};
        const auto run=[&](unsigned count,unsigned us){while(count--)sample(us);};
        run(40,50000);run(10,1000);
        check(!mk5stage::gpu_slow,"a short severe slowdown must not disable remastered arenas");
        run(240,18279);
        check(!mk5stage::gpu_slow,"frames within the arcade budget only affect reversible scaling");
        for(unsigned i=0;i<240;++i)sample(i%4?50000:1000);
        check(!mk5stage::gpu_slow,"75 percent late frames are not enough");
        run(180,50000);run(10,1000);run(180,50000);
        check(!mk5stage::gpu_slow,"recovery separates long slow bursts");
        now+=minutes(1);
        run(200,50000);run(8,1000);sample(50000);
        check(!mk5stage::gpu_slow,"no credit for a pause or a new spike after recovery at the deadline");
        now+=seconds(1);
        for(unsigned i=0;i<200;++i)sample(i%5==4?1000:50000);
        notice.Draw(overlay,400,254,start);
        check(overlay.empty()&&!mk5stage::gpu_slow,"no warning while the GPU still paints");
        sample(50000);
        disabled.Draw(overlay,400,254,start);
        check(overlay.empty()&&mk5stage::gpu_slow,"no warning for a player who chose arcade arenas");
        notice.Draw(overlay,400,254,start);
        check(overlay.size()==400*254&&overlay[0]==0&&overlay[230*400+200]!=0,"performance notice over the lower game area");
        overlay.assign(534*254,0);overlay[42]=123;
        notice.Draw(overlay,534,254,start+milliseconds(7999));
        check(overlay[42]==123&&overlay[230*534+267]!=0,"notice keeps training overlay and works in widescreen");
        overlay.clear();
        notice.Draw(overlay,534,254,start+seconds(8));
        notice.Draw(overlay,534,254,start+minutes(2));
        check(overlay.empty(),"warning ends at eight seconds and stays off");
        mk5stage::gpu_slow=false;
    }
    const auto program = LoadMk5Program(argv[1]);
    const auto graphics = LoadMk5GlyphBank(argv[1]);
    {
        const auto font=[](unsigned i){return i?0u:0xffe9f870u;};
        const auto ending=mk5finish::Read1(11,font);
        std::array<uint32_t,5> row{0xff0000,0,0xffff00,0,0};
        ending.Row(5,60,[](unsigned x,int=0){return x==0?1:x==2?12:15;},row.data(),nullptr,[](unsigned){return false;});
        check(row[0]==0xff0000 && row[1] && row[2]!=0xffff00 && row[3] && !row[4],"ending: only the red shadow and gold credits");
        check(mk5finish::Read1(3,font).Of(14,20)==mk5finish::Keep &&
              mk5finish::Read1(14,font).Of(12,20)==mk5finish::Keep,"the boxes leave both HUDs alone");
    }
    for(bool wide:{false,true}){
        Rig v(program,graphics,true,0,wide);
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=1;
        v.Hold(25,mk5select::kStone);v.Hold(26,0xffe96ea0);
        std::fill(v.memory.vram.begin(),v.memory.vram.end(),0x1a09);
        if(wide){v.video->EnableWide(program.bytes);v.video->wide.page_soft.fill(true);v.screen->EnableWidePresentation(*v.video);}
        v.Present();
        const auto& shown=wide?v.screen->wide_presentation():v.screen->pixels();
        const unsigned width=wide?534:kWidth,offset=wide?67:0;
        check((shown[offset+10]&0xffffff)!=expand(v.memory.palette[0x1a09]) &&
              shown[offset+10]>shown[width*30+offset+10],"tablets: live ranking has directional light in both views");
        // The user's pick (01/01/2027): grey stone on every one of these pages, in every mode that shows them.
        const auto before=shown;
        for(unsigned mode:{1u,3u,11u}){
            v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=uint16_t(mode);
            std::fill(v.memory.vram.begin(),v.memory.vram.end(),0x1909);v.Present();
            const auto& page=wide?v.screen->wide_presentation():v.screen->pixels();
            const uint32_t c=page[offset+10];const int r=c>>16&255,b=c&255;
            check(std::abs(r-b)<=8 && r>0,"tablets: grey stone, no bronze");
            std::fill(v.memory.vram.begin(),v.memory.vram.end(),0x1a09);v.Present();
            check((wide?v.screen->wide_presentation():v.screen->pixels())==before,"tablets: the same page in every mode");
        }
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=mk5select::kChoosing;v.Present();
        negative(!v.screen->panels,"panels: the select screen keeps its own look");
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=1;
        std::fill(v.memory.palette.begin(),v.memory.palette.end(),0);v.Present();
        check(((wide?v.screen->wide_presentation():v.screen->pixels())[offset+10]&0xffffff)==0,"tablets: black fade");
    }
    {
        Rig page(program,graphics,true,0);
        page.Hold(25,mk5select::kStone); page.Hold(26,0xffe96ea0);
        page.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=1;
        page.Present();
        check(page.screen->panels && page.screen->panels.story,"panels: the ranking shares the profiles' stone");
        for(bool ending:{false,true})for(unsigned i=0;i<(ending?14u:7u);++i){
            const uint32_t entry=(ending?0xffde9080:0xffdeac10)+32*i;
            const uint32_t photo=page.Rom(entry) | uint32_t(page.Rom(entry+16))<<16;
            const uint32_t first=photo+64;
            const unsigned w=page.Rom(photo),h=page.Rom(photo+16);
            check(ending? ((w==130 && h==98) || ((w==98 || w==100) && (h==129 || h==130))) :
                  (w==108 && h==81),"panels: original portrait and landscape sizes");
            auto* row=&page.memory.vram[(kTop+10)*512+kLeft];
            std::fill_n(row,kWidth,0x1909);
            for(unsigned j=0;j<4;++j){
                const unsigned at=first+0x410*j;
                check(j==3? (page.Rom(at)>0 && page.Rom(at)<=64) : page.Rom(at)==64,"panels: photo palette length");
                page.Hold(j+1,at); row[4+j]=uint16_t(((j+1)<<8)|3);
            }
            row[12]=14; row[13]=15;
            page.Present();
            const auto& f=page.screen->panels;
            check(f && f.story && !f.tower && page.At(3,10)==mk5panels::kSteel,"panels: a steel lip on every page");
            for(unsigned j:{4,5,6,7,12,13})check(page.At(j,10)==expand(page.memory.palette[row[j]]),"panels: keep every photo bank, letter and shadow");
        }
    }
    {
        Rig v(program,graphics,true,0,true);
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=7;
        v.Hold(25,mk5select::kStone); v.Hold(26,0xffe96ea0);
        std::fill(v.memory.vram.begin(),v.memory.vram.end(),0x1909);
        v.video->EnableWide(program.bytes); v.video->wide.page_soft.fill(true);
        v.screen->EnableWidePresentation(*v.video); v.Present();
        const auto& wide=v.screen->wide_presentation();
        const auto& center=v.screen->pixels();
        bool same=true;
        for(unsigned y=0;y<kRows;++y){
            const auto* row=wide.data()+y*mk5wide::kLayerWidth;
            const auto* src=center.data()+y*mk5wide::kVisible;
            same &= std::equal(src,src+400,row+67) && row[0]==src[66] && row[514]==src[352] && row[515]==src[352] && row[533]==src[370];   // never past column 345, the tower's frame
        }
        check(same,"panels: wide tower extends stone without moving the arcade columns");
    }
    {   // the wall ends 7 columns short at the right, and a piece of its first rows is missing (an ending's page): its stone goes on
        Rig v(program,graphics,true,0);
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=11;
        v.Hold(25,mk5select::kStone);v.Hold(26,0xffe96ea0);v.memory.palette[0]=0;
        std::fill(v.memory.vram.begin(),v.memory.vram.end(),0x1909);
        for(unsigned y=0;y<kRows;++y)for(unsigned x=0;x<7;++x)v.memory.vram[(kTop+y)*512+kLeft+kWidth-1-x]=0;
        for(unsigned y=0;y<6;++y)for(unsigned x=20;x<40;++x)v.memory.vram[(kTop+y)*512+kLeft+x]=0;
        for(unsigned x=20;x<40;++x)v.memory.vram[(kTop+20)*512+kLeft+x]=0;
        v.Present();
        bool whole=true;
        for(unsigned y=0;y<kRows;++y)for(unsigned x=0;x<kWidth;++x)whole&=(v.At(x,y)!=0)==!(y==20 && x>=20 && x<40);
        check(whole,"panels: the wall reaches the screen's edges, black inside it stays");
    }
    {   // the credits page: stone, then portraits that end 11 columns short at the right, in 4:3 framed by that stone
        Rig v(program,graphics,true,0,true);constexpr unsigned X=mk5wide::kVisible,L=mk5wide::kMargin;
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=1;
        v.Hold(25,mk5select::kStone);v.Hold(26,0xffe96ea0);v.Hold(5,0xffea08e0);v.memory.palette[0]=v.memory.palette[0x0501]=0;
        const auto pen=[&](unsigned x,unsigned y)->uint16_t&{return v.memory.vram[(kTop+y)*512+L+x];};
        for(unsigned y=0;y<kRows;++y)for(unsigned x=0;x<X;++x)pen(x,y)=x<X-71?0x1900+x%40+1:x>=X-11?0:y<8 && x<X-60?0x0501:0x0503;
        v.Present();
        const auto at=[&](unsigned x,unsigned y){return v.screen->pixels()[y*X+x]&0xffffff;};
        bool framed=true,own=true;unsigned lit=0;
        for(unsigned y=0;y<kRows;++y)for(unsigned x=X-71;x<X;++x)
            if(x>=X-11){framed&=at(x,y)==at(X-72-(x-(X-11)),y);lit+=at(x,y)!=0;}
            else own&=at(x,y)==expand(v.memory.palette[pen(x,y)]);
        check(framed && lit>kRows*8,"panels: the credits' portraits end on stone in 4:3, not on black");
        check(own,"panels: a portrait's own black takes no stone");
    }
    for(bool wide:{false,true})for(bool title:{true,false}){   // the title: a dithered red, 4 columns short at the right, over margins the page left black
        Rig v(program,graphics,true,0,true);constexpr unsigned X=mk5wide::kVisible,L=mk5wide::kMargin;
        v.memory.ram[(mk5widescreen::kMode-0x01000000)/16]=1;
        v.Hold(4,title?0xffb3ec50:0xffae2ed0);v.memory.palette[0]=0;v.memory.palette[0x0423]=0x3000;v.memory.palette[0x0417]=0x2c00;
        for(unsigned y=0;y<kRows;++y)for(unsigned x=0;x<512;++x)v.memory.vram[(kTop+y)*512+x]=x<L || x>=L+X-4?0:(x*7+y*3)%5<2?0x0423:0x0417;
        if(wide){v.video->EnableWide(program.bytes);v.video->wide.page_soft.fill(false);v.screen->EnableWidePresentation(*v.video);}
        v.Present();
        const auto& shown=wide?v.screen->wide_presentation():v.screen->pixels();
        const unsigned width=wide?534:X;
        bool full=true;for(unsigned y=0;y<kRows;++y)full&=(shown[y*width]&0xffffff) && (shown[(y+1)*width-1]&0xffffff);
        check(full,title?"title: the red reaches both edges":"another page's short end is closed, and its black margins are soft sides");
        if(title)continue;
        // What only the closing does: the columns beside the short end are stretched (a soft side fills the end alone).
        const auto closed=[&]{const auto& p=wide?v.screen->wide_presentation():v.screen->pixels();bool same=true;
            for(unsigned y=0;y<kRows;++y)same&=(p[y*width+(wide?mk5wide::kWideMargin:0)+X-20]&0xffffff)==expand(v.memory.palette[v.memory.vram[(kTop+y)*512+L+X-20]]);
            return !same;};
        check(closed(),"a page's short end is closed");
        if(wide)v.video->wide.page_soft.fill(true);
        v.screen->stages=0;v.Hold(5,0xffe854c0);v.Present();   // the attract's demo fight on the arcade's Courtyard: the same mode
        negative(!closed(),"a demo fight's short end stays as the arcade's");
        v.memory.ram[(mk5widescreen::kPaletteTable+5*mk5widescreen::kPaletteEntry+0x20-0x01000000)/16]=0;v.Present();negative(!closed(),"also in the frame after its palettes went");
        v.Present();check(closed(),"and the next page is closed again");
    }
    for(bool tower:{true,false}){
        Rig v(program,graphics,true,0),original(program,graphics,false,0);
        for(auto* a:{&v,&original}){
            a->memory.ram[(mk5widescreen::kMode-0x01000000)/16]=7;
            a->Hold(25,tower?mk5select::kStone:0xffe969f0);
            a->Hold(26,tower?0xffe96ea0:0xffe95fb0);
            a->Hold(2,mk5select::kFacts[0].palette); a->Hold(3,0xffe96930);
            auto* row=&a->memory.vram[(kTop+10)*512+kLeft];
            std::fill_n(row,kWidth,0x1909);
            row[4]=0x0205; row[9]=0x0303; row[15]=tower?2:11;
            a->Present();
        }
        check(v.At(4,10)==original.At(4,10) && v.At(9,10)==original.At(9,10),"panels: photo and red emblem untouched");
        check(v.At(3,10)!=v.At(2,10) && v.At(5,10)!=v.At(3,10) && original.At(2,10)==original.At(3,10),"panels: steel outside only, light from left");
        if(tower){   // the font's pen 2 starts red, then the tower uses blue (fcr 450)
            check(v.At(15,10)==original.At(15,10) && (v.At(15,10)>>16)>0,"panels: keep red on the same pen");
            for(auto* a:{&v,&original}){a->memory.palette[2]=31; a->Present();}
        }
        check(v.At(15,10)>original.At(15,10) && (v.At(15,10)&255)==(original.At(15,10)&255),"panels: brighter blue");
        std::fill(v.memory.palette.begin(),v.memory.palette.end(),0); v.Present();
        check(!v.At(3,10) && !v.At(15,10),"panels: black stays black");
    }
    for(uint16_t dsw:{0xffff,0xfffe}){
        Mk5MemoryBuffers memory; ResetTrace cpu{};
        cpu.a[15]=0x01000200;
        Mk5IrqController irq(program,cpu,memory);
        std::array<uint16_t,28> io{};
        io[3]=252;io[5]=20;io[6]=274;io[7]=288;io[8]=0xe400;
        for(unsigned i=0;i<io.size();++i)irq.WriteIo16(0,0xc0000000+i*16,io[i]);
        irq.StartFromReset(0,dsw);
        cpu.a[15]=0xffe23500;
        auto rejects=[](auto action){
            try{action();}catch(const std::runtime_error&){return true;}
            return false;
        };
        check(rejects([&]{irq.AdvanceCycles(1);})==bool(dsw&1),"A15 link is service only");
        check(rejects([&]{irq.guard_frame(true);}) && rejects([&]{irq.guard_frame(false);}),
              "ROM cannot back an interrupt frame");
        cpu.status|=0x00200000;
        check(rejects([&]{irq.AdvanceCycles(1);}),"A15 link requires interrupts masked");
    }
    {   // the restart after the secret menu rewrites registers 0..27; the raster, host and pixel ones keep their value
        Mk5MemoryBuffers memory; ResetTrace cpu{};
        cpu.a[15]=0x01000200;
        Mk5IrqController irq(program,cpu,memory);
        std::array<uint16_t,28> io{};
        io[3]=252;io[5]=20;io[6]=274;io[7]=288;io[8]=0xe400;
        for(unsigned i=0;i<io.size();++i)irq.WriteIo16(0,0xc0000000+i*16,io[i]);
        irq.StartFromReset(0);
        const auto kept=irq.io();
        for(unsigned i=0;i<io.size();++i)irq.WriteIo16(0,0xc0000000+i*16,irq.io()[i]);
        check(irq.io()==kept,"the same register values change nothing");
        for(unsigned i:{0u,1u,2u,3u,4u,5u,6u,7u,12u,13u,14u,15u,16u,21u,22u,23u,24u,25u,26u,27u}){
            const auto before=irq.io();bool refused=false;
            try{irq.WriteIo16(0,0xc0000000+i*16,uint16_t(before[i]^1));}catch(const std::runtime_error&){refused=true;}
            check(refused && irq.io()==before,"a new raster, host or pixel register value is refused after the reset");
        }
        irq.WriteIo16(0,0xc0000000+19*16,1);
        check(irq.io()[19]==1,"CONVSP is stored");
    }
    {
        Mk5MemoryBuffers memory; ResetTrace cpu{}; BootDiState di;
        cpu.a[15]=0x01000200;
        Mk5IrqController irq(program,cpu,memory);
        std::array<uint16_t,28> io{};
        io[3]=252;io[5]=20;io[6]=274;io[7]=288;io[8]=0xe400;
        for(unsigned i=0;i<io.size();++i)irq.WriteIo16(0,0xc0000000+i*16,io[i]);
        irq.StartFromReset(0);
        check(irq.io()[29]==274 && irq.quanta_to_next_scanline()==6325,"reset starts in vertical blank");
        irq.AdvanceCycles(394);
        check(irq.scanlines().empty(),"scanline fired before its CPU timeslice");
        irq.AdvanceCycles(1);
        check(irq.scanlines().size()==1 && irq.scanlines()[0].at_quanta==6325 && irq.io()[29]==275,
              "fractional timer keeps its physical edge at the whole cycle boundary");
        Mk5LiveVideo video(graphics,cpu,memory,irq,di);
        video.Write(0,6,8);video.Write(0,7,1);
        video.Write(0,1,0x800c,22);
        irq.AdvanceCycles(23);video.Update();
        check(video.Read(1)&0x8000,"DMA busy until the timed MMTM write plus pixel cost");
        irq.AdvanceCycles(1);video.Update();
        check(!(video.Read(1)&0x8000) && video.commands.back().due_ns==(395+22)*160+8*41,"DMA completion deadline");
    }
    {
        Rig v(program, graphics, true, 0);
        const auto size=v.di.shiftreg.size(),last=v.memory.vram.size()-size;
        for(size_t i=0;i<size;++i)v.memory.vram[i]=uint16_t(i*37);
        v.memory.vram[last-1]=0x5678;
        v.video->ShiftLoad(0);
        v.video->ShiftStore(uint32_t(last*8+7));
        check(v.memory.vram[last-1]==0x5678 && std::equal(v.di.shiftreg.begin(),v.di.shiftreg.end(),v.memory.vram.begin()+last),
              "shift transfer uses the entire row and ignores the three low bits");
        bool caught=false;
        try{v.video->ShiftStore(uint32_t((last+1)*8));}catch(const std::runtime_error&){caught=true;}
        negative(caught,"shift store beyond VRAM");
    }
    Rig r(program, graphics, true, 0xffe854c0), o(program, graphics, false, 0xffe854c0), none(program, graphics, true, 0);
    r.Present(); o.Present(); none.Present();
    bool canonical = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x)
        canonical &= o.At(x, y) == expand(o.memory.palette[o.memory.vram[(kTop + y) * 512 + kLeft + x]]);
    check(canonical, "looks: the Original raster is the palette's");
    check(none.screen->pixels() == o.screen->pixels(), "looks: without an arena's key the Remastered raster is the Original's");
    {   // the reserve: with no painted stage (off, not ready, or a GPU that does not keep up) every arena is the arcade's own; ready, the window paints it
        struct Held { ~Held() { mk5stage::gpu_stages = 0; mk5stage::gpu_slow = false; } } held;
        for (const auto& key : mk5look::kKeys) {
            Rig a(program, graphics, true, key.palette), plain(program, graphics, false, key.palette); plain.Present();
            const uint32_t bit = 1u << (unsigned(key.arena) - 1); const std::string name = "reserve: arena " + std::to_string(unsigned(key.arena));
            const auto arcade = [&](uint32_t stages, uint32_t ready, bool slow) {
                a.screen->stages = stages; mk5stage::gpu_stages = ready; mk5stage::gpu_slow = slow; a.Present();
                return !a.screen->art && a.screen->pixels() == plain.screen->pixels(); };
            check(arcade(0, 0x3f, false), (name + " off is the arcade's").c_str());
            check(arcade(0x3f, 0, false), (name + " not ready is the arcade's").c_str());
            check(arcade(0x3f, 0x3f & ~bit, false), (name + " not ready while others are is the arcade's").c_str());
            check(arcade(0x3f, 0x3f, true), (name + " on a slow GPU is the arcade's").c_str());
            negative(!arcade(0x3f, 0x3f, false) && a.screen->art.gpu && a.screen->art.arena == key.arena, (name + " ready is not the window's").c_str());
        }
    }
    for (unsigned k = 0; k < 0x8000; ++k) r.memory.palette[k] = 0;
    r.Present(); bool black = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x) black &= r.At(x, y) == 0;
    check(black, "looks: a fade to black stays black");
    {   // Test Your Might is known by its own pedestals, whoever plays: one fighter's palette stood for it once, and the others got the Warrior Shrine's painting
        const auto stage = [](mk5look::Arena look, uint32_t held) { return mk5art::Stage(look, [held](unsigned s) { return s == 9 ? held : 0u; }); };
        check(stage(mk5look::Arena::shrine, 0xffe97020) == mk5look::Arena::tym && stage(mk5look::Arena::shrine, 0xffea3560) == mk5look::Arena::shrine
              && stage(mk5look::Arena::pit, 0xffe97020) == mk5look::Arena::pit, "art: Test Your Might by its scenery, not by a fighter");
    }
    {   // the back walls by their planes' scrolls, at places read off the game's own frames; the view a page was built with: a load of the moment saved keeps it, another one's takes the RAM's
        std::array<int, 9> shown{}; shown[1] = 507; shown[2] = 318; shown[6] = 322;
        check(mk5art::BackWall(mk5look::Arena::throne, shown) == 1 && mk5art::BackWall(mk5look::Arena::lair, shown) == -139 && mk5art::BackWall(mk5look::Arena::courtyard, shown) == -44, "art: the back walls by their planes");
        Rig v(program, graphics, true, 0xffe854c0); v.video->page_views[0].camera = 91; v.video->page_views[0].known = true;
        mk2::state::Writer saved; saved(*v.video); v.video->page_views[0].camera = 95;
        mk2::state::Reader back{saved.bytes.data(), saved.bytes.data() + saved.bytes.size()}; back(*v.video); check(v.video->page_views[0].camera == 91, "art: run-ahead's undo gives the page its camera back");
        v.video->kept_views_at[0] += 1; mk2::state::Reader other{saved.bytes.data(), saved.bytes.data() + saved.bytes.size()}; other(*v.video); check(!v.video->page_views[0].known, "art: another moment's load leaves no page's camera");
    }
    {   // the scenery built anew: nothing shown from the frame the palettes go until one is whole and like the one before it
        constexpr size_t n = 400 * 254; const auto mask = [&](int air) { std::vector<uint8_t> m(n, uint8_t(mk5art::kGround * 17)); std::fill_n(m.begin(), n * size_t(air) / 100, uint8_t(mk5art::kAir * 17)); return m; };
        const auto run = [&](std::initializer_list<int> airs, mk5look::Arena arena = mk5look::Arena::lair) { mk5art::Rebuild r; r.from = 100; int kept = 0; uint64_t f = 99; for (int a : airs) { const auto m = mask(std::max(a, 0)); r.Frame(f++, arena, a < 0 ? nullptr : m.data(), n); if (r.keeping) ++kept; else if (f > 101) break; } return kept; };
        check(run({15, 15, 70, 15, 15, 15}) == 3, "art: a scene built in two frames is kept for three");
        check(run({15, 15, 15, 70, 70, 70, 15, 15, 15}) == 6, "art: a scene still bare is waited for");
        check(run({60, 60, 60, 60, 60, 60}, mk5look::Arena::pit) == 3, "art: the Pit's sky is no bare scene");
        check(run({15, -1, -1, -1, -1, -1}) == 3, "art: no painted stage, no more waiting");
        {   // a palette given back keeps its kind; a slot with a new owner and another arena do not
            mk5art::Frame was, now; was.arena = now.arena = mk5look::Arena::shrine; was.kind[3] = was.kind[4] = mk5art::kSolid;
            const auto pointer = [](unsigned s) { return s == 4 ? 1u : 0u; }; now.Leftovers(was, pointer); check(now.kind[3] == mk5art::kSolid && !now.kind[4], "art: a slot given back keeps its kind");
            mk5art::Frame other; other.arena = mk5look::Arena::palace; other.Leftovers(was, pointer); check(!other.kind[3], "art: not from another arena"); }
        mk5art::Rebuild r; const auto m = mask(15); r.Frame(5, mk5look::Arena::lair, m.data(), n); check(!r.keeping, "art: a fight's own frames are all shown");
        // 4:3: the video's own mark of a fighter's shadow (kAir over the scenery, under the fighter's layer)
        std::vector<uint32_t> shown(n, 0u); std::vector<uint8_t> kinds(n, uint8_t(mk5art::kGround * 17)), covered(n, 0); kinds[n - 9] = uint8_t(mk5art::kGround << 4 | mk5art::kAir); covered[n - 9] = 1;
        mk5art::Frame f; f.arena = mk5look::Arena::lair; mk5art::Work work; mk5art::Hand(f, {shown.data(), shown.data(), nullptr, nullptr, kinds.data(), 400, 254, 372, covered.data()}, work);
        check(work.dressing.stage.kinds[n - 9] == (mk5art::kGround | mk5stage::kStageShadow) && work.dressing.stage.kinds[n - 8] == mk5art::kGround, "art: a fighter's shadow in 4:3 is the floor's");
    }
    {   // the Courtyard's floor by a row that crosses the frame: a small piece above it was the floor's for a frame (its palette's slot changed hands), and the scene jumped
        constexpr unsigned w = 534, h = 254; std::vector<uint32_t> shown(w * h, 0x00606060u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kSolid * 17));
        for (unsigned y = 210; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        const auto fall = [&](mk5look::Arena arena) { mk5art::Frame f; f.arena = arena; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 366}, work); return work.dressing.stage.fall; };
        check(fall(mk5look::Arena::courtyard) == 5 && fall(mk5look::Arena::palace) == 26, "art: the floor's row gives the frame's height");
        for (unsigned y = 160; y < 165; ++y) for (unsigned x = 4; x < 21; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        check(fall(mk5look::Arena::courtyard) == 5, "art: a small piece of the floor's kind does not move the Courtyard");
    }
    {   // the processor's one, on a frame of every kind, wide and 4:3: a fighter and a shadow stay, the scenery changes; the game's black (its fades) stays
        // black, so no colour of the pass's own escapes them; and what a pass keeps from another arena or size changes nothing.
        mk5art::Work kept;
        for (const unsigned w : {534u, 400u}) {
            constexpr unsigned h = 254; const auto arena = mk5look::Arena::pitfloor; const std::string name = "art: the Pit's floor at " + std::to_string(w) + ": ";
            std::vector<uint8_t> mask(w * h), covered(w * h);
            for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(17 * (y >= 190 ? unsigned(mk5art::kGround) : 1 + (x / 9 + y / 7) % 15));
            const size_t shadow = 200 * w + 5, man = 235 * w + 209; mask[shadow] &= 0xf0; mask[man] &= 0xf0; covered[man] = 1;
            const auto run = [&](mk5art::Work& work, uint32_t rgb, float light, uint32_t tick) {
                mk5art::Frame f; f.arena = arena; f.cam = 500; f.wall = 480; f.tick = tick; f.fade = f.light = light;
                std::vector<uint32_t> shown(w * h, rgb), back(w * h, rgb | 0x80000000u), under(w * h, rgb); shown[shadow] = 0; shown[man] = 0x00ff0000u;
                mk5art::Apply(f, {shown.data(), back.data(), under.data(), nullptr, mask.data(), w, h, 500, covered.data()}, work);
                return std::array<std::vector<uint32_t>, 3>{shown, back, under};
            };
            const auto lit = run(kept, 0x00806858u, 1, 7), dark = run(kept, 0, 0, 7); mk5art::Work fresh;
            check(lit[0][shadow] == 0 && lit[0][man] == 0x00ff0000u && lit[2][man] == (lit[1][man] & 0xffffff) && lit[2][man] != 0x00806858u, (name + "a shadow and a fighter stay, the scenery under them changes").c_str());
            size_t changed = 0, bright = 0; for (size_t i = 0; i < lit[0].size(); ++i) { changed += lit[0][i] != 0x00806858u; bright += i != man && dark[0][i]; }
            check(changed > lit[0].size() * 95 / 100, (name + "the scenery takes the look").c_str()); check(!bright, (name + "a black frame stays black").c_str());
            check(run(fresh, 0x00806858u, 1, 7) == lit && run(kept, 0x00806858u, 1, 7) == lit, (name + "the same frame, whatever the pass kept").c_str());
            mk5art::Work one; mk5stage::RowWorkers::inside() = true; const auto alone = run(one, 0x00806858u, 1, 7); mk5stage::RowWorkers::inside() = false;
            check(alone == lit, (name + "one thread or the row workers, the same frame").c_str());
        }
    }
    {   // the host's seat goes with his own plane, not the wall's; no seat elsewhere
        std::array<int, 9> at{}; at[1] = 506; at[2] = 366; at[3] = 508; at[6] = 366;
        check(!mk5art::Seat(mk5look::Arena::throne, at) && !mk5art::Seat(mk5look::Arena::courtyard, at), "art: the seat where its plane rests");
        at[1] += 40; at[6] += 40; check(!mk5art::Seat(mk5look::Arena::throne, at) && !mk5art::Seat(mk5look::Arena::courtyard, at), "art: the wall's move leaves the seat");
        at[2] -= 7; at[3] += 9; check(mk5art::Seat(mk5look::Arena::throne, at) == 9 && mk5art::Seat(mk5look::Arena::courtyard, at) == -7 && !mk5art::Seat(mk5look::Arena::lair, at), "art: the seat moves with its plane");
        for (const unsigned arena : {1u, 3u, 4u}) {   // at rest the seat is 0, not "none": the Pit's strike column has no say in the others
            mk5stage::StagePass pass; pass.arena = arena; pass.bolt = 438; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1);
            check(c[13] == (arena == 3 ? 438.f : 0.f), "stage gpu: the seat at rest");
        }
    }
    {   // the crowd: six pictures that sway into each other, three that clap; the host's turns and claps
        Mk5Scanout::Monks m; const auto see = [&](int p) { m.See(p); return m.At(); };
        see(4); check(see(5) > 4 && m.At() < 5, "crowd: a sway goes over to the next"); check(see(6) == 6 && see(7) == 7 && see(8) == 8 && see(0) == 0, "crowd: a clap comes at once, and so does the sway after it");
        see(8); check(see(3) == 3, "crowd: the last clap is no neighbour of the fourth sway"); see(12); check(see(13) == 13 && see(6) == 6, "crowd: the host's pictures change at once");
        for (const unsigned arena : {1u, 3u, 4u}) { mk5stage::StagePass pass; pass.arena = arena; pass.crowd = 13; pass.strike = .5f; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1); check(c[12] == (arena == 3 ? .5f : 13.f), "stage gpu: the crowd's picture, the Pit's lightning"); }
    }
    {   // the crowd's round of six sways never reads as a clap (6 to 8), on the turn from the last to the first either
        Mk5Scanout::Monks m; bool clap = false; for (int i = 0; i < 6 * 8 * 3; ++i) { m.See(i / 8 % 6); clap |= m.At() >= 6; } check(!clap, "crowd: no clap in the sway's turn");
    }
    {   // the host's head: to the fighters wherever they are, a turn at a time, still for a small step back and forth
        Mk5Scanout::Gaze g; const auto see = [&](float off, int n) { int moved = 0; for (int i = 0; i < n; ++i) { const int was = g.turn; g.See(off); moved += g.turn != was; check(std::abs(g.turn - was) < 2, "gaze: a turn at a time"); } return moved; };
        see(0, 40); check(g.Head() == 0, "gaze: before him"); see(-400, 40); check(g.Head() == 3, "gaze: far to the left"); see(400, 40); check(g.Head() == 6, "gaze: far to the right"); see(30, 40); check(g.Head() == 0, "gaze: a step aside is before him still"); see(100, 40); check(g.Head() == 4, "gaze: beside him"); see(230, 40); check(g.Head() == 5, "gaze: farther");
        int moved = 0; for (int i = 0; i < 200; ++i) moved += see(163.f + (i & 1 ? 8.f : -8.f), 1); check(moved == 0, "gaze: still at a turn's edge");
        mk5stage::StagePass pass; pass.arena = 1; pass.head = 5; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1); check(c[14] == 5.f, "stage gpu: the Courtyard's head");
    }
    {   // the masks' grid goes with the scenery: a place of it is at the same point of a block whatever the camera and the view's height, at every rung
        {   // a passage's second stage (StagePass::above): its own shader's place and planes on the first one's masks, over the rows down to its edge
            mk5stage::StagePass pass; pass.arena = 21; pass.world = 300; pass.wall = 367; pass.fall = 60; pass.tick = 5; pass.light = .5f; pass.gore = true; pass.above = {22, -283, 27, 8, 13, 420, 487, 9};
            float c[mk5stagegpu::kConstants]{}, up[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, true, .5f); mk5stagegpu::ConstantsAbove(up, c, pass, 534, .5f);
            check(up[2] == 420.f && up[4] == 487.f && c[2] == 300.f && c[4] == 367.f && up[3] == c[3] && up[5] == .5f && up[7] == c[7] && up[22] == 1.f, "stage gpu: the arena above has its own camera and shares the time and the light");
            check(up[12] == 8.f && up[13] == 13.f && up[14] == 9.f && up[15] == -283.f && c[15] == 60.f, "stage gpu: it has its own planes and its own fall");
            check(std::memcmp(up + 10, c + 10, 4) == 0 && std::equal(c + 24, c + 28, up + 24), "stage gpu: on the first one's masks");
            check(mk5stagegpu::Above(pass, 1440) == 27u * 1440 / mk5stagegpu::kHeight, "stage gpu: the rows of the arena above");
            pass.above.edge = -5; const unsigned gone = mk5stagegpu::Above(pass, 1440); pass.above.edge = 900; const unsigned whole = mk5stagegpu::Above(pass, 1440); pass.above.arena = 0; check(!gone && whole == 1440 && !mk5stagegpu::Above(pass, 1440), "stage gpu: none, all of them, no passage");
        }
        for (const float rung : mk5stagegpu::kRungs) for (int k = 0; k < 40; ++k) {
            mk5stage::StagePass pass; pass.arena = 6; pass.world = 30 + 7 * k; pass.fall = k % 18; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, rung);
            const float w = float(mk5stagegpu::Grid(534, rung)), h = float(mk5stagegpu::Grid(mk5stagegpu::kHeight, rung)), n = 4 * rung, block = mk5stagegpu::kGrid;
            const float x = ((400.f - pass.world) / 534 * c[24] + c[26]) * w - 400 * n, y = ((120.f + pass.fall) / mk5stagegpu::kHeight * c[25] + c[27]) * h - 120 * n;
            check(std::abs(std::remainder(x, block)) < .02f && std::abs(std::remainder(y, block)) < .02f, "stage gpu: the masks' blocks stand still in the scenery");
            check(c[24] + c[26] <= 1 && c[25] + c[27] <= 1 && c[26] >= 0 && c[27] >= 0 && int(w) % 32 == 0 && int(h) % 32 == 0, "stage gpu: the frame lies whole in the masks' grid");
        }
    }
    {   // the figures cut from the ROM: each of the size its shader counts on, and none of its pieces empty
        check(!mk5stagegpu::LoadArt(1), "stage art: none before the game gives its ROM");
        mk5stage::gpu_program = &program.bytes; mk5stage::gpu_graphics = &graphics.graphics;
        const auto inked = [](const mk5stagegpu::Art& a, unsigned x, unsigned y, unsigned w, unsigned h) { size_t n = 0; for (unsigned v = y; v < y + h; ++v) for (unsigned u = x; u < x + w; ++u) n += a.rgba[(size_t(v) * a.width + u) * 4 + 3] > 127; return n * 100 / (size_t(w) * h); };
        for (unsigned k = 1; k <= 7; ++k) {
            const auto a = mk5stagegpu::LoadArt(k); const auto& of = mk5stagegpu::kStage[k].art; check(a.width == of[0] && a.height == of[1] && a.rgba.size() == size_t(a.width) * a.height * 4, "stage art: the size its shader counts on");
            if (k == 1) for (unsigned i = 0; i < 9; ++i) check(inked(a, 4 + 388 * (i % 4), 1324 + 188 * (i / 4), 380, 180) > 40, "stage art: the monks");
            if (k == 1) for (unsigned i = 0; i < 6; ++i) check(inked(a, 4 + 312 * (i % 5), 1888 + 472 * (i / 5), 304, 468) > 40, "stage art: the turns of the Courtyard's host");
            if (k == 2) check(inked(a, 4, 4, 760, 1016) > 40 && inked(a, 196, 1028, 328, 416) > 10, "stage art: the gate, the robed guard");
            if (k == 2) {
                mk5art::Frame frame;
                frame.arena = mk5look::Arena::palace;
                check(frame.Named(0xffe860f0) == mk5art::kSolid, "stage art: arcade guards remain on the unpainted stage");
                frame.gpu = true;
                check(frame.Named(0xffe860f0) == mk5art::kFront && frame.Booked(0xffe860f0, 1) == mk5art::kFront,
                      "stage art: replace both regular and wide-margin guard palettes");
                const auto guard = [&](unsigned x, unsigned y, unsigned w, unsigned h) {
                    return inked(a, 196 + 4*x, 1028 + 4*y, 4*w, 4*h);
                };
                check(guard(2, 41, 1, 2) > 50 && guard(5, 42, 2, 5) > 80, "stage art: fingers and palm surround the spear");
                check(!guard(0, 0, 6, 38) && !guard(4, 51, 7, 40), "stage art: no second blade or shaft on the guard");
                check(!guard(14, 49, 6, 5), "stage art: clear space beneath the sleeve");
            }
            if (k == 4) check(inked(a, 944, 4, 304, 468) > 40 && inked(a, 628, 1312, 304, 468) > 40 && inked(a, 404, 1788, 592, 368) > 20, "stage art: the host, the dragon");
            if (k == 6) for (unsigned i = 0; i < 7; ++i) check(i == 5 ? !inked(a, 64 * i, 0, 64, 80) : inked(a, 64 * i, 0, 64, 80) > 25, "stage art: the statues' heads");
        }
        mk5stage::gpu_program = mk5stage::gpu_graphics = nullptr;
    }
    {   // a far part the game wraps: its copies one ring length away, where they reach the layer, whole though the game cut the part
        Rig v(program, graphics, true, 0); auto& video = *v.video; video.wide_wrap = {{0x1234, 512, 0}};
        Mk5LiveVideo::WideEntry e{}; e.object = 0x1234; e.fixed = true; e.regs[0] = 5; e.regs[1] = 64; e.regs[4] = 100; e.regs[6] = 60; e.regs[10] = 256;
        std::vector<Mk5LiveVideo::WideEntry> to; video.WideRing(e, to); const auto x = [&] { int a = to[0].regs[4] & 0x3ff; return a >= 768 ? a - 1024 : a; };
        check(to.empty(), "ring: no copy where none reaches the layer");
        e.regs[4] = 480; video.WideRing(e, to);
        check(to.size() == 1 && x() == -32 && to[0].regs[0] == 0 && to[0].object == mk5widescreen::kRingCopy && video.wide_ring == 1, "ring: the copy a length to the left, whole, no object's");
        to.clear(); e.fixed = false; e.regs[1] = 0; video.WideRing(e, to); check(to.size() == 1 && to[0].regs[0] == 5 && !to[0].object, "ring: an uncut part keeps its skip");
        to.clear(); e.object = 0x9999; video.WideRing(e, to); check(to.empty(), "ring: a part of no ring has no copy");
    }
    {   // a drop of blood is past the Pit's bridge once its last row is below the front edge; nothing else is, and in no other arena
        Rig v(program, graphics, true, 0); auto& video = *v.video; std::array<uint16_t, 18> r{}; r[8] = 5 << 8; v.Hold(5, Mk5LiveVideo::kBloodPalette); video.lip = {221, 0};
        const auto past = [&](unsigned row) { r[5] = uint16_t(row); return video.Past(r, 10); };
        check(!past(207) && !past(211) && past(212) && past(218), "pit: the drop past the bridge's edge"); check(!past(250), "pit: a drop above the screen"); check(!past(256 + 218), "pit: no bridge on the other page");
        v.Hold(5, Mk5LiveVideo::kBridgePalette); check(!past(218), "pit: only blood is hidden");
    }
    {   // the Throne Room's host off the arcade's screen: only the wide walk draws him, and his pose is told all the same (he did not clap with the fight at an end)
        Rig v(program, graphics, true, 0); auto& video = *v.video; v.Present(); v.Hold(5, Mk5LiveVideo::kHostPalette);
        const auto put = [&](uint32_t bit, uint32_t value) { v.memory.ram[(bit - 0x01000000) / 16] = uint16_t(value); v.memory.ram[(bit + 16 - 0x01000000) / 16] = uint16_t(value >> 16); };
        put(v.cpu.a[15], 0xffc7a1a0); v.memory.ram[(0x01051190 - 0x01000000) / 16] = 5; video.WidePalettes(video.wide_palettes);
        const auto draw = [&](uint32_t source, unsigned page) {
            auto& r = video.shadow_regs; r.fill(0); source += 0x02000000; r[2] = uint16_t(source); r[3] = uint16_t(source >> 16); r[4] = 0x3c0; r[5] = uint16_t(page << 8); r[6] = r[7] = 8; r[8] = 5 << 8; r[15] = 32;
            return video.ShadowWrite(0xffc79b40, 1, 0xe002); };
        check(draw(Mk5LiveVideo::kHostClaps[1], 0) && video.Host(0) == 14 && video.Host(1) == -1, "crowd: the host claps in the margin");
        check(draw(Mk5LiveVideo::kHost + 2 * Mk5LiveVideo::kHostStep, 1) && video.Host(1) == 8 && video.Host(0) == 14, "crowd: the host's head in the margin");
        v.Hold(5, Mk5LiveVideo::kBridgePalette); video.WidePalettes(video.wide_palettes); check(draw(Mk5LiveVideo::kHostClaps[0], 0) && video.Host(0) == 14, "crowd: another palette is not the host");
    }
    {   // under the life bars the scenery is the column's own, from above and below, each to the middle; never the neighbour's
        constexpr unsigned w = 400, h = 254; std::vector<uint32_t> shown(w * h, 0x00112233u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kAir * 17));
        for (unsigned y = 20; y < h; ++y) for (unsigned x = 100; x < 120; ++x) { mask[y * w + x] = uint8_t(mk5art::kColumn * 17); shown[y * w + x] = 0x00445566u; }
        for (unsigned y = 10; y < 30; ++y) for (unsigned x = 50; x < 200; ++x) { mask[y * w + x] = 0; shown[y * w + x] = 0x00ff0000u; }   // the bar
        mk5art::Frame f; f.arena = mk5look::Arena::palace; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, work);
        const auto& stage = work.dressing.stage; const auto is = [&](unsigned x, unsigned y, unsigned kind, uint32_t rgb) { return stage.kinds[y * w + x] == (kind | mk5stage::kStageFront) && stage.colours[y * w + x] == rgb; };
        bool own = true; for (unsigned x = 50; x < 200; ++x) for (unsigned y = 10; y < 30; ++y) { const bool column = x >= 100 && x < 120 && y >= 20; own &= is(x, y, column ? unsigned(mk5art::kColumn) : unsigned(mk5art::kAir), column ? 0x00445566u : 0x00112233u); }
        check(own, "art: the scenery under the life bars is the column's own");
    }
    std::cout << "PASS MK1 Remastered stage looks: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL MK1 Remastered stage looks: " << e.what() << '\n';
    return 1;
}
