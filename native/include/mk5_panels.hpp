#pragma once
#include "mk5_select.hpp"

// Remastered. Identify the material by the palette in use, never by the RGB of a face or a fixed rectangle.
// Mode 7 on the fcr tape: the moving tower (450), versus (2280), versus with the medal (6240).
namespace mk5panels {
enum Kind : uint8_t { Keep, Photo, Wall, Inset, Bevel, Number, Medal, Font, Blue };
// L5.0 picture tables at ffdeac10 (profiles) and ffde9080 (two pages per fighter).
// Each photograph uses four successive palettes after its four-word header. Both layouts
// use the same two stone palettes as the ranking, which has no such photograph.
inline constexpr uint32_t kReflections[]={0xf9de9b,0xb89382,0xbacdff,0xdfad71,0xda7730,0x88bfea,0xb9bf9a};
inline constexpr uint32_t kBronze=0xe7b065;
struct Frame {
    std::array<Kind,128> slot{};
    bool tower=false,story=false;
    uint32_t rim=kBronze;
    int light=0;
    explicit operator bool() const { return light!=0; }
    Kind Of(uint16_t pen) const {
        const Kind k=slot[pen>>8&127];
        return k==Font ? (!story && (pen&255)==(tower?2:11)?Blue:Keep) : k;
    }
};

template<class Pointer,class Rom,class Ram>
Frame Read(unsigned mode,Pointer pointer,Rom rom,Ram ram) {
    Frame f;
    std::array<uint32_t,128> palettes;
    unsigned wall=0;
    for(unsigned s=0;s<f.slot.size();++s){
        const uint32_t p=palettes[s]=pointer(s);
        if(!p)continue;
        auto& k=f.slot[s];
        switch(p){
        case mk5select::kStone: f.tower=true; wall=s; k=Wall; break;
        case 0xffe969f0: wall=s; k=Wall; break;
        case 0xffe96ea0: case 0xffe95fb0: k=Inset; break;
        case 0xffe96520: k=Bevel; break;
        case 0xffe96230: k=Number; break;
        case 0xffea9d50: k=Medal; break;
        case 0xffe9f870: k=Font; break;
        case 0xffea2550: case 0xffea2960: k=Photo; break;
        default:
            if(mode==7)for(unsigned i=0;i<mk5select::kMedal;++i)
                if(p==mk5select::kFacts[i].palette || p==mk5select::kFacts[i].picked)k=Photo;
        }
    }
    if(f.slot[wall]!=Wall || std::find(f.slot.begin(),f.slot.end(),Inset)==f.slot.end())return {};
    if(f.tower){
        for(bool ending:{false,true})for(unsigned i=0;i<(ending?14u:7u);++i){
            const uint32_t entry=(ending?0xffde9080:0xffdeac10)+32*i;
            const uint32_t first=(uint32_t(rom(entry)) | uint32_t(rom(entry+16))<<16)+64;
            for(unsigned s=0;s<f.slot.size();++s){
                const uint32_t offset=palettes[s]-first;
                if(offset>3*0x410u || offset%0x410u)continue;
                f.slot[s]=Photo; f.story=true;
                if(ending)f.rim=kReflections[i/2];
            }
        }
        if(f.story)f.tower=false;
    }
    if(!f.story && mode!=7)return {};
    // The rim follows the wall's fade, including the last dark frames.
    const uint32_t palette=palettes[wall];
    const auto sum=[](unsigned c){return (c>>10&31)+(c>>5&31)+(c&31);};
    unsigned full=0,now=0;
    for(unsigned i=0,n=std::min(64u,unsigned(rom(palette)));i<n;++i){
        full+=sum(rom(palette+16+16*i)); now+=sum(ram(wall*256+i));
    }
    if(full)f.light=int(std::min(256u,now*256/full));
    return f;
}

inline uint32_t Rgb(int r,int g,int b) {
    const auto byte=[](int v){return uint32_t(std::clamp(v,0,255));};
    return byte(r)<<16 | byte(g)<<8 | byte(b);
}

// The original cut edges supply the relief. The narrow lip lies on the stone outside the photograph.
inline void Finish(const Frame& f,const std::vector<uint8_t>& mask,unsigned w,unsigned h,
                   std::vector<uint32_t>& pixels,uint32_t* under,uint32_t* backdrop,uint32_t* behind) {
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const size_t i=size_t(y)*w+x;
        const auto k=mask[i];
        if(k==Keep || k==Photo)continue;
        const auto c=pixels[i];
        const int r=c>>16&255,g=c>>8&255,b=c&255;
        uint32_t out;
        if(k==Blue){
            if(r || g || !b)continue;
            out=Rgb(b/5,b*7/16,b);
        }else if(k==Medal){
            out=Rgb(r*9/8,g*9/8,b*17/16);
        }else{
            const bool lit=(x+1<w && mask[i+1]==Photo) || (y+1<h && mask[i+w]==Photo);
            const bool shade=(x && mask[i-1]==Photo) || (y && mask[i-w]==Photo);
            if(lit || shade){
                const int l=lit?f.light:f.light*5/8;
                const auto rim=lit?f.rim:kBronze;
                out=Rgb(int(rim>>16)*l/256,int(rim>>8&255)*l/256,int(rim&255)*l/256);
            }else{
                const int v=(r+2*g+b)/4;
                const int light=26-int(28*x/w+38*y/h);
                int level=v*(256+light)/256;
                if(k==Inset){
                    level=(level+62*f.light/256)/2;
                    if(x && y && mask[i-w-1]==Wall)level-=v/4;
                }
                else if(k==Number)level+=v*2/3-25*f.light/256;
                else{
                    level+=(v-96*f.light/256)/2;
                    if(x && y && mask[i-w-1]==Wall && k==Bevel)level-=v/5;
                }
                out=Rgb(level+level/32,level,level+level/64);
            }
        }
        pixels[i]=out;
        if(under && under[i]==c)under[i]=out;
        for(auto* layer:{backdrop,behind})if(layer && (layer[i]&0xffffff)==c)layer[i]=(layer[i]&0xff000000)|out;
    }
}
}
