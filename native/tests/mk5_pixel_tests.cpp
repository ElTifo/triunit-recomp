#include "mk5_pixel.hpp"
#include <array>
#include <stdexcept>

static void check(bool ok){if(!ok)throw std::runtime_error("TMS34010 pixel contract");}

int main(){
    using namespace mk5pixel;
    // Negative x and y, 32-bit wrap, and conversion with an unwritten pitch.
    check(linear(0xfffffffe,0x3000,0x2000,8)==0xff0);
    check(linear(0x0001ffff,0,0,16)==0xfffffff0u);
    check(linear(0x80008000,0,0x80000000,2)==0xffff0000u);
    uint32_t status=0xf0000030;
    check(!skip(0,0,0,0,status) && status==0xf0000030);
    check(skip(0,0,0,1,status) && status==0xe0000030);
    check(!skip(0xffffffff,0xffffffff,0,2,status) && status==0xe0000030);
    check(skip(0x10000,0xffffffff,0,3,status) && status==0xf0000030);
    unsigned reads=0,writes=0;
    uint32_t word=0xabcd;
    auto read=[&](uint32_t base,unsigned w){check(base==32 && w==16);++reads;return word;};
    auto write=[&](uint32_t base,unsigned w,uint32_t v){check(base==32 && w==16);++writes;word=v;};
    store(47,0x112,8,0,read,write);
    check(reads==1 && writes==1 && word==0x12cd);
    store(36,0x10,4,32,read,write);
    check(reads==1 && writes==1 && word==0x12cd);
    store(32,0xcd,8,(10<<10)|32,read,write);
    check(reads==2 && writes==1 && word==0x12cd);
    store(36,6,4,17<<10,read,write);
    check(reads==3 && writes==2 && word==0x12fd);
    store(47,0x10000,16,32,read,write);
    check(reads==3 && writes==3 && word==0);
    store(63,0xdeadbeefu,32,0,read,[&](uint32_t a,unsigned w,uint32_t v){
        check(a==32 && w==32 && v==0xdeadbeefu);++writes;
    });
    check(writes==4 && reads==3);
    reads=0;
    auto bus=[&](uint32_t at){
        ++reads;
        check(at==(reads==7?48u:32u));
        return at==32?0xabcdu:0x1234u;
    };
    check(load(47,1,bus)==1);
    check(load(47,2,bus)==2);
    check(load(47,4,bus)==10);
    check(load(47,8,bus)==0xab);
    check(load(47,16,bus)==0xabcd);
    check(load(63,32,bus)==0x1234abcd && reads==7);
    struct {uint32_t status=0;std::array<uint32_t,15> b{};} s;
    std::array<uint16_t,32> io{};
    io[21]=8;io[20]=18;io[11]=32;
    s.b[3]=8192;s.b[7]=(127u<<16)|1;
    reads=writes=0;
    auto get=[&](uint32_t at){check(at==reads*8192);++reads;return 0x5432;};
    auto put=[&](uint32_t at,uint16_t value){check(at==writes*8192 && value==0x5432);++writes;};
    bool irq=false;
    auto interrupt=[&](){irq=true;};
    auto cycles=fill_xy(s,io,get,put,interrupt);
    check(cycles==516 && s.status==0x02000000 && !irq);
    check(consume_graphics(s,cycles,139)==139 && cycles==377 && !s.b[2] && s.status==0x02000000);
    check(consume_graphics(s,cycles,395)==377 && !cycles && s.b[2]==(127u<<16) && !s.status);
    check(reads==127 && writes==127);
    s.status=0x00200030;s.b[2]=0;s.b[7]=1u<<16;
    check(!fill_xy(s,io,get,put,interrupt) && s.status==0x00200030 && !s.b[2] && !irq);
    reads=writes=0;s.b[7]|=1;
    cycles=fill_xy(s,io,get,put,interrupt);
    check(consume_graphics(s,cycles,9)==9 && cycles==3 && s.status==0x02200030 && !s.b[2]);
    check(consume_graphics(s,cycles,3)==3 && !cycles && s.status==0x00200030 && s.b[2]==1u<<16);
    check(reads==1 && writes==1 && !irq);
    s.b[0]=0xfffffff0;s.b[1]=16;s.b[7]=2u<<16|1;s.status|=0x02000000;cycles=12;
    check(consume_graphics(s,cycles,5,true)==5 && s.b[0]==0xfffffff0 && s.b[2]==1u<<16);
    check(consume_graphics(s,cycles,9,true)==7 && s.b[0]==16 && s.b[2]==3u<<16 && s.status==0x00200030);
    s.status=0;s.b[7]=(127u<<16)|1;
    io[11]=64;s.b[2]=0;s.b[5]=3u<<16;s.b[6]=12u<<16;
    check(!fill_xy(s,io,get,put,interrupt) && irq && !s.status && s.b[2]==3u<<16 && s.b[7]==(10u<<16|1u));
    check(reads==1 && writes==1);
    check(fill_pixel(13,0x0f,0x5c,0xff)==0x50 && fill_pixel(19,0x30,0x10,0xf0)==0x20);
}
