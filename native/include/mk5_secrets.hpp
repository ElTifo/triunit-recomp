#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "mk5_controls.hpp"
#include "mk5_secret_costume.hpp"
#include "../launcher/launcher_legal.hpp"

// Remastered only. The arcade's seven IDs still index all of its fighter tables.
namespace mk5secret {
constexpr unsigned Base = 4, First = 8;
constexpr uint32_t Fighter[2] = {0x01051290,0x01051570}, State[2] = {0x01051200,0x010514e0};
using namespace mk5controls;
constexpr Action green[] = {LowPunch,LowKick,LowPunch,HighPunch,LowPunch,LowKick,LowKick};
constexpr Action red[] = {Up,Up,Down,Down,Left,Right,Left,Right,Start};
constexpr uint32_t key(Action a){return 1u<<a;}

// The hidden opponent already has a victory title in this revision.
template<class Read> char letter(Choice c,unsigned i,Read byte){
    if(c==Green && i<7)return char(byte(0xffcac920+8*i));
    if(c==Red && i<5)return mklauncher::redFighterName[i];
    return ' ';
}
struct Player {
    Choice cursor = Normal, picked = Normal;
    unsigned progress = 0, hold = 0, target = 7, origin = 0, changing = 0;
    uint32_t previous = 0, consume = 0, confirm = 0;
    bool choosing = false;
    template<class A> friend void Fields(A& a, Player& v){
        a(v.cursor,v.picked,v.progress,v.hold,v.target,v.origin,v.changing,v.previous,v.consume,v.confirm,v.choosing);
    }
};
struct Session {
    std::array<Player,2> side{};
    unsigned unlocked = 0;
    std::array<unsigned,2> breaking{};
    template<class A> friend void Fields(A& a, Session& v){a(v.side,v.unlocked,v.breaking);}
    bool open(Choice c) const {return (unlocked & unsigned(c)) != 0;}
    Choice visible(unsigned p) const {
        const auto& s=side[p];
        return s.choosing ? (open(s.cursor)?s.cursor:Normal) : s.picked;
    }
    bool active() const{return side[0].picked || side[1].picked;}
    void credits(){
        for(auto& s:side)s=Player{}; // keep the session's unlocks
    }
    // Rev 5.0 ladder position 8. A human challenger and a later transformation
    // can both use the same fighter ID, but neither is the ladder's mirror.
    Choice mirror(unsigned p,const std::vector<uint16_t>& ram) const {
        const auto word=[&](unsigned at){return ram[(at-0x01000000u)/16];};
        return !side[p].picked && side[1-p].picked && !word(State[p]) && word(State[1-p])==1 &&
               word(0x01051a10)==8 && word(Fighter[0])==Base && word(Fighter[1])==Base
               ? side[1-p].picked : Normal;
    }
    Choice contestant(unsigned p,const std::vector<uint16_t>& ram) const {
        return side[p].picked ? side[p].picked : mirror(p,ram);
    }
    Choice mirrorPalette(uint32_t palette,const std::vector<uint16_t>& ram) const {
        const auto pick=palette==RedPalette?Green:palette==GreenPalette?Red:Normal;
        return pick && (mirror(0,ram)==pick || mirror(1,ram)==pick) ? pick : Normal;
    }
    bool costume(uint32_t palette,const std::vector<uint16_t>& ram) const {
        const auto pick=palette==GreenPalette?Green:palette==RedPalette?Red:Normal;
        return pick && (visible(0)==pick || visible(1)==pick || mirrorPalette(palette,ram));
    }
    bool silent(uint32_t slot) const {
        for(unsigned p=0;p<2;++p)
            if(slot==Fighter[p])return side[p].choosing && open(side[p].cursor);
        return false;
    }
    // The two ninjas share the casting pose. The ice routine indexes the
    // projectile, release sound, timing and flight task by the caster's ID.
    static bool iceIndex(uint32_t pc,uint32_t table){
        if(pc==0xffda6770)return true; // ID inherited by the new projectile
        if(pc==0xffce49c0)return table==0xffda8e30;
        return pc==0xffce4950 && (table==0xffda6410 || table==0xffda5e90 ||
               table==0xffda64a0 || table==0xffda5fb0 || table==0xffda5f20);
    }
    // Called at the cabinet poll, never by the window or a render pass. Only fresh presses count.
    uint32_t input(unsigned p,unsigned mode,unsigned state,unsigned who,uint32_t held){
        auto& s=side[p];
        s.consume &= held;
        const uint32_t edge=held & ~s.previous & ~key(Coin);
        s.previous=held;
        if(mode!=4 || state!=3 || who>6){
            if(s.choosing){
                if((state==4 || (mode==13 && state==1)) && who==Base && open(s.cursor))s.picked=s.cursor;
                else s.cursor=Normal;
                s.choosing=false;s.progress=s.hold=s.confirm=0;s.target=7;
            }
            if(state==0 || mode==1)s.picked=s.cursor=Normal;
            return held & ~s.consume;
        }
        if(!s.choosing){s.choosing=true;s.cursor=s.picked=Normal;s.changing=0;}
        // The cabinet draws the previous actor for two more frames after
        // changing its slot. Do not expose that actor under the new cursor.
        if(s.target==who){s.target=7;s.changing=3;}
        else if(s.changing)--s.changing;
        const auto go=[&](unsigned to){s.origin=who;s.target=who==to?7:to;s.confirm=0;};
        if(!s.cursor){
            if(s.target!=7)return (held&key(Coin)) | key(who>=4?Left:Right);
            if((who==0 && edge==key(Down)) || (who==2 && edge==key(Left)))s.cursor=Green;
            if((who==6 && edge==key(Down)) || (who==4 && edge==key(Right)))s.cursor=Red;
            if(!s.cursor)return held & ~s.consume;
            s.consume|=edge;go(Base);
        }else{
            const bool left=s.cursor==Green;
            const bool locked=!open(s.cursor);
            bool exitUp=false;
            if(!locked)s.progress=0;
            if(locked && edge){
                const auto* code=left?green:red;
                const unsigned length=left?std::size(green):std::size(red);
                // Retain the longest suffix that is also a prefix after a missed press.
                unsigned n=s.progress+1;
                for(;n;--n){
                    if(edge!=key(code[n-1]))continue;
                    unsigned i=0;while(i+1<n && code[i]==code[s.progress+1-n+i])++i;
                    if(i+1==n)break;
                }
                s.progress=n;s.consume|=edge;
                if(n==length){unlocked|=unsigned(s.cursor);breaking[s.cursor-1]=1;s.progress=0;}
            }
            if(locked && !left && s.progress==1 && (held&key(Up)))exitUp=++s.hold>=24;
            else s.hold=0;
            if(exitUp || (!s.progress && (edge==key(Up) || edge==key(left?Right:Left)))){
                go(exitUp || edge==key(Up)?(left?0:6):(left?2:4));
                s.cursor=Normal;s.progress=s.hold=0;s.consume|=held&15;
            }else if(!locked){
                const unsigned buttons=held & ~s.consume & (key(HighPunch)|key(HighKick)|key(LowPunch)|key(LowKick)|key(Block));
                if(buttons)s.confirm=buttons;
            }
        }
        if(s.target!=7)return (held&key(Coin)) | key(who>=4?Left:Right);
        const auto send=s.confirm;s.confirm=0;
        return (held & key(Coin)) | send;
    }
    template<class Word> uint32_t poll(uint32_t in,Word word){
        const unsigned mode=word(0x01051190);
        for(auto& age:breaking)if(age && (mode!=4 || ++age>26))age=0;
        for(unsigned p=0;p<2;++p){
            const auto mask=[&](uint32_t buttons){return ~shared(p?0:buttons,p?buttons:0,~0u,false);};
            unsigned held=0;
            for(unsigned i=0;i<Count;++i)if(~in&mask(1u<<i))held|=1u<<i;
            const auto out=input(p,mode,word(State[p]),word(Fighter[p]),held);
            in=(in|mask(held)) & ~mask(out);
        }
        return in;
    }
    // View of the authenticated ROM tables used by an unlocked player. The
    // board, original palette slots and input image remain owned by the runner.
    uint32_t data(uint32_t pc,uint32_t a,unsigned width,uint32_t v,const std::array<uint32_t,16>& regs,
                  const std::vector<uint16_t>& ram,const std::vector<uint8_t>& rom,uint32_t b3) const {
        if(width==32 && (a==0xffc83a20 || a==0xffc83b40 || a==0xfff4cf80 || a==0xffc83c80 || a==0xffc83dc0)){
            const auto index=(regs[13]+32-0x01000000u)/16;
            const unsigned id=index<ram.size()?ram[index]:0;
            if(id==1 || id==2){
                const auto pick=visible(id-1);
                if(pick==Green)v=GreenPalette;
                else if(pick==Red)v=RedPalette;
                else if(auto other=mirror(id-1,ram))v=other==Green?RedPalette:GreenPalette;
                else if(visible(2-id)==Red)v=0xffe9bb80;
            }
        }
        // Slot 63 is the shared specular highlight on cloth, skin and bone.
        const auto palette=a>=RedPalette?RedPalette:GreenPalette;
        if((width==16 || width==32) && a+width>palette+35*16 && a<=palette+64*16 && costume(palette,ram)){
            const auto other=mirrorPalette(palette,ram);
            for(unsigned bit=0;bit<width;bit+=16){
                const unsigned at=a+bit;
                if(at<palette+35*16 || at>palette+64*16)continue;
                if(at==palette+64*16)v=(v&~(0xffffu<<bit))|(0x7fffu<<bit);
                else if(other){
                    // The unused costume slot carries the same fabric, one shade darker.
                    const auto src=(other==Green?GreenPalette:RedPalette)+(at-palette);
                    const auto i=(src-0xff800000u)/8;
                    const unsigned c=rom[i]|(rom[i+1]<<8);
                    v=(v&~(0xffffu<<bit))|(mirrorShade(other==Red?dye(Red,c):c)<<bit);
                }
                else if(palette==RedPalette)v=(v&~(0xffffu<<bit))|(dye(Red,(v>>bit)&0xffff)<<bit);
            }
        }
        // The ladder and Test Your Might can reuse the two selection palette
        // slots. Keep the base costume separate even in a two-player challenge.
        constexpr unsigned slots[]={0xffdb9d70,0xffdba590};
        const unsigned mode=ram[(0x01051190-0x01000000u)/16];
        if((mode==7 || mode==9) && active()){
            if(mode==7 && width==32 && v==0xffea1510 && (pc==0xffdccbe0 || (pc==0xffdd02c0 && regs[6]==0x75))){
                const unsigned player=pc==0xffdccbe0 ? unsigned(regs[2]>200) : unsigned(!side[0].picked);
                const auto pick=side[player].picked;
                if(pick)v=slots[pick-1];
            }
            // FFDBB930 / FFDBBF20 set B3 to the side before building the
            // multipart actor. Only its costume descriptor uses this pointer.
            if(mode==9 && pc==0xffc83250 && width==32 && a==0xfff9cf00 && b3<2 && side[b3].picked)
                v=slots[side[b3].picked-1];
            for(unsigned k=0;k<2;++k)if((width==16 || width==32) && a>=slots[k]+16 && a<=slots[k]+65*16-width){
                v=0;
                for(unsigned bit=0;bit<width;bit+=16){
                    const unsigned pen=(a+bit-slots[k])/16-1;
                    const auto colour=[&](uint32_t palette){
                        const unsigned off=(palette-0xff800000u)/8+2*(pen+1);
                        return rom[off]|(unsigned(rom[off+1])<<8);
                    };
                    const auto pick=k?Red:Green;
                    if(mode==9)v|=mightDye(pick,colour(0xffea50d0),colour(0xffea54e0))<<bit;
                    else{
                        const auto c=colour(0xffea1510);
                        v|=(cloth(pen)?dye(pick,c):c)<<bit;
                    }
                }
            }
        }
        if(pc==0xffcab0c0 && width==16){
            const unsigned winner=ram[(0x010519e0-0x01000000u)/16];
            if((winner==1 || winner==2) && contestant(winner-1,ram))v=0; // no recorded callout for this label
        }
        if(width==8 && a>=0xffcadd10 && a<=0xffcadd78){
            const unsigned winner=ram[(0x010519e0-0x01000000u)/16];
            if(winner==1 || winner==2){
                const auto pick=contestant(winner-1,ram);
                if(pick){
                    const unsigned length=pick==Green?7:5,index=(a-0xffcadd10)/8;
                    const auto byte=[&](unsigned at){return rom[(at-0xff800000u)/8];};
                    v=index<length?letter(pick,index,byte):byte(a+8*(8-length));
                }
            }
        }
        return v;
    }
    uint32_t delta(unsigned p,unsigned from,uint32_t original) const {
        const auto& s=side[p];
        return s.choosing && s.target<7 ? s.target-from : original;
    }
};
}
