#pragma once
#include <cstdint>

namespace mk5secret {
enum Choice : unsigned { Normal, Green, Red };

// Portrait and fighter sheets have different indexed palettes. No skin,
// background or trim colours are chosen by RGB similarity.
constexpr bool cloth(unsigned i){
    return i==42 || i==46 || (i>=49 && i<=55) || (i>=57 && i<=59);
}
constexpr unsigned dye(Choice pick,unsigned colour){
    const unsigned bright=colour>>10&31, shine=(colour&31)>>1;
    return pick==Red ? (bright<<10)|(shine*33) : (bright<<5)|(shine*1025);
}
// Test Your Might draws the skin separately. Its two ninja costume palettes
// agree on the neutral trim. Keep those pens and the original highlight ramp.
constexpr unsigned mightDye(Choice pick,unsigned gold,unsigned blue){
    if(gold==blue || pick==Normal)return gold;
    const unsigned peak=gold>>10&31, low=gold&31;
    return pick==Red ? (peak<<10)|(low*33) : (peak<<5)|(low*1025);
}
constexpr uint32_t GreenPalette=0xffc83e60,RedPalette=0xffc852b0;
constexpr unsigned mirrorShade(unsigned rgb){
    const auto dark=[](unsigned channel){return ((channel&31)*7+5)/10;};
    return dark(rgb>>10)<<10 | dark(rgb>>5)<<5 | dark(rgb);
}
// Rev 5.0 graphics bit addresses after bank selection. The jaw and nape
// continue into the torso pieces. Use source coordinates even when flipped.
constexpr bool skull(uint32_t source,unsigned x,unsigned y){
    switch(source){
    case 0x15df130:case 0x15e8de4:case 0x15efae0:return true;
    case 0x15e027c:return y==0 && x>=24 && x<36;
    case 0x15e93fc:return y<8 && x>=21;
    case 0x15f03aa:return y<=10 && x>=14;
    default:return false;
    }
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
// The unmasking and fire poses share gold shades with the bare arms.
// Locate the skin in the unflipped components before repairing cloth flecks.
constexpr bool bareArm(uint32_t source,unsigned x,unsigned y){
    switch(source){
    case 0x15c824c:return x<=4;
    case 0x15c28d0:return x>=31 && y>=2 && y<=6 && x+y>=35;
    case 0x15cad90:return x<10;
    case 0x15cbd8c:return x<9;
    case 0x15cd244:case 0x15cdacc:case 0x15e3d44:return true;
    case 0x15ce030:return x<10 || (x<12 && y<6);
    case 0x15cffb0:return (x>=4 && x<=12 && y<=13) || (x>=13 && x<29 && y<=9);
    case 0x15d19f0:return (x<12 && y<11) || (x>=38 && y>=3 && y<=12) || (x>=35 && y>=18 && y<=20);
    case 0x15d6f0a:return x<12 || (x>=22 && y<10);
    case 0x15d7fea:return x<11 || (x>=38 && y>=19) || (x>=40 && y>=16 && y<19) || (x==42 && y==15);
    case 0x15e027c:return (x<12 && y>=19) || (x>=48 && x<52 && y>=16) || (x>=50 && x<52 && y==15) || (x>=52 && y>=18);
    case 0x15e9b5e:return y>=4 && x<20;
    case 0x15ea81e:return (x<26 && y<6) || (x>=36 && y>=10);
    case 0x15f1334:return y>=10 && y<=22 && (x>=30 || (y>=13 && x>=18));
    default:return false;
    }
}
constexpr unsigned skinShade(unsigned pen){
    // Closest brightness on the original skin ramp. Preserve its existing
    // shades and the shared specular white.
    constexpr unsigned char skin[]={22,24,26,27,28,28,29,29,30,31,30,31,31,31,32,32,32,32,32,33,33,33,32,33,33,33,33,33,33};
    return pen>=34 && pen<63 ? skin[pen-34] : pen;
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
} // namespace mk5secret
