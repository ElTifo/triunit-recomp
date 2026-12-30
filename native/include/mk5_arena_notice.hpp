#pragma once
#include "mk5_stage_bicubic.hpp"
#include "mk5_training.hpp"
#include <chrono>
#include <string_view>

namespace mk5stage {
// The renderer decides once per session. Only the game thread owns the overlay and its timer.
class ArenaNotice {
    using Clock = std::chrono::steady_clock;
    bool enabled;
    Clock::time_point until{};

    static void Paint(std::vector<uint32_t>& out,unsigned w,unsigned h){
        using mk5training::detail::fill;
        // Five pixels per row, A to Z. The message also works before any game fonts are available.
        static constexpr uint8_t letters[][7]={
            {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},{30,17,17,17,17,17,30},
            {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{15,16,16,23,17,17,15},{17,17,17,31,17,17,17},
            {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
            {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
            {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
            {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
            {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}};
        constexpr std::string_view title="GPU PERFORMANCE LIMIT", detail="USING ARCADE ARENAS FOR THIS SESSION";
        constexpr uint32_t amber=0xffffc54au;
        constexpr int width=int(detail.size())*6+34;
        const int x=(int(w)-width)/2,y=int(h)-36;
        if(out.empty())out.resize(size_t(w)*h);
        fill(out,w,h,x,y,width,26,0xec101116u);
        fill(out,w,h,x,y,2,26,amber);
        for(int i=0;i<13;++i)fill(out,w,h,x+14-i/2,y+6+i,1+2*(i/2),1,amber);
        fill(out,w,h,x+14,y+10,1,5,0xff101116u);
        fill(out,w,h,x+14,y+16,1,1,0xff101116u);
        const auto line=[&](std::string_view text,int top,uint32_t color){
            int left=x+27;
            for(char c:text){
                if(c>='A'&&c<='Z')for(int row=0;row<7;++row)
                    mk5training::detail::bits(out,w,h,left,top+row,letters[c-'A'][row],5,1,color);
                left+=6;
            }
        };
        line(title,y+4,amber);
        line(detail,y+15,0xffffffffu);
    }
public:
    explicit ArenaNotice(bool requested):enabled(requested){}
    void Draw(std::vector<uint32_t>& out,unsigned w,unsigned h,Clock::time_point now={}){
        if(!enabled||!gpu_slow.load(std::memory_order_relaxed))return;
        if(now==Clock::time_point{})now=Clock::now();
        if(until==Clock::time_point{})until=now+std::chrono::seconds(8);
        if(now>=until){enabled=false;return;}
        Paint(out,w,h);
    }
};
}
