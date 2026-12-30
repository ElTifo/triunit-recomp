#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "mk5_controls.hpp"
#include "../launcher/launcher_legal.hpp"

// Remastered only. The arcade's seven IDs still index all of its fighter tables.
namespace mk5secret {
enum Choice : unsigned { Normal, Green, Red };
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
// Portrait and fighter sheets have different indexed palettes. No skin,
// background or trim colours are chosen by RGB similarity.
constexpr bool cloth(unsigned i){
    return i==42 || i==46 || (i>=49 && i<=55) || (i>=57 && i<=59);
}
constexpr unsigned dye(Choice pick,unsigned colour){
    const unsigned bright=colour>>10&31, shine=(colour&31)>>1;
    return pick==Red ? (bright<<10)|(shine*33) : (bright<<5)|(shine*1025);
}
constexpr uint32_t GreenPalette=0xffc83e60,RedPalette=0xffc852b0;
// Rev 5.0 graphics bit addresses, after bank selection. Only the head
// components use the costume ramp as bone shading, never the hood in hand.
constexpr bool skull(uint32_t source){
    return source==0x15df130 || source==0x15e8de4 || source==0x15efae0;
}
constexpr unsigned bone(unsigned pen){
    switch(pen){
    case 34:return 15;
    case 35:return 16;
    case 36:return 17;
    case 39:return 18;
    case 47:return 19;
    case 60:return 63;
    default:return pen;
    }
}
// Warm edge pixels share the arm ramp. Only replace isolated flecks
// surrounded by indexed cloth, using the closest local cloth shade.
template<class Sample>
unsigned fabric(unsigned pen,int x,int y,int w,int h,Sample sample){
    if(pen<28 || pen>33)return pen;
    unsigned threads=0,skin=0,total=0;
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        if((!dx && !dy) || x+dx<0 || y+dy<0 || x+dx>=w || y+dy>=h)continue;
        const unsigned n=sample(x+dx,y+dy);
        if(n>=34 && n<63){++threads;total+=n;}
        else if(n>=20 && n<=33)++skin;
    }
    return threads>=4 && skin<=1 ? (total+threads/2)/threads : pen;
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
    bool costume(uint32_t palette) const {
        const auto pick=palette==GreenPalette?Green:palette==RedPalette?Red:Normal;
        return pick && (visible(0)==pick || visible(1)==pick);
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
                  const std::vector<uint16_t>& ram,const std::vector<uint8_t>& rom) const {
        if(width==32 && (a==0xffc83a20 || a==0xffc83b40 || a==0xfff4cf80 || a==0xffc83c80 || a==0xffc83dc0)){
            const auto index=(regs[13]+32-0x01000000u)/16;
            const unsigned id=index<ram.size()?ram[index]:0;
            if(id==1 || id==2){
                const auto pick=visible(id-1);
                if(pick==Green)v=GreenPalette;
                else if(pick==Red)v=RedPalette;
                else if(visible(2-id)==Red)v=0xffe9bb80;
            }
        }
        // Slot 63 is the shared specular highlight on cloth, skin and bone.
        const auto palette=a>=RedPalette?RedPalette:GreenPalette;
        if((width==16 || width==32) && a+width>palette+35*16 && a<=palette+64*16 && costume(palette)){
            for(unsigned bit=0;bit<width;bit+=16){
                const unsigned at=a+bit;
                if(at<palette+35*16 || at>palette+64*16)continue;
                if(at==palette+64*16)v=(v&~(0xffffu<<bit))|(0x7fffu<<bit);
                else if(palette==RedPalette)v=(v&~(0xffffu<<bit))|(dye(Red,(v>>bit)&0xffff)<<bit);
            }
        }
        // Mode 7 never uses the selection's two confirmed ninja palettes.
        // Give the player cards their own slots so the opponent can stay yellow.
        if(ram[(0x01051190-0x01000000u)/16]==7 && active()){
            constexpr unsigned faces[]={0xffdb9d70,0xffdba590};
            if(width==32 && v==0xffea1510 && (pc==0xffdccbe0 || (pc==0xffdd02c0 && regs[6]==0x75))){
                const unsigned player=pc==0xffdccbe0 ? unsigned(regs[2]>200) : unsigned(!side[0].picked);
                const auto pick=side[player].picked;
                if(pick)v=faces[pick-1];
            }
            for(unsigned k=0;k<2;++k)if((width==16 || width==32) && a>faces[k] && a+width<=faces[k]+65*16){
                v=0;
                for(unsigned bit=0;bit<width;bit+=16){
                    const unsigned pen=(a+bit-faces[k])/16-1;
                    const unsigned off=(0xffea1510-0xff800000u)/8+2*(pen+1);
                    const unsigned c=rom[off]|(unsigned(rom[off+1])<<8);
                    v|=(cloth(pen)?dye(k?Red:Green,c):c)<<bit;
                }
            }
        }
        if(pc==0xffcab0c0 && width==16){
            const unsigned winner=ram[(0x010519e0-0x01000000u)/16];
            if((winner==1 || winner==2) && side[winner-1].picked)v=0; // no recorded callout for this label
        }
        if(width==8 && a>=0xffcadd10 && a<=0xffcadd78){
            const unsigned winner=ram[(0x010519e0-0x01000000u)/16];
            if(winner==1 || winner==2){
                const auto pick=side[winner-1].picked;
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
