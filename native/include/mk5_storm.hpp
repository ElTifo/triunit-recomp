#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace mk5storm {
// One event per lightning burst, regardless of the number of flickers or display refreshes.
struct Storm {
    static constexpr unsigned pit=3, tower=13, forest=14, soul=29; // GPU arena numbers
    static constexpr double frame_seconds=1827925./100000000.;
    unsigned arena=0;
    uint64_t next=0,last=0;
    float Frame(uint64_t frame,unsigned stage,bool fighting) {
        if(!fighting){*this={};return -1;}
        // Count from the round, even if the renderer is still compiling on a cold start.
        if(!next)next=frame+274;
        if(stage!=pit && stage!=tower && stage!=forest && stage!=soul){arena=0;last=0;return -1;}
        if(arena && arena!=stage){last=0;next=frame+274;}
        arena=stage;
        if(frame>=next){
            last=frame;
            // Seven to eleven seconds, long enough for either recording and its delay.
            const uint32_t seed=uint32_t(frame)*2654435761u+stage;
            next=frame+383+((seed>>16)%219);
        }
        return last && frame-last<110 ? float((frame-last)*frame_seconds) : -1.f;
    }
};

struct Thunder {
    std::optional<std::vector<int16_t>> sky,forest;
    unsigned arena=0,fade=0;
    int64_t cursor=0;
    template<class A> void Snapshot(A& a){
        if(a.snapshot)a(arena,cursor,fade);
        else if constexpr(A::reading){arena=0;cursor=0;fade=0;}
    }
    void Frame(const Storm& storm,uint64_t frame){
        if(storm.last && storm.last==frame){
            arena=storm.arena;fade=0;
            cursor=storm.arena==Storm::forest?-53760:-31680; // 1.12 s in the woods, 0.66 s in the Tower and Pit
        }else if(arena && arena!=storm.arena && !fade){
            if(cursor<=0)arena=0;
            else fade=960; // 20 ms when the round ends
        }
    }
    // Stereo at 48 kHz. Add to the board and music before the common peak limiter.
    void Mix(std::array<double,2>& bus,double trim=1.){
        if(!arena)return;
        if(cursor<0){++cursor;return;}
        const auto& wave=arena==Storm::forest?forest:sky;
        if(!wave || uint64_t(cursor)>=wave->size()/2){arena=0;return;}
        const std::size_t i=std::size_t(cursor++)*2;
        const double gain=(arena==Storm::forest?1.65:1.4)*(fade?fade/960.:1.)*trim;
        for(unsigned c=0;c<2;++c)bus[c]+=(*wave)[i+c]*gain;
        if(fade && !--fade)arena=0;
    }
};
}
