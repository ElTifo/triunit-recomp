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
} // namespace mk5secret
