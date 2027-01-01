#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

// Presentation only. Palette identities from the local attract and campaign captures.
// All light comes from the live pen, so a fade to black never leaves a glowing rim.
namespace mk5finish {
// The arcade draws some of its walls short of the screen: a notch at a side, a piece missing at the top or the bottom,
// black. The row's own stone goes on there, mirrored. kind(x,y): 0 other, 1 black, 2 wall; put(x,y,from column).
template<class Kind,class Put> void Patch(int w,int h,Kind kind,Put put) {
    constexpr int kAcross=20,kDeep=16;
    for(int y=0;y<h;++y)for(const bool right:{false,true}){
        const auto at=[&](int k){return right?w-1-k:k;};
        int gap=0;
        while(gap<=kAcross && kind(at(gap),y)==1)++gap;
        if(!gap || gap>kAcross || kind(at(gap),y)!=2)continue;
        for(int k=0;k<gap;++k){const int from=2*gap-1-k;put(at(k),y,at(kind(at(from),y)==2?from:gap));}
    }
    for(const bool low:{false,true})for(int x=0;x<w;++x){
        const auto row=[&](int k){return low?h-1-k:k;};
        int deep=0;
        while(deep<=kDeep && kind(x,row(deep))==1)++deep;
        if(deep>kDeep)continue;
        for(int k=0;k<deep;++k){
            const int y=row(k);
            int a=x,b=x;
            while(a>=0 && kind(a,y)==1)--a;
            while(b<w && kind(b,y)==1)++b;
            int nearest=2*a+1-x,beyond=2*b-1-x;
            if(x-a>b-x)std::swap(nearest,beyond);
            for(const int from:{nearest,beyond})if(from>=0 && from<w && kind(from,y)==2){put(x,y,from);break;}
        }
    }
}
enum Material : uint8_t { Keep, Title, Brass, Rays, Meter, Ink, Cobalt, Scarlet, Silver, Gold,
                          Basalt, Pewter, Violet, Rim, Door, Type2, Caption, Moon, Shadow, Slate,
                          Steel, Graphite, Ember, Flash, BlueBand, RedBand, Type3, Marble, Brush,
                          Stone, Photo, Bio };
struct Frame {
    std::array<Material,128> slot{};
    unsigned mode=0;
    bool active=false;
    // A framed ending page. Use the picture's own light, never a fighter id or a
    // guessed palette address. Require a continuous recess in the violet wall.
    int left=0,right=0,top=0,bottom=0,warmth=0;
    template<class Colour> void Picture(unsigned w,unsigned h,const uint32_t* pens,Colour colour){
        if((mode!=11 && mode!=1) || w<128 || h<128)return;
        const auto bank=[&](unsigned x,unsigned y){return pens[y*w+x]>>8&127;};
        const auto wall=bank(w/16,h/4);
        if(!wall || (slot[wall]!=Keep && slot[wall]!=Graphite && slot[wall]!=Bio))return;
        const auto violet=colour(pens[h/4*w+w/16]);
        if((violet&255)<=((violet>>8)&255) || (violet&255)<(violet>>16&255))return;
        int l=w/2,r=l,t=h/4,b=t;
        const auto inside=[&](int x,int y){return bank(x,y)!=wall && slot[bank(x,y)]==Keep;};
        while(l && inside(l-1,t))--l;
        while(r<int(w) && inside(r,t))++r;
        if(r-l<int(w/2) || l<4 || r+4>int(w) || std::abs(l+r-int(w))>int(w/12))return;
        while(t && inside(w/2,t-1))--t;
        while(b<int(h) && inside(w/2,b))++b;
        if(t<4 || b-t<int(h/3) || b>int(3*h/4))return;
        int heat=0,light=0;
        for(int y=t;y<b;++y){
            if(bank(l-1,y)!=wall || bank(r,y)!=wall)return;
            for(int x=l;x<r;x+=4){
                if(!inside(x,y))return;
                const uint32_t c=colour(pens[y*w+x]);
                heat+=int(c>>16&255)-int(c&255);
                light+=int(c>>16&255)+int(c&255);
            }
        }
        for(int x=l;x<r;++x)if(bank(x,t-1)!=wall || bank(x,b)!=wall)return;
        left=l;right=r;top=t;bottom=b;
        warmth=std::clamp(heat*128/std::max(1,light),-48,48);
        active=true;slot[wall]=Graphite;
    }

    bool walled() const {return std::any_of(slot.begin(),slot.end(),[](Material m){return m==Stone || m==Graphite;});}
    uint8_t Kind(uint16_t pen,uint32_t colour) const {   // Patch's
        const auto m=slot[pen>>8&127];
        return m==Stone || m==Graphite?2:colour&0xffffff?0:1;   // the black may be a picture's (MK2's endings)
    }

    Material Of(uint16_t pen,unsigned y) const {
        const auto m=slot[pen>>8&127];
        const unsigned p=pen&255;
        if(m==Type2)return p==1 || p==7 || p==12 || p==14?Caption:Keep;
        if(m==Type3)return p>=2 && p<=15?Ink:Keep;
        if(m!=Ink)return m;
        if(mode==3)return y>=67 && y<=180?(p==11?Cobalt:p==14?Silver:Keep):Keep;
        if(mode==14)return y>=52 && y<=119?(p==13?Scarlet:p==12?Gold:Keep):Keep;
        if(mode==11)return p==15?Shadow:p==12?Gold:Keep;
        if(mode==9)return p==10||p==12?Ink:Keep;
        return p==14?Ink:Keep;
    }

    template<class Pen,class Match> void Row(unsigned w,unsigned y,Pen pen,uint32_t* shown,uint32_t* behind,Match same) const {
        // Sample the unmodified neighbours only within the same surface. In particular
        // a scrolling portrait or a glyph can never bleed into the stone beside it.
        uint32_t previous=0;
        for(unsigned x=0;x<w;++x){
            const uint32_t old=shown[x],c=old&0xffffff,prev=previous;
            previous=c;
            const auto k=Of(pen(x),y);
            if(k==Keep || k==Photo)continue;
            // Only the existing shadow beside a live letter. The red face stays untouched.
            if(k==Shadow){
                if(x && !c && (pen(x-1)>>8)==(pen(x)>>8) && ((pen(x-1)&255)==1 || (pen(x-1)&255)==12)){
                    const auto shade=(prev>>16)/10<<16|((prev>>8&255)/14<<8);
                    shown[x]=old|shade;
                    if(behind && same(x))behind[x]|=shade;
                }
                continue;
            }
            if(!c)continue;
            const int r=c>>16,g=c>>8&255,b=c&255;
            const int light=32-int(36*x/w+46*y/254);
            const auto byte=[](int a){return uint32_t(std::clamp(a,0,255));};
            const auto rgb=[&](int a,int d,int e){return byte(a)<<16|byte(d)<<8|byte(e);};
            const auto scale=[&](int q){return rgb(r*q/256,g*q/256,b*q/256);};
            uint32_t out=c;
            switch(k){
            case Title:
                if(r>2*g && g<r/8)out=rgb(r*(218+light)/256,r/42,r/16);
                else if(r>g && g>b)out=rgb(r*9/8,g*(292+light)/256,b+g/10);
                else out=scale(272+light);
                break;
            case Brass:out=rgb(r*(309+light)/256,g*(248+light)/256,b*(177+light)/256);break;
            case Slate:{
                const bool a=x && Of(pen(x-1),y)==k,d=x+1<w && Of(pen(x+1),y)==k;
                const auto luma=[](uint32_t v){return int((v>>16&255)+2*(v>>8&255)+(v&255))/4;};
                int v=(2*luma(c)+luma(a?prev:c)+luma(d?shown[x+1]:c))/4;
                v=v*(224+light)/256;
                out=rgb(v-v/10,v,v+v/6);
                break;}
            case Rays:if(b>r && b>g)out=scale(187);break;
            case Moon:if(y<=57)out=scale(165+5*std::max(0,int(y)-40));break;
            case Meter:
                if((pen(x)&255)==4)out=rgb(b*7/8,b*15/16,b);
                else if(b>r)out=rgb(r+g/3,g+b/6,b*9/8);
                break;
            case Cobalt:{
                const int q=std::max(0,72-std::abs(int(x)-int(w/2))/2-std::abs(int(y)-120));
                out=rgb(b*q/1024,b*(q+32)/512,b*(146+q+light)/256);
                break;}
            case Scarlet:out=rgb(r*(201+2*light)/256,r/32,r/32);break;
            case Silver:out=rgb(r*(265+light)/256,g*(272+light)/256,b*(285+light)/256);break;
            case Gold:out=rgb(r*9/8,g*(214+light)/256,g/3);break;
            case Ink:out=scale(275);break;
            case Caption:
                if(b>r && b>g)out=rgb(r+b/5,g+b/3,b);
                else if(r==g && g==b)out=rgb(r*7/8,g*15/16,b*9/8);
                else if(mode==11 && r==g && !b)out=rgb(r,g*15/16,r/6);
                else out=scale(272);
                break;
            case Stone:case Basalt:case Pewter:case Door:case Rim:{
                const int v=(r+2*g+b)/4;
                const int q=light+(k==Stone||k==Basalt?211:k==Door?234:296);
                const int shine=v>80?(v-80)/3:0;
                // One pixel of the wall beside the photo or its inset, never over the photo.
                const auto inset=[&](uint16_t p){const auto m=slot[p>>8&127];return m==Photo || m==Basalt;};
                if(k==Stone && ((x && inset(pen(x-1))) || (x+1<w && inset(pen(x+1))) ||
                                (y && inset(pen(x,-1))) || (y+1<254 && inset(pen(x,1)))))
                    out=rgb(v*3/2,v*13/8,v*7/4);
                else if(k==Rim && x<w/2)out=rgb(r*q/210,g*q/242,b*q/295);
                else out=rgb(r*q/265+shine,g*q/253+shine,b*q/232+shine);
                break;}
            case Violet:out=rgb(r*19/16+b/12,g*17/16,b*5/4);break;
            case Steel:{
                const int q=232+light+((y*13)&7)+(mode==1 && y>=33 && y<46?64:0);
                out=rgb(r*q/265,g*q/252,b*q/232);
                break;}
            case Bio:case Graphite:{
                const int edge=right?std::max({left-int(x),int(x)-right+1,top-int(y),int(y)-bottom+1}):0;
                const int reflected=edge>0 && edge<=4?warmth*(5-edge):0;
                const int relief=k==Bio?(x==128 || y==12?110:0):(r+g+b>360?70:0);
                const int q=209+light+relief+(edge==1?90:0);
                out=rgb(r*(q+reflected)/256,g*q/256,b*(q-reflected)/232);
                break;}
            case Marble:
                if(r>g*2 || (r>g && g>b*2))out=rgb(r*9/8,g*(300+light)/256,b+g/8);
                else if(r+g+b>285)out=rgb(r,g*17/16,b*9/8);
                break;
            case Brush:out=rgb(r*5/4,g*6/5,b*9/8);break;
            case Ember:out=rgb(r*(302+light)/256,g*(267+light)/256,b*(213+light)/256);break;
            case Flash:out=scale(290-130*x/w);break;
            case BlueBand:out=rgb(b/22,b/9,b*(182+b/4)/256);break;
            case RedBand:out=rgb(r*(178+r/4)/256,r/18,r/24);break;
            default:break;
            }
            shown[x]=(old&0xff000000)|out;
            if(behind && same(x))behind[x]=(behind[x]&0xff000000)|out;
        }
    }
};

template<class Pointer> Frame Read1(unsigned mode,Pointer pointer) {
    Frame f;
    if(mode!=1 && mode!=3 && mode!=9 && mode!=11 && mode!=14)return f;
    f.mode=mode;
    for(unsigned i=0;i<60;++i){
        const auto p=pointer(i);
        if(mode==1 && p==0xffe9fc70)return {}; // demo fight, including when painted stages are off
        auto& k=f.slot[i];
        if(p==0xffe9f870)k=Ink;
        if(mode==1)switch(p){
        case 0xffb3e020:case 0xffb3e430:case 0xffb3e840:case 0xffb3ec50:k=Title;break;
        case 0xffae2ed0:case 0xffae32e0:case 0xffae36f0:case 0xffae3b00:k=Rays;break;
        }
        if(mode==9 && p==0xffea6350)k=Meter;
        if(mode==9 && p==0xffea9120)k=Moon;
        if(k!=Keep)f.active=true;
    }
    return f;
}

// L3.1. The title, credit and portrait frames have their own banks. In particular
// the mountain runs in mode 7 like a fight, and the door panels slide over a live stage.
template<class Pointer> Frame Read2(unsigned mode,Pointer pointer) {
    Frame f;
    if(mode!=1 && mode!=3 && mode!=7 && mode!=11)return f;
    f.mode=mode;
    bool mountain=false;
    for(unsigned i=0;i<60;++i){
        const auto p=pointer(i);
        auto& k=f.slot[i];
        if(mode==7)switch(p){
        case 0xffac63f0:mountain=true;k=Violet;break;
        case 0xffac6bc0:case 0xffac6800:case 0xffac6fd0:case 0xffac73e0:k=Violet;break;
        case 0xffaeeda0:k=Rim;break;
        }
        if(mode==3)switch(p){
        case 0xffac87b0:case 0xffac8bc0:k=Brass;break;
        case 0xffac93f0:case 0xffac91e0:case 0xffaca070:k=Pewter;break;
        case 0xffac9a30:case 0xffac9b40:case 0xffac9600:case 0xffac8fd0:
        case 0xffac9e60:case 0xffac9710:case 0xffaca180:case 0xffac9820:k=Door;break;
        }
        if(mode==1 || mode==11)switch(p){
        case 0xffac5b30:case 0xffac5d40:case 0xffac5f50:case 0xffac53e0:case 0xffac5930:case 0xffac5720:
        case 0xffaff1d0:case 0xffaff5e0:case 0xffaff9d0:case 0xffb02050:case 0xffb02460:k=Title;break;
        case 0xffaca7e0:k=Stone;break;
        case 0xffacaa30:k=Basalt;break;
        case 0xffacc220:case 0xffacd220:k=Photo;break;
        case 0xffad6ce0:k=Slate;break;
        case 0xffaca920:case 0xffad6ba0:k=Pewter;break;
        case 0xffafe5a0:k=Type2;break;
        }
        if((mode==1 || mode==11) && p>=0x05000000 && p<0x06000000)k=Photo;
        if(k!=Keep && k!=Photo && (k!=Type2 || mode==11))f.active=true;
    }
    if(mode==7 && !mountain)return {};
    return f;
}

// MK3. The emblem and lightning palettes live in graphics space. Their addresses
// are identities only, never read as program words. No portrait or code symbol banks.
template<class Pointer> Frame Read3(unsigned mode,Pointer pointer,const uint32_t* hud=nullptr,unsigned count=0) {
    Frame f;
    if(mode!=1 && mode!=3 && mode!=9 && mode!=10 && mode!=11 && mode!=12 && mode!=19)return f;
    // The endings menu stays in service mode. Both the skyline and the blue panel cross the top band;
    // so does the wall of an ending's picture, which is then the same page as in an ending reached by playing (mode 11).
    bool skyline=false,panel=false;
    f.mode=mode;
    for(unsigned i=0;i<90;++i){
        const auto p=pointer(i);
        // The attract keeps a HUD palette booked on the warning and prologue.
        if(mode==1 && p==0xffcd4980)
            for(unsigned j=0;j<count;++j)if((hud[j]>>8&127)==i)return {};
        if(mode==12 && (p==0xffc53470 || p==0xffc53ab0))
            for(unsigned j=0;j<count;++j)if((hud[j]>>8)==i)return Read3(11,pointer,hud,count);
        auto& k=f.slot[i];
        if(mode==12 && (p==0xfff9c630 || p==0xffc53e00)){
            for(unsigned j=0;j<count;++j)if((hud[j]>>8)==i){
                if(p==0xfff9c630)skyline=true;
                else {panel=true;k=Basalt;}
                break;
            }
        }
        switch(p){
        case 0x05e39210:case 0xffc53670:if(mode==1)k=Marble;break;
        case 0x05eb71d0:if(mode==1)k=Flash;break;
        case 0xff96eb20:if(mode==1)k=BlueBand;break;
        case 0xff940d70:if(mode==10 || mode==19)k=RedBand;break;
        case 0xffc53120:if(mode==1 || mode==9)k=Steel;break;
        case 0xffcd4870:k=Type3;break;
        }
        if(mode==1 || mode==11)switch(p){
        case 0xffc53ab0:k=Bio;break;
        case 0xffc53470:k=Graphite;break;
        case 0xffc53e00:k=Basalt;break;
        }
        if(mode==3)switch(p){
        case 0xffc53250:k=Door;break;
        case 0xffcc7500:k=Ember;break;
        case 0xffc50d60:case 0xffc50540:k=Title;break;
        }
        if(mode==9)switch(p){
        case 0xffcc2180:case 0xffcc2390:case 0xffcc1fc0:k=Pewter;break;
        case 0xffcc4c50:k=Brush;break;
        }
        if(k!=Keep && (mode!=3 || k!=Type3))f.active=true;
    }
    if(mode==12 && !(skyline && panel))return {};
    return f;
}
}
