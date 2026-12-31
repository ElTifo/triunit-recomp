#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>

// TMS34010 DXYTOL, window checking and WPIXEL (34010ops.hxx and tms34010.cpp).
namespace mk5pixel {
inline uint32_t linear(uint32_t xy,uint32_t offset,uint32_t pitch,unsigned size){
    const unsigned shift=size==2?1:size==4?2:size==8?3:size==16?4:0;
    return offset+uint32_t(int16_t(xy>>16))*pitch+(uint32_t(int16_t(xy))<<shift);
}

inline bool skip(uint32_t xy,uint32_t first,uint32_t last,unsigned mode,uint32_t& status){
    if(!mode)return false;
    const int16_t x=int16_t(xy),y=int16_t(xy>>16);
    const bool outside=x<int16_t(first) || x>int16_t(last) || y<int16_t(first>>16) || y>int16_t(last>>16);
    status=(status&~0x10000000u)|(outside?0x10000000u:0);
    return outside || mode==1;
}

inline uint32_t raster(unsigned op,uint32_t n,uint32_t old,uint32_t mask){
    switch(op){
    case 1:return n&old;
    case 2:return n&~old;
    case 3:return 0;
    case 4:return n|~old;
    case 5:return ~(n^old);
    case 6:return ~old;
    case 7:return ~(n|old);
    case 8:return n|old;
    case 9:return old;
    case 10:return n^old;
    case 11:return ~n&old;
    case 12:return 0xffff;
    case 13:return ~n|old;
    case 14:return ~(n&old);
    case 15:return ~n;
    case 16:return n+old;
    case 17:return n+old>mask?mask:n+old;
    case 18:return old-n;
    case 19:return old>n?old-n:0;
    case 20:return old>n?old:n;
    case 21:return old>n?n:old;
    default:return n;
    }
}

template<class Read>
uint32_t load(uint32_t bit,unsigned size,Read read){
    // TMS34010_RDMEM_DWORD reads the lower word before the upper word.
    if(size==32){
        const uint32_t base=bit&~31u,low=read(base);
        return low|(uint32_t(read(base+16))<<16);
    }
    if(size!=2 && size!=4 && size!=8 && size!=16)size=1;
    return (read(bit&~15u)>>(bit&(16-size)))&((1u<<size)-1);
}

// 34010gfx.hxx FILL uses a positioned word mask. Its op 13 and saturating
// subtract differ from WPIXEL. All other operations agree within the mask.
inline uint16_t fill_pixel(unsigned op,uint16_t color,uint16_t dst,uint16_t mask){
    const uint32_t n=color&mask,old=dst&mask;
    if(op==13)return uint16_t(old&~n);
    if(op==19)return uint16_t(n>old?n-old:0);
    return uint16_t(raster(op,n,old,mask)&mask);
}

// Draw on entry. The CPU consumes the returned time over one or more
// slices, updating DADDR.Y only after the last slice.
template<class State,class IO,class Read,class Write,class Window>
uint32_t fill_xy(State& s,const IO& io,Read read,Write write,Window interrupt){
    const unsigned mode=(io[11]>>6)&3,op=(io[11]>>10)&31;
    const bool transparent=io[11]&32;
    int x=int16_t(s.b[2]),y=int16_t(s.b[2]>>16);
    int dx=int16_t(s.b[7]),dy=int16_t(s.b[7]>>16);
    unsigned setup=8;
    if(mode){
        const int left=std::max(x,int(int16_t(s.b[5]))),top=std::max(y,int(int16_t(s.b[5]>>16)));
        const int right=std::min(x+dx-1,int(int16_t(s.b[6]))),bottom=std::min(y+dy-1,int(int16_t(s.b[6]>>16)));
        const bool moved=left!=x || top!=y,clipped=right-left+1!=dx || bottom-top+1!=dy;
        setup+=3+(clipped?(moved?11:3):(moved?7:0));
        s.status=(s.status&~0x10000000u)|((mode==1 || clipped || moved)?0x10000000u:0);
        x=left;y=top;dx=right-left+1;dy=bottom-top+1;
    }
    if(dx<=0 || dy<=0)return 0;
    const uint32_t xy=uint16_t(x)|(uint32_t(uint16_t(y))<<16);
    if(mode==1){
        s.status&=~0x10000000u;s.b[2]=xy;s.b[7]=uint32_t(dx)|(uint32_t(dy)<<16);
        interrupt();return 0;
    }
    const unsigned size=io[21]&31,bpp=size>=16?16:size>=8?8:size>=4?4:size>=2?2:1,ppw=16/bpp;
    uint32_t address=linear(xy,s.b[4],1u<<(~unsigned(io[20])&31),io[21])&~(bpp-1);
    // Partial counts are computed once, even if the pitch changes the starting bit.
    const unsigned first=(address&15)/bpp;
    const unsigned left=first?std::min(unsigned(dx),ppw-first):0;
    const unsigned full=(dx-left)/ppw,right=(dx-left)%ppw;
    const unsigned words=full+(left!=0)+(right!=0);
    const unsigned cost=(!op || op>21?2:op<=16?4:op==19?6:5)+(transparent?2:0);
    const uint64_t cycles=setup+uint64_t(words)*cost*dy;
    if(cycles>0x7fffffff)throw std::overflow_error("MK5 FILL cycle count");
    const uint16_t mask=uint16_t((1u<<bpp)-1);
    s.status|=0x02000000;
    for(int row=0;row<dy;++row,address+=s.b[3]){
        uint32_t word=address&~15u;
        auto put=[&](unsigned count,uint16_t field,bool fetch){
            uint16_t dst=fetch?read(word):0;
            for(unsigned i=0;i<count;++i,field=uint16_t(unsigned(field)<<bpp)){
                const uint16_t pixel=fill_pixel(op,uint16_t(s.b[9]),dst,field);
                if(!transparent || pixel)dst=uint16_t((dst&~field)|pixel);
            }
            write(word,dst);word+=16;
        };
        if(left)put(left,uint16_t(unsigned(mask)<<(address&15)),true);
        for(unsigned i=0;i<full;++i)put(ppw,mask,op || transparent);
        if(right)put(right,mask,true);
    }
    return uint32_t(cycles);
}

template<class State>
uint32_t consume_graphics(State& s,uint32_t& remaining,uint32_t budget,bool binary=false){
    const uint32_t used=std::min(remaining,budget);
    remaining-=used;
    if(!remaining){
        s.status&=~0x02000000u;
        if(binary)s.b[0]+=(s.b[7]>>16)*s.b[1];
        s.b[2]+=s.b[7]&0xffff0000u;
    }
    return used;
}

template<class Read,class Write>
void store(uint32_t bit,uint32_t data,unsigned size,uint16_t control,Read read,Write write){
    if(size!=2 && size!=4 && size!=8 && size!=16 && size!=32)size=1;
    const unsigned op=(control>>10)&31;
    const bool rop=op && op<=21,transparent=control&0x20;
    const uint32_t mask=0xffffffffu>>(32-size);
    const unsigned width=size==32?32:16;
    const uint32_t base=bit&~(width-1u);
    // Sub-word pixels use a bus read/modify/write. Full words test transparency before truncation.
    if(size<16){
        const unsigned shift=bit&(16-size);
        data&=mask;
        if(transparent && !rop && !data)return;
        const uint32_t word=read(base,width);
        if(rop)data=raster(op,data,(word>>shift)&mask,mask)&mask;
        if(transparent && !data)return;
        data=(word&~(mask<<shift))|(data<<shift);
    }else{
        if(rop)data=raster(op,data,read(base,width),mask);
        if(transparent && !data)return;
        data&=mask;
    }
    write(base,width,data);
}
}
