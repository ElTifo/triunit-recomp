#pragma once
#ifdef _WIN32
#include "mk5_scalefx.hpp"
#endif
#include "mk5_draw_record.hpp"
#include "mk5_stage_art.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_stage_gpu_shader.hpp"
#include "mk5_select_shader.hpp"
#include "mk5_select2_shader.hpp"
#include "mk5_select3_shader.hpp"
#include "mk5_select_sheet.hpp"
#include "mk5_screens_shader.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <future>
#include <string>
#include <thread>
// An MK1 stage painted on the GPU (22/12/2026): the frame's arcade scenery and its kinds (mk5stage::StagePass) become soft
// masks at 4x, then the scene and its floor in HDR and one finished picture, which the presenter shows under the fighters,
// the stains and the HUD. The shaders are compiled apart, from the start of the session: until a stage's are ready, or without
// its picture, the arcade's own scenery shows. Linux and macOS: the same passes in mk5_window_sdl.cpp (paint_stage), their shaders built by
// tools/window/shaders.py from these texts.
namespace mk5stagegpu {
inline constexpr unsigned kWide=534,kHeight=254,kStages=33;static_assert(mk5select::kArena2==mk5stage::kStages3);   // 1..7 MK1's, mk5select::kArena, then mk5stage::kStages2 + mk2art::Stage, mk5stage::kStages3 + mk3art::Stage
// A stage: its shader and what each mk5art::Kind is to it, a nibble a kind: 0 sky, 1 far, 2 trees, 3 temple, 4 floor,
// 5 flags, 6 cloud, 7 moon, 8 and 9 its own two, 10 solid. nullptr: none.
// art: the size of its figures from the ROM (mk5stageart::Build), 0: none.
// floor: how its rows go with the camera: the camera at which the sheet was drawn, its first row and that row's pace (1 at the fighters' feet).
// clean: its art without the mottle (kPrep's Even), its noise softer (CLEAN), so no speckle on its walls: the looks picked on 28/12/2026.
struct Stage{const char* source;uint64_t kinds;float floor[3];unsigned art[2]={};bool clean=false;};
constexpr uint64_t Slots(std::initializer_list<std::pair<unsigned,unsigned>> list){uint64_t v=0xaaaaaaaaaaaaaaaaull;for(const auto& [k,s]:list)v=(v&~(uint64_t(15)<<(4*k)))|uint64_t(s)<<(4*k);return v;}
constexpr uint64_t kLayers=Slots({{1,0},{2,1},{3,2},{4,3},{5,4},{6,5},{7,6},{8,7},{9,8},{10,9}});   // MK2's kinds are the slots, plus one (mk2art::Layer)
inline constexpr Stage kStage[kStages+1]={{},{kCourtyard,Slots({{1,0},{2,1},{4,3},{6,4},{5,5},{9,8},{10,9}}),{366,206,1},{1600,2832},true},{kPalace,Slots({{1,0},{2,1},{3,2},{4,3},{6,4},{5,5},{7,9}}),{407,186,.86f},{1600,1656},true},
    {kPit,Slots({{1,0},{2,1},{13,3},{6,4},{12,6},{11,7}}),{368,204,.95f}},{kThrone,Slots({{1,0},{2,0},{4,1},{15,2},{13,3},{6,4},{9,5},{12,6},{11,7},{5,8},{10,9}}),{507,158,.576f},{1600,2172}},
    {kLair,Slots({{1,0},{7,0},{4,2},{13,3},{8,3},{6,4},{10,5}}),{437,157,.311f}},{kShrine,Slots({{1,0},{2,1},{3,2},{9,3},{6,4},{5,5},{11,7},{10,8}}),{444,190,.86f},{448,80},true},
    {kMight,Slots({{1,0},{11,7},{5,5},{6,4}}),{0,214,1}},{},{},{kDeadPool,kLayers,{393,176,1},{0,0},true},{kTomb,kLayers,{855,203,.75f},{0,0},true},{kWasteland,kLayers,{460,210,.815f},{0,0},true},{kTower,kLayers,{361,183,.75f},{0,0},true},{kForest,kLayers,{452,220,1},{0,0},true},{kArmory,kLayers,{512,192,.688f},{0,0},true},{kPortal,kLayers,{419,212,.75f},{0,0},true},{kKahn,kLayers,{364,212,.82f},{0,0},true},{kPit2,kLayers,{400,210,1},{0,0},true},{kLair2,kLayers,{457,156,.516f}},{},{kSubway,kLayers,{400,169,1},{0,0},true},{kStreet,kLayers,{333,206,.8125f},{0,0},true},{kBank,kLayers,{333,206,.797f},{0,0},true},{kRooftop,kLayers,{333,206,.797f},{0,0},true},{kBalcony,kLayers,{400,180,.679f},{0,0},true},{kBelltower,kLayers,{400,178,.6775f},{0,0},true},{kGraveyard,kLayers,{400,212,.8258f},{0,0},true},{kBridge,kLayers,{400,206,.7988f},{0,0},true},{kSoul,kLayers,{400,212,.8268f},{0,0},true},{kTemple,kLayers,{400,202,.7817f},{0,0},true},{kPit3,kLayers,{400,198,1},{0,0},true},{kBalcony,kLayers,{400,180.25f,.679f},{0,0},true},{kHidden,kLayers,{400,198,1},{0,0},true}};   // the last but one: Noob's Dorfen (its first row tells the shader)
// A stage's figures, from the ROM the game gave (mk5stage::gpu_program); empty: it has none, or the game gave no ROM.
using mk5stageart::Art;
inline Art LoadArt(unsigned arena){return kStage[arena].art[0]&&mk5stage::gpu_program&&mk5stage::gpu_graphics?mk5stageart::Build(arena,{*mk5stage::gpu_program,*mk5stage::gpu_graphics}):Art{};}
inline constexpr unsigned kArtMips=4;
inline constexpr char kPrep[]=R"HLSL(
Texture2D<uint> tKind:register(t9);
int2 at(int2 p){return clamp(p,int2(0,0),int2(SZ)-1);}
uint slot(int2 p){uint k=tKind.Load(int3(at(p),0))&15;return (uKinds[k>>3]>>((k&7)*4))&15;}
struct Prep{float4 a:SV_Target0,b:SV_Target1,c:SV_Target2,d:SV_Target3;};
// For a stage's relief: the logarithm of the art's light; and that light, the third slot's share alone
float2 Light(float3 c,float wall){float l=dot(sat(c),float3(.3,.59,.11));return float2((log(l+.06)+2.82)/2.9,l*wall);}
// A clean stage's digitized art without its mottle, once a frame at the art's own size (Masks reads it for the art): near colours alike are averaged, a dot alone among others goes unless it is a light, an edge is kept; then what stands out of its surroundings a little more, or it would look soft at the screen's size
float4 Even(float4 sp:SV_Position):SV_Target{int2 q=int2(sp.xy);float3 c=tAlb.Load(int3(q,0)).rgb;uint s=slot(q);float3 a=c,g=c;float n=1,m=1,k=9./(.08+.5*dot(c,float3(.3,.59,.11)));
    [loop]for(int y=-2;y<=2;++y)[loop]for(int x=-2;x<=2;++x){int2 r=q+int2(x,y);if((x|y)==0||slot(r)!=s)continue;float3 v=tAlb.Load(int3(at(r),0)).rgb,d=v-c;float w=exp(-dot(int2(x,y),int2(x,y))*.16-dot(d,d)*k);a+=v*w;n+=w;w=exp(-dot(int2(x,y),int2(x,y))*.35);g+=v*w;m+=w;}a=lerp(g/m,a/n,max(sat((n-1)/1.4),sm(.25,.45,dot(c-g/m,float3(.3,.59,.11)))));g=a-g/m;return float4(sat(a+g*.75*sm(.015,.07,length(g))),1);}
float3 Art(int2 q){return tAlb.Load(int3(at(q),0)).rgb;}
// The art between its pixels: Catmull-Rom, held within the four round it, so no halo at an edge
float3 Cubic(int2 b,float2 f){float4 x=float4(f.x*(-.5+f.x*(1-.5*f.x)),1+f.x*f.x*(-2.5+1.5*f.x),f.x*(.5+f.x*(2-1.5*f.x)),f.x*f.x*(-.5+.5*f.x)),y=float4(f.y*(-.5+f.y*(1-.5*f.y)),1+f.y*f.y*(-2.5+1.5*f.y),f.y*(.5+f.y*(2-1.5*f.y)),f.y*f.y*(-.5+.5*f.y));
    float3 c=0,lo=9,hi=0;[loop]for(int j=0;j<4;++j)[loop]for(int i=0;i<4;++i){float3 a=Art(b+int2(i-1,j-1));c+=a*x[i]*y[j];if((i==1||i==2)&&(j==1||j==2)){lo=min(lo,a);hi=max(hi,a);}}return clamp(c,lo,hi);}
Prep Masks(float4 sp:SV_Position){float2 p=(sp.xy/res-uGrid.zw)/uGrid.xy*SZ-.5;int2 b=int2(floor(p));
    // One kind all round (most of the frame): what the sums below give, without them
    uint every=47,any_=0;[loop]for(int v=-2;v<=3;++v)[loop]for(int u=-2;u<=3;++u){uint k=tKind.Load(int3(at(b+int2(u,v)),0))&47;every&=k;any_|=k;}
    [branch]if(every==any_){uint s=slot(b);Prep o;float3 c=0;if(s!=0){{float2 f=p-b;c=Cubic(b,lerp(f,f*f*(3-2*f),.35))/max(uLight,.05);}}
        o.a=float4(sat(c),s==9);o.b=float4(s==0,s==1,s==2,s==3);o.c=float4(s==4,s==5,s==6,s==7);o.d=float4(s==8,(any_&32)!=0,Light(c,s==3));return o;}
    float m[11];[unroll]for(int i=0;i<11;++i)m[i]=0;float shade=0,sum=0,ws=0;float3 col=0,near_=0;float best=1e9;
    [loop]for(int y=-2;y<=3;++y)[loop]for(int x=-2;x<=3;++x){int2 q=b+int2(x,y);float2 d=float2(q)-p;float w=exp(-dot(d,d)/(2*.71*.71));uint raw=tKind.Load(int3(at(q),0));uint s=slot(q);sum+=w;
        [unroll]for(uint i=0;i<11;++i)m[i]+=s==i?w:0;shade+=(raw&32)?w:0;
        if(s!=0){float2 t=sat(1-abs(d));float v=t.x*t.y,r=dot(d,d);[branch]if(v>0||r<best){float3 c=Art(q);col+=c*v;ws+=v;if(r<best){best=r;near_=c;}}}}
    float tot=0;[unroll]for(int j=0;j<11;++j){m[j]=sat((m[j]/sum-.5)*2.6+.5);tot+=m[j];}tot=max(tot,1e-3);
    float3 c=(ws>.02?col/ws:near_)/max(uLight,.05);Prep o;o.a=float4(sat(c),m[9]/tot);o.b=float4(m[0],m[1],m[2],m[3])/tot;o.c=float4(m[4],m[5],m[6],m[7])/tot;o.d=float4(m[8]/tot,sat((shade/sum-.5)*2.6+.5),Light(c,m[3]/tot));return o;}
// The fighters' picture for the wet floors: the 4x one (colour times coverage; an opaque pixel is no fighter's), the 8x over it
float4 Actors(float4 sp:SV_Position):SV_Target{int2 p=int2(sp.xy);float4 f=0;[unroll]for(int i=0;i<4;++i){int2 o=int2(i&1,i>>1);float4 s=tAlb.Load(int3(p*2+o,0));bool mark=s.a*255<1.5||uActors<.5;float4 l=uLarge?tFront.Load(int3(p*4+o*2,0)):0;s=mark?0:s;f+=l+s*(1-l.a);}f/=4;return float4(f.rgb/max(f.a,1e-3),f.a);}
Prep Down4(float4 sp:SV_Position){float2 u=sp.xy/res;Prep o;o.a=tAlb.SampleLevel(S,u,0);o.b=tFront.SampleLevel(S,u,0);o.c=tM0.SampleLevel(S,u,0);o.d=tM1.SampleLevel(S,u,0);return o;}
float4 Down(float4 sp:SV_Position):SV_Target{return tAlb.SampleLevel(S,sp.xy/res,0);}
// For the window's MK1 fighters (mk5crt::shader), from the finished picture (tAlb) and theirs (tFront): the logarithm of the
// light round a column, over most of the picture's height, and how much of a fighter stands just above a place.
float4 Level(float4 sp:SV_Position):SV_Target{float2 u=sp.xy/res;float3 s=0;float n=0,under=0,m=0;
    [loop]for(int j=0;j<10;++j)[loop]for(int i=-8;i<=8;++i){float2 q=float2(u.x+i*.021,.36+j*.064);float w=1-abs(i)/9.;if(q.x<0||q.x>1)continue;
        float3 c=tAlb.SampleLevel(S,q,0).rgb;c=lerp(c/12.92,pow((c+.055)/1.055,2.4),step(.04045,c));s+=w*log(c+.004);n+=w;}
    [loop]for(int y=0;y<6;++y)[loop]for(int x=-6;x<=6;++x){float w=(1-abs(x)/7.)*(1-y/6.5);under+=w*tFront.SampleLevel(S,u+float2(x*1.5,-.5-y*1.625)/SZ,1).a;m+=w;}
    return float4(s/n,under/m);}
)HLSL";
inline unsigned Rung(unsigned size,float rung){return std::max(1u,unsigned(float(size)*rung+.5f));}
// The masks' size: 4x, in whole blocks of its smallest level (the 6th), and one block more: the corner moves within it with the scenery (Constants).
inline constexpr unsigned kGrid=32;
inline unsigned Grid(unsigned size,float rung){return (Rung(size*4,rung)+2*kGrid-1)/kGrid*kGrid;}
// The passes' constants (cbuffer U) but the first two, a pass's own: its target's size.
inline constexpr unsigned kConstants=28;
// The arenas painted here: the stages above and the select screen (mk5_select.hpp), whose passes are its own.
inline constexpr bool Painted(unsigned arena){return (arena<=kStages&&kStage[arena].source)||mk5select::Is(arena)||mk5screens::Is(arena);}
// The painted stages, whose fighters are shown in their light; and the row (0..1) where the shadow at their feet starts, 15 lines over the feet, which goes with the floor (off once it leaves, and in the Pit II once somebody falls).
inline constexpr bool Matched(unsigned arena){return (arena&&arena<mk5select::kArena3)||(arena>mk5stage::kStages2&&arena<=kStages&&!mk5select::Is(arena));}inline constexpr unsigned kLevelWide=134,kLevelHigh=64;
inline constexpr float MatchedAs(bool matched,unsigned arena,bool lights){return !matched?0.f:lights?3.f:arena<=mk5stage::kStages2?1.f:2.f;}   // mk5_crt_shader.hpp's fighters_matched
inline float Ground(const mk5stage::StagePass& s){
    constexpr uint8_t kRows[]{217,225,239,237,238,234,234,233,220,232};const unsigned second=s.arena-mk5stage::kStages2-1;const bool mk2=second<std::size(kRows);   // MK2's floors, each its own; MK3's are one but the Pit 3's walk and the Hidden Portal's bridge
    const float row=mk2?float(kRows[second])/kHeight:s.arena==mk5stage::kStages3+11?205.f/kHeight:s.arena==mk5stage::kStages3+13?199.f/kHeight:s.arena>mk5stage::kStages3?227.f/kHeight:.885f;
    return s.fall<-8||(mk2&&second==8&&(s.strike!=0||s.wall!=0))?2.f:row+float(s.fall)/kHeight;}
inline void Constants(float* c,const mk5stage::StagePass& s,unsigned width,bool actors,bool large,float rung){
    if(mk5select::Is(s.arena)){c[7]=1;const uint32_t eight=large;std::memcpy(c+10,&eight,4);return;}   // the fighters' picture only (Actors)
    if(mk5screens::Is(s.arena)){const int which=int(s.screen);c[2]=float(s.tick)/54.7f;c[3]=float(width)/kWide*2560;std::memcpy(c+4,&which,4);c[5]=s.light;return;}
    const uint64_t kinds=kStage[s.arena].kinds;const uint32_t words[3]={uint32_t(kinds),uint32_t(kinds>>32),uint32_t(large)};
    c[2]=float(s.world);c[3]=float(s.tick)/54.7f;c[4]=float(s.wall);c[5]=s.light;c[6]=s.storm;c[7]=actors?1.f:0.f;std::memcpy(c+8,words,sizeof words);
    c[11]=kStage[s.arena].floor[0];c[12]=s.arena==1||s.arena==4?s.crowd:s.strike;c[13]=float(s.arena==1||s.arena==4?s.seat:s.bolt);c[14]=s.arena==1||s.arena>mk5stage::kStages3?float(s.head):float(s.shape);c[15]=float(s.fall);
    const auto& fl=kStage[s.arena].floor;const float gone=float(s.world)-fl[0],slope=gone*(1-fl[2])/(239-fl[1]);c[16]=gone*fl[2]-slope*fl[1];c[17]=slope;c[18]=float(width);c[19]=float(kHeight);c[20]=float(kWide-width)/2;c[21]=std::log2(rung);c[22]=s.gore?1.f:0.f;c[23]=fl[1];   // the scroll of row y: [16] + [17] y
    const float n=4*rung,gw=float(Grid(width,rung)),gh=float(Grid(kHeight,rung));const auto turn=[](float t){t=std::fmod(t,float(kGrid));return t<0?t+kGrid:t;};
    c[24]=width*n/gw;c[25]=kHeight*n/gh;c[26]=turn(s.world*n)/gw;c[27]=turn(-s.fall*n)/gh;}
// The second stage's constants (StagePass::above): its own shader's, on the first one's masks; and the rows it covers of a picture `high` tall.
inline void ConstantsAbove(float* c,const float* first,const mk5stage::StagePass& s,unsigned width,float rung){
    mk5stage::StagePass a;a.arena=s.above.arena;a.world=s.above.world;a.wall=s.above.wall;a.tick=s.tick;a.light=s.light;a.fade=s.fade;a.fall=s.above.fall;a.strike=float(s.above.strike);a.bolt=s.above.bolt;a.head=s.above.head;a.gore=s.gore;
    Constants(c,a,width,first[7]!=0,false,rung);c[10]=first[10];std::copy(first+24,first+28,c+24);}
inline unsigned Above(const mk5stage::StagePass& s,unsigned high){return s.above.arena?unsigned(std::clamp(s.above.edge,0,int(kHeight)))*high/kHeight:0;}
// A shadow is the scene's own (MK1, MK3: the record names its pixels, a fixed one is a sign's letters; MK2's pens named them): its fighter's layer leaves it out.
inline void TakeShadows(mk5stage::StagePass& stage,std::vector<uint64_t>& opaque_order,const mk5draw::Frame& f){
    if((stage.arena<=mk5stage::kStages2||stage.arena>mk5stage::kStages3)&&f.serial&&f.writer.size()==stage.kinds.size())for(size_t i=0;i<f.writer.size();++i)
        if(f.writer[i]>=mk5draw::kFirst&&f.draws[f.writer[i]-mk5draw::kFirst].cls==mk5draw::Class::shadow&&!f.draws[f.writer[i]-mk5draw::kFirst].fixed)stage.kinds[i]=uint8_t((stage.kinds[i]&~mk5stage::kStageFront)|mk5stage::kStageShadow);
    if(opaque_order.size()==stage.kinds.size())for(size_t i=0;i<stage.kinds.size();++i)if(stage.kinds[i]&mk5stage::kStageShadow)opaque_order[i]=UINT64_MAX;
}
// Scaling is reversible and leaves headroom. Giving up arenas for the session requires a sustained
// overrun of the whole arcade frame (54.7069 Hz) even at minimum scale. Measure only painted frames.
inline constexpr unsigned kLateUs=15000,kFrameBudgetUs=18279,kSlowSeconds=10;
struct Guard{
    using Clock=std::chrono::steady_clock;
    Clock::time_point start{},last{},lastSlow{};
    unsigned frames=0,late=0,streak=0;
    bool Frame(unsigned us,Clock::time_point now){
        using namespace std::chrono;
        // A long GPU pass is evidence, a gap without GPU work is not.
        if(frames&&now-last>microseconds(us)+milliseconds(500))*this={};
        const bool slow=us>kFrameBudgetUs;
        if(slow)lastSlow=now;
        else if(!frames||now-lastSlow>=milliseconds(250)){*this={};return false;}
        if(!frames)start=now;
        else if(now-start>=seconds(1)){
            streak=late*5>=frames*4?streak+1:0;
            start+=seconds(1);
            if(now-start>=seconds(1))start=now; // never count multiple seconds from a single sample
            frames=late=0;
        }
        last=now;++frames;late+=slow;
        return streak>=kSlowSeconds&&slow;
    }
    void Judge(unsigned us,Clock::time_point now){
        if(Frame(us,now)&&!mk5stage::gpu_slow.exchange(true))std::fprintf(stderr,"mk5 stage gpu: too slow here, the arcade's scenery from here on\n");
    }
};
// Before the guard, a weak GPU paints the stage's own passes smaller (rung: the masks', the scene's and the picture's size, of
// the full one), the fighters and the HUD as sharp as before. Ten late frames beyond those in time: down to the rung whose
// pixels fit in kAimUs; 300 in a row that would fit there one rung up (5.5 s): back up. A GPU never late stays at the full size.
inline constexpr float kRungs[]={1,.75f,.5625f,.42f};inline constexpr unsigned kLastRung=unsigned(std::size(kRungs))-1,kAimUs=10000,kStepFrames=10,kCalmFrames=300;
struct Ladder{
    unsigned rung=0,late=0,calm=0,least=0;Guard guard;   // least: the fastest of the late frames counted
    constexpr float At(unsigned us,unsigned to)const{const float r=kRungs[to]/kRungs[rung];return float(us)*r*r;}
    constexpr void Frame(unsigned us){
        if(us>kLateUs){calm=0;if(rung==kLastRung)return;least=late?std::min(least,us):us;if(++late<kStepFrames)return;
            unsigned to=rung+1;while(to<kLastRung&&At(least,to)>kAimUs)++to;rung=to;late=0;return;}
        if(late)--late;
        if(!rung||At(us,rung-1)>kAimUs)calm=0;else if(++calm>=kCalmFrames){--rung;calm=0;}
    }
    void Judge(unsigned us,Guard::Clock::time_point now){
        const bool minimum=rung==kLastRung;
        if(minimum)guard.Judge(us,now);
        Frame(us);
        if(minimum&&rung!=kLastRung)guard={};
    }
    void Judge(unsigned us){Judge(us,rung==kLastRung?Guard::Clock::now():Guard::Clock::time_point{});}
};
// The rung after n frames of a GPU that needs `full` us at the full size, `fixed` of them whatever the size.
constexpr unsigned LadderAt(unsigned full,unsigned fixed,unsigned n,Ladder l={}){for(;n;--n){const float r=kRungs[l.rung];l.Frame(fixed+unsigned(float(full-fixed)*r*r));}return l.rung;}
static_assert(LadderAt(14900,0,3000)==0&&LadderAt(16000,3000,3000)==1&&LadderAt(30000,3000,11)==2&&LadderAt(30000,3000,3000)==2&&LadderAt(90000,3000,11)==3&&LadderAt(90000,3000,3000)==3);
static_assert(LadderAt(5000,1000,3*kCalmFrames,{kLastRung,0,0,0,{}})==0);   // the GPU is free again
#ifdef _WIN32
using Microsoft::WRL::ComPtr;using mk5sfx::barrier;using mk5sfx::buffer;
inline void check(HRESULT hr){if(FAILED(hr))throw std::runtime_error("MK5 stage GPU failure: "+std::to_string(uint32_t(hr)));}
class Pipeline{
    struct Image{ComPtr<ID3D12Resource> at;DXGI_FORMAT format{};unsigned width=0,height=0,mips=0,rtv=0;};
    struct Input{ID3D12Resource* at=nullptr;DXGI_FORMAT format{};unsigned mip=0,mips=1;};
    static constexpr unsigned kSlots=11,kTables=64,kRtvs=160,kArtRtvs=kRtvs+10;
    const unsigned width_=mk5stage::gpu_width;ComPtr<ID3D12Device> device_;ComPtr<ID3D12DescriptorHeap> srv_,rtv_;ComPtr<ID3D12RootSignature> root_;UINT srv_stride_=0,rtv_stride_=0;unsigned table_=0,rtvs_=0;
    ComPtr<ID3D12PipelineState> lattice_,even_,masks_,actors_,down4_,down_hdr_,down_,sheet_down_,level_;
    struct Shaders{ComPtr<ID3D12PipelineState> scene,floor,post;};std::array<Shaders,kStages+1> stage_;Shaders select_,screen_;ComPtr<ID3D12PipelineState> screen_field_;mk5screens::Atlas atlas_;ComPtr<ID3D12Resource> atlas_at_,atlas_upload_;D3D12_PLACED_SUBRESOURCE_FOOTPRINT atlas_from_{};bool atlas_new_=false;unsigned screen_held_=0;ComPtr<ID3D12PipelineState> letters_,bake_;std::atomic<uint64_t> ready_{0};
    struct Plate{Image picture;ComPtr<ID3D12Resource> upload;D3D12_PLACED_SUBRESOURCE_FOOTPRINT from{};enum{none,waiting,copied,ready} is=none;};std::array<Plate,kStages+1> plate_;
    std::vector<std::thread> makers_;std::atomic<bool> stop_{false};
    Image lat_,evened_,prep_[4],fig_,a_,b_,out_,light_,sheet_,text_,rock_,baked_[3];ComPtr<ID3D12Resource> sheet_upload_;D3D12_PLACED_SUBRESOURCE_FOOTPRINT sheet_at_{};
    decltype(mk5select::Screen::sheet) held_{};std::vector<unsigned> parts_;bool stone_=false,lettered_=false;std::array<int,4> cursors_{};   // the select screen: its sheet's parts, those still to be copied, whether baked_ holds its lit stone and text_ its letters
    ComPtr<ID3D12Resource> colours_,kinds_,upload_;D3D12_PLACED_SUBRESOURCE_FOOTPRINT colour_at_{},kind_at_{};bool fresh_=true,pending_=false;unsigned w_=0,h_=0;float rung_=1;
    float constants_[kConstants]{},over_[kConstants]{};ComPtr<ID3D12QueryHeap> clock_;ComPtr<ID3D12Resource> clocked_;UINT64 frequency_=0;bool timed_=false;
    static std::string Text(const Stage& stage){return std::string(stage.clean?"#define CLEAN\n":"")+kLib+kGround+kPrep+(stage.source?std::string(stage.source)+kPasses:std::string());}
    ComPtr<ID3D12PipelineState> Make(const std::string& text,const char* entry,std::initializer_list<DXGI_FORMAT> formats){
        // Some take many seconds the first time: on a thread of its own, behind the game's, and left behind when the window closes.
        struct Job{std::string text;ComPtr<ID3DBlob> code,error;};
        const auto one=[&](const char* name,const char* model){
            const auto job=std::make_shared<Job>(Job{text,{},{}});std::packaged_task<HRESULT()> work([job,name,model]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
                return mk5shader::compile(job->text.data(),job->text.size(),"stage",nullptr,name,model,D3DCOMPILE_OPTIMIZATION_LEVEL3,&job->code,&job->error);});
            auto done=work.get_future();std::thread(std::move(work)).detach();
            while(done.wait_for(std::chrono::milliseconds(20))!=std::future_status::ready)if(stop_)throw std::runtime_error("the window closed");
            const HRESULT hr=done.get();const auto &code=job->code,&error=job->error;
            if(FAILED(hr))throw std::runtime_error(std::string("MK5 stage shader ")+name+": "+(error?std::string(static_cast<const char*>(error->GetBufferPointer()),error->GetBufferSize()):"compile failure"));
            return code;};
        const auto vs=one("VS","vs_5_0"),ps=one(entry,"ps_5_0");D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};d.pRootSignature=root_.Get();d.VS={vs->GetBufferPointer(),vs->GetBufferSize()};d.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        for(auto& t:d.BlendState.RenderTarget)t.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        d.SampleMask=UINT_MAX;d.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;d.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;d.RasterizerState.DepthClipEnable=TRUE;d.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;d.SampleDesc.Count=1;
        for(const auto f:formats)d.RTVFormats[d.NumRenderTargets++]=f;
        ComPtr<ID3D12PipelineState> p;check(device_->CreateGraphicsPipelineState(&d,IID_PPV_ARGS(&p)));return p;}
    static D3D12_RESOURCE_DESC Desc(unsigned w,unsigned h,unsigned mips,DXGI_FORMAT f,D3D12_RESOURCE_FLAGS flags){D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=w;d.Height=h;d.DepthOrArraySize=1;d.MipLevels=UINT16(mips);d.Format=f;d.SampleDesc.Count=1;d.Flags=flags;return d;}
    ComPtr<ID3D12Resource> Texture(const D3D12_RESOURCE_DESC& d,D3D12_RESOURCE_STATES state){D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_DEFAULT;ComPtr<ID3D12Resource> r;check(device_->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r)));return r;}
    void Target(Image& i,unsigned w,unsigned h,unsigned mips,DXGI_FORMAT f){
        const bool made=i.at!=nullptr;i.at=Texture(Desc(w,h,mips,f,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);i.format=f;i.width=w;i.height=h;i.mips=mips;if(!made){i.rtv=rtvs_;rtvs_+=10;}   // ten a target: its mips fit whatever its size becomes
        for(unsigned m=0;m<mips;++m){D3D12_RENDER_TARGET_VIEW_DESC v{};v.Format=f;v.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;v.Texture2D.MipSlice=m;device_->CreateRenderTargetView(i.at.Get(),&v,Rtv(i.rtv+m));}}
    D3D12_CPU_DESCRIPTOR_HANDLE Rtv(unsigned k)const{auto at=rtv_->GetCPUDescriptorHandleForHeapStart();at.ptr+=size_t(k)*rtv_stride_;return at;}
    static Input In(const Image& i){return {i.at.Get(),i.format,0,i.mips};}
    static Input In(const Image& i,unsigned mip){return {i.at.Get(),i.format,mip,1};}
    // A stage's figures into a texture of its own and an upload buffer, which the stage's first frame copies (on a maker's thread: its targets' descriptors are apart).
    void MakePlate(unsigned arena,const Art& a){
        constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM;auto& p=plate_[arena];const auto d=Desc(a.width,a.height,kArtMips,rgba,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET),one=Desc(a.width,a.height,1,rgba,D3D12_RESOURCE_FLAG_NONE);UINT64 bytes=0;device_->GetCopyableFootprints(&one,0,1,0,&p.from,nullptr,nullptr,&bytes);
        unsigned nth=0;for(unsigned k=1;k<arena;++k)nth+=kStage[k].art[0]!=0;
        p.upload=buffer(device_.Get(),bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);unsigned char* to=nullptr;const D3D12_RANGE none{};check(p.upload->Map(0,&none,reinterpret_cast<void**>(&to)));
        for(unsigned y=0;y<a.height;++y)std::memcpy(to+p.from.Offset+size_t(y)*p.from.Footprint.RowPitch,a.rgba.data()+size_t(y)*a.width*4,size_t(a.width)*4);
        p.upload->Unmap(0,nullptr);p.picture={Texture(d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),rgba,a.width,a.height,kArtMips,kArtRtvs+nth*kArtMips};
        for(unsigned m=0;m<kArtMips;++m){D3D12_RENDER_TARGET_VIEW_DESC v{};v.Format=rgba;v.ViewDimension=D3D12_RTV_DIMENSION_TEXTURE2D;v.Texture2D.MipSlice=m;device_->CreateRenderTargetView(p.picture.at.Get(),&v,Rtv(p.picture.rtv+m));}
        p.is=Plate::waiting;}
    // One full-target draw: a mip of each target, its inputs in t0..t10.
    void Pass(ID3D12GraphicsCommandList* c,ID3D12PipelineState* pipeline,std::initializer_list<const Image*> to,unsigned mip,std::initializer_list<Input> in,ID3D12PipelineState* over=nullptr,unsigned edge=0){   // over: draws the rows before `edge`, with over_
        if(table_==kTables)throw std::logic_error("MK5 stage GPU tables");
        auto cpu=srv_->GetCPUDescriptorHandleForHeapStart();cpu.ptr+=size_t(table_)*kSlots*srv_stride_;auto gpu=srv_->GetGPUDescriptorHandleForHeapStart();gpu.ptr+=UINT64(table_++)*kSlots*srv_stride_;
        auto it=in.begin();for(unsigned k=0;k<kSlots;++k,cpu.ptr+=srv_stride_){const Input i=it!=in.end()?*it++:Input{};D3D12_SHADER_RESOURCE_VIEW_DESC v{};v.Format=i.at?i.format:k==9?DXGI_FORMAT_R8_UINT:DXGI_FORMAT_R8G8B8A8_UNORM;v.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;v.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;v.Texture2D.MostDetailedMip=i.mip;v.Texture2D.MipLevels=i.mips;device_->CreateShaderResourceView(i.at,&v,cpu);}
        D3D12_CPU_DESCRIPTOR_HANDLE rt[4];unsigned n=0;for(const Image* i:to){Turn(c,*i,mip,true);rt[n++]=Rtv(i->rtv+mip);}
        const float w=float(std::max(1u,(*to.begin())->width>>mip)),h=float(std::max(1u,(*to.begin())->height>>mip));constants_[0]=w;constants_[1]=h;
        const D3D12_VIEWPORT v{0,0,w,h,0,1};const D3D12_RECT r{0,LONG(edge),LONG(w),LONG(h)},up{0,0,LONG(w),LONG(edge)};c->RSSetViewports(1,&v);c->RSSetScissorRects(1,&r);c->OMSetRenderTargets(n,rt,FALSE,nullptr);
        c->SetPipelineState(pipeline);c->SetGraphicsRootDescriptorTable(0,gpu);c->SetGraphicsRoot32BitConstants(1,kConstants,constants_,0);if(edge<unsigned(h))c->DrawInstanced(3,1,0,0);
        if(edge){over_[0]=w;over_[1]=h;c->RSSetScissorRects(1,&up);c->SetPipelineState(over);c->SetGraphicsRoot32BitConstants(1,kConstants,over_,0);c->DrawInstanced(3,1,0,0);}
        for(const Image* i:to)Turn(c,*i,mip,false);}
    static void Turn(ID3D12GraphicsCommandList* c,const Image& i,unsigned mip,bool target){D3D12_RESOURCE_BARRIER b{};b.Transition.pResource=i.at.Get();b.Transition.Subresource=mip;
        b.Transition.StateBefore=target?D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE:D3D12_RESOURCE_STATE_RENDER_TARGET;b.Transition.StateAfter=target?D3D12_RESOURCE_STATE_RENDER_TARGET:D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;c->ResourceBarrier(1,&b);}
    void Mips(ID3D12GraphicsCommandList* c,ID3D12PipelineState* p,const Image& i){for(unsigned m=1;m<i.mips;++m)Pass(c,p,{&i},m,{In(i,m-1)});}
public:
    // ready: called with a stage's bit (arena - 1) once it can be drawn, from a thread of this object's.
    template<class Ready> Pipeline(ID3D12Device* device,ID3D12CommandQueue* queue,Ready ready):device_(device){
        srv_stride_=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);rtv_stride_=device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        D3D12_DESCRIPTOR_HEAP_DESC h{};h.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;h.NumDescriptors=kSlots*kTables;h.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;check(device->CreateDescriptorHeap(&h,IID_PPV_ARGS(&srv_)));
        h.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;h.NumDescriptors=kArtRtvs+kStages*kArtMips;h.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_NONE;check(device->CreateDescriptorHeap(&h,IID_PPV_ARGS(&rtv_)));
        D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,kSlots,0,0,0};D3D12_ROOT_PARAMETER p[2]{};p[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;p[0].DescriptorTable={1,&range};p[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        p[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;p[1].Constants={0,0,kConstants};p[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_STATIC_SAMPLER_DESC s[2]{};for(unsigned k=0;k<2;++k){s[k].Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;s[k].AddressU=s[k].AddressV=s[k].AddressW=k?D3D12_TEXTURE_ADDRESS_MODE_WRAP:D3D12_TEXTURE_ADDRESS_MODE_CLAMP;s[k].ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;s[k].MaxLOD=D3D12_FLOAT32_MAX;s[k].ShaderRegister=k;s[k].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;}
        const D3D12_ROOT_SIGNATURE_DESC d{2,p,2,s,D3D12_ROOT_SIGNATURE_FLAG_NONE};ComPtr<ID3DBlob> blob,error;check(D3D12SerializeRootSignature(&d,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error));check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root_)));
        constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM,half=DXGI_FORMAT_R16G16B16A16_FLOAT;
        Target(lat_,1024,1024,1,DXGI_FORMAT_R16_UNORM);Target(evened_,width_,kHeight,1,half);for(auto& i:prep_)Target(i,Grid(width_,1),Grid(kHeight,1),6,rgba);Target(fig_,width_*2,kHeight*2,6,rgba);Target(light_,kLevelWide,kLevelHigh,1,half);
        const auto small=[&](unsigned w,unsigned h2,DXGI_FORMAT f){return Texture(Desc(w,h2,1,f,D3D12_RESOURCE_FLAG_NONE),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);};
        colours_=small(width_,kHeight,DXGI_FORMAT_B8G8R8A8_UNORM);kinds_=small(width_,kHeight,DXGI_FORMAT_R8_UINT);
        const auto cd=colours_->GetDesc(),kd=kinds_->GetDesc();UINT64 a=0,b=0;device->GetCopyableFootprints(&cd,0,1,0,&colour_at_,nullptr,nullptr,&a);a=(a+511)&~UINT64(511);device->GetCopyableFootprints(&kd,0,1,a,&kind_at_,nullptr,nullptr,&b);
        upload_=buffer(device,a+b,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        const D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2,0};check(device->CreateQueryHeap(&q,IID_PPV_ARGS(&clock_)));clocked_=buffer(device,16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);check(queue->GetTimestampFrequency(&frequency_));
        // A failure here leaves the arcade's scenery on, for the session.
        makers_.emplace_back([this,ready]{try{
            const auto text=Text({});lattice_=Make(text,"Lattice",{DXGI_FORMAT_R16_UNORM});even_=Make(text,"Even",{half});masks_=Make(text,"Masks",{rgba,rgba,rgba,rgba});actors_=Make(text,"Actors",{rgba});down4_=Make(text,"Down4",{rgba,rgba,rgba,rgba});down_hdr_=Make(text,"Down",{half});down_=Make(text,"Down",{rgba});sheet_down_=Make(text,"Down",{DXGI_FORMAT_B8G8R8A8_UNORM});level_=Make(text,"Level",{half});
            const auto arrived=[&](unsigned arena){ready_.fetch_or(uint64_t(1)<<(arena-1),std::memory_order_release);ready(uint64_t(1)<<(arena-1));};
            for(const unsigned k:{mk5select::kArena,mk5select::kArena2,mk5select::kArena3})if(mk5stage::Wanted(k)){MakeSelect(k);arrived(k);if(k!=mk5select::kArena){const unsigned screens=k==mk5select::kArena2?mk5screens::kArena2:mk5screens::kArena3;MakeScreens(screens);arrived(screens);}}   // first: a game shows it before any stage; then its other screens
            std::atomic<unsigned> next{1};
            const auto stages=[&]{for(unsigned k;!stop_&&(k=next++)<=kStages;)if(kStage[k].source&&mk5stage::Wanted(k))try{   // a stage that fails stays the arcade's own
                if(kStage[k].art[0]){const Art a=LoadArt(k);if(!a)throw std::runtime_error("the game gave no ROM");MakePlate(k,a);}
                const auto t=Text(kStage[k]);auto& s=stage_[k];s.scene=Make(t,"Scene",{half});s.floor=Make(t,"Floor",{half});s.post=Make(t,"Post",{rgba});arrived(k);
            }catch(const std::exception& e){if(!stop_)std::fprintf(stderr,"mk5 stage gpu: stage %u: %s\n",k,e.what());}};
            std::vector<std::thread> more;for(unsigned n=std::clamp(std::thread::hardware_concurrency()/3,2u,4u);--n;)more.emplace_back(stages);   // several at a time
            stages();for(auto& t:more)t.join();
        }catch(const std::exception& e){if(!stop_)std::fprintf(stderr,"mk5 stage gpu: %s\n",e.what());}});
    }
    void MakeSelect(unsigned arena){
        constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM,half=DXGI_FORMAT_R16G16B16A16_FLOAT;const std::string t=std::string(mk5select::kHead)+(arena==mk5select::kArena2?mk5select::kShader2:arena==mk5select::kArena3?mk5select::kShader3:mk5select::kShader);
        select_.scene=Make(t,"Scene",{half});bake_=Make(t,"Bake",{half,half,half});select_.floor=Make(t,"Floor",{half});letters_=Make(t,"Text",{rgba});select_.post=Make(t,"Post",{rgba});
    }
    void MakeScreens(unsigned arena){
        constexpr auto half=DXGI_FORMAT_R16G16B16A16_FLOAT;const std::string t=mk5screens::kShader;
        screen_field_=Make(t,"Field",{half});screen_.scene=Make(t,"Still",{half});screen_.floor=Make(t,"Mask",{half});screen_.post=Make(t,"Post",{DXGI_FORMAT_R8G8B8A8_UNORM});
        atlas_=mk5screens::Build(arena);
    }
    // The screen's noises, once; its frame as a stage's.
    void UploadScreen(const mk5stage::StagePass& s){
        if(atlas_at_)return;
        if(s.emblem)atlas_.Put(*s.emblem);
        constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM;const auto d=Desc(atlas_.width,atlas_.height,1,bgra,D3D12_RESOURCE_FLAG_NONE);UINT64 bytes=0;device_->GetCopyableFootprints(&d,0,1,0,&atlas_from_,nullptr,nullptr,&bytes);
        atlas_at_=Texture(d,D3D12_RESOURCE_STATE_COPY_DEST);atlas_upload_=buffer(device_.Get(),bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        unsigned char* to=nullptr;D3D12_RANGE none{};check(atlas_upload_->Map(0,&none,reinterpret_cast<void**>(&to)));
        for(unsigned y=0;y<atlas_.height;++y)std::memcpy(to+atlas_from_.Offset+size_t(y)*atlas_from_.Footprint.RowPitch,atlas_.pixels.data()+size_t(y)*atlas_.width,size_t(atlas_.width)*4);
        atlas_upload_->Unmap(0,nullptr);atlas_.pixels={};atlas_new_=true;}
    void DrawScreen(ID3D12GraphicsCommandList* c,const mk5stage::StagePass& s){
        constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM,half=DXGI_FORMAT_R16G16B16A16_FLOAT;
        if(atlas_new_){atlas_new_=false;D3D12_TEXTURE_COPY_LOCATION d{},q{};d.pResource=atlas_at_.Get();d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;q.pResource=atlas_upload_.Get();q.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;q.PlacedFootprint=atlas_from_;
            c->CopyTextureRegion(&d,0,0,0,&q,nullptr);barrier(c,atlas_at_.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);}
        const Input noise{atlas_at_.Get(),bgra},frame{colours_.Get(),bgra};
        if(!rock_.width){const unsigned h=std::min(out_.height,1440u),w=std::max(1u,out_.width*h/out_.height);unsigned mips=1;while(mips<9&&(std::max(w,h)>>mips))++mips;
            Target(rock_,w,h,mips,half);for(auto& i:baked_)Target(i,w,h,1,half);screen_held_=0;}   // the select screen's, which it draws again when it comes
        if(screen_held_!=s.screen){screen_held_=s.screen;stone_=false;Pass(c,screen_field_.Get(),{&rock_},0,{noise});Pass(c,screen_.scene.Get(),{&baked_[0]},0,{noise,{},{},In(rock_,0)});}
        Pass(c,screen_.floor.Get(),{&evened_},0,{noise,frame});
        Pass(c,screen_.post.Get(),{&out_},0,{noise,frame,In(evened_),In(rock_,0),In(baked_[0])});}
    // Its sheet's parts that changed, into the upload buffer. The sheet is made the first time.
    void UploadSheet(const mk5select::Screen& s){
        using namespace mk5select;constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM;
        if(!sheet_.at){const auto& of=*s.layout;Target(sheet_,of.sheet_width,of.sheet_height,5,bgra);const auto d=Desc(of.sheet_width,of.sheet_height,1,bgra,D3D12_RESOURCE_FLAG_NONE);UINT64 bytes=0;device_->GetCopyableFootprints(&d,0,1,0,&sheet_at_,nullptr,nullptr,&bytes);sheet_upload_=buffer(device_.Get(),bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);}
        unsigned char* to=nullptr;D3D12_RANGE none{};check(sheet_upload_->Map(0,&none,reinterpret_cast<void**>(&to)));
        for(unsigned k=0;k<s.sheet.size();++k){const auto& p=s.sheet[k];if(!p||p==held_[k])continue;
            for(unsigned y=0;y<p->height;++y)std::memcpy(to+sheet_at_.Offset+size_t(p->y+y)*sheet_at_.Footprint.RowPitch+size_t(p->x)*4,p->pixels.data()+size_t(y)*p->width,size_t(p->width)*4);
            held_[k]=p;if(std::find(parts_.begin(),parts_.end(),k)==parts_.end())parts_.push_back(k);if(k==s.layout->stone)stone_=false;if(k==2*s.layout->cells)lettered_=false;}
        sheet_upload_->Unmap(0,nullptr);}
    void DrawSelect(ID3D12GraphicsCommandList* c,const mk5stage::StagePass& s,ID3D12Resource* actors,ID3D12Resource* large){
        constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM;
        if(!parts_.empty()){
            D3D12_RESOURCE_BARRIER b{};b.Transition={sheet_.at.Get(),0,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};c->ResourceBarrier(1,&b);
            for(const unsigned k:parts_){const auto& p=*held_[k];D3D12_TEXTURE_COPY_LOCATION d{},q{};d.pResource=sheet_.at.Get();d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;q.pResource=sheet_upload_.Get();q.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;q.PlacedFootprint=sheet_at_;
                const D3D12_BOX box{p.x,p.y,0,p.x+p.width,p.y+p.height,1};c->CopyTextureRegion(&d,p.x,p.y,0,&q,&box);}
            std::swap(b.Transition.StateBefore,b.Transition.StateAfter);c->ResourceBarrier(1,&b);parts_.clear();
            Mips(c,sheet_down_.Get(),sheet_);}
        Pass(c,actors_.Get(),{&fig_},0,{{actors,bgra},{large,bgra}});Mips(c,down_.Get(),fig_);
        mk5select::Constants(constants_,s.select,s.tick,width_);
        const auto draw=[&](ID3D12PipelineState* p,const Image& to){Pass(c,p,{&to},0,{In(sheet_),In(fig_),&to==&text_?Input{}:In(text_),{},&to==&rock_?Input{}:In(rock_),In(baked_[0]),In(baked_[1]),In(baked_[2]),In(lat_)});};
        if(!rock_.width){   // the stone and the light on it as fine as the picture, to 1440 rows
            const unsigned h=std::min(out_.height,1440u),w=std::max(1u,out_.width*h/out_.height);unsigned mips=1;while(mips<9&&(std::max(w,h)>>mips))++mips;
            Target(rock_,w,h,mips,DXGI_FORMAT_R16G16B16A16_FLOAT);for(auto& i:baked_)Target(i,w,h,1,DXGI_FORMAT_R16G16B16A16_FLOAT);}
        const std::array<int,4> cursors{s.select.who[0],s.select.who[1],s.select.state[0],s.select.state[1]};
        if(!stone_){draw(select_.scene.Get(),rock_);Mips(c,down_hdr_.Get(),rock_);Pass(c,bake_.Get(),{&baked_[0],&baked_[1],&baked_[2]},0,{{},{},{},In(rock_),{},{},{},{},In(lat_)});stone_=true;screen_held_=0;}   // rock_ is free after it: each frame's light
        if(!lettered_||cursors!=cursors_){draw(letters_.Get(),text_);lettered_=true;cursors_=cursors;}
        draw(select_.floor.Get(),rock_);Mips(c,down_hdr_.Get(),rock_);draw(select_.post.Get(),out_);}
    ~Pipeline(){stop_=true;for(auto& t:makers_)t.join();}
    Pipeline(const Pipeline&)=delete;Pipeline& operator=(const Pipeline&)=delete;
    bool Ready(unsigned arena)const{return Painted(arena)&&(ready_.load(std::memory_order_acquire)>>(arena-1)&1);}
    // The last painted frame's GPU time, from the scene to its Finish (its submission finished), microseconds; 0: none.
    unsigned Microseconds()const{if(!timed_)return 0;UINT64* t=nullptr;const D3D12_RANGE all{0,16},none{};check(clocked_->Map(0,&all,reinterpret_cast<void**>(&t)));const UINT64 d=t[1]>t[0]?t[1]-t[0]:0;clocked_->Unmap(0,&none);return unsigned(d*1000000/frequency_);}
    ID3D12Resource* Output()const{return out_.at.Get();}
    ID3D12Resource* Light()const{return light_.at.Get();}   // Level's, half floats
    // The frame's scenery into the upload buffer (no submission in flight).
    void Upload(const mk5stage::StagePass& s){
        if(mk5select::Is(s.arena)){UploadSheet(s.select);return;}
        if(mk5screens::Is(s.arena))UploadScreen(s);
        else
        if(auto& p=plate_[s.arena];p.is==Plate::copied){p.upload.Reset();p.is=Plate::ready;}
        unsigned char* to=nullptr;D3D12_RANGE none{};check(upload_->Map(0,&none,reinterpret_cast<void**>(&to)));
        for(unsigned y=0;y<kHeight;++y){std::memcpy(to+colour_at_.Offset+size_t(y)*colour_at_.Footprint.RowPitch,s.colours.data()+size_t(y)*width_,width_*4);std::memcpy(to+kind_at_.Offset+size_t(y)*kind_at_.Footprint.RowPitch,s.kinds.data()+size_t(y)*width_,width_);}
        upload_->Unmap(0,nullptr);pending_=true;}
    // The picture's size on the screen and the ladder's rung: true when the output is a new resource (its view must be made again).
    bool Resize(unsigned w,unsigned h,float rung){
        if(out_.at&&w_==w&&h_==h&&rung_==rung)return false;
        if(rung_!=rung)for(auto& i:prep_)Target(i,Grid(width_,rung),Grid(kHeight,rung),6,DXGI_FORMAT_R8G8B8A8_UNORM);
        w_=w;h_=h;rung_=rung;w=Rung(w,rung);h=Rung(h,rung);   // the scene no finer than its masks: Post brings it to the output's size
        const unsigned ph=std::min(h,Rung(kHeight*4,rung)),pw=ph==h?w:std::max(1u,w*ph/h);unsigned mips=1;while(mips<9&&(std::max(pw,ph)>>mips))++mips;
        Target(a_,pw,ph,mips,DXGI_FORMAT_R16G16B16A16_FLOAT);Target(b_,pw,ph,mips,DXGI_FORMAT_R16G16B16A16_FLOAT);Target(out_,w,h,1,DXGI_FORMAT_R8G8B8A8_UNORM);Target(text_,w,h,1,DXGI_FORMAT_R8G8B8A8_UNORM);stone_=lettered_=false;
        rock_.width=0;return true;}
    // actors: the 4x picture with coverage in its alpha (scene_base); large: the 8x fighters, or nullptr.
    void Draw(ID3D12GraphicsCommandList* c,const mk5stage::StagePass& s,ID3D12Resource* actors,ID3D12Resource* large){
        c->EndQuery(clock_.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);table_=0;Constants(constants_,s,width_,actors!=nullptr,large!=nullptr,rung_);
        ID3D12DescriptorHeap* heap=srv_.Get();c->SetDescriptorHeaps(1,&heap);c->SetGraphicsRootSignature(root_.Get());c->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        if(fresh_){Pass(c,lattice_.Get(),{&lat_},0,{});fresh_=false;}
        if(mk5select::Is(s.arena)){DrawSelect(c,s,actors,large);return;}
        const auto &st=stage_[mk5screens::Is(s.arena)?0:s.arena],&up=stage_[s.above.arena];if(s.above.arena)ConstantsAbove(over_,constants_,s,width_,rung_);
        if(pending_){pending_=false;const auto copy=[&](ID3D12Resource* to,const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& from){barrier(c,to,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
                D3D12_TEXTURE_COPY_LOCATION d{},q{};d.pResource=to;d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;q.pResource=upload_.Get();q.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;q.PlacedFootprint=from;c->CopyTextureRegion(&d,0,0,0,&q,nullptr);barrier(c,to,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);};
            copy(colours_.Get(),colour_at_);copy(kinds_.Get(),kind_at_);}
        if(mk5screens::Is(s.arena)){DrawScreen(c,s);return;}
        auto& plate=plate_[s.arena];
        if(plate.is==Plate::waiting){D3D12_RESOURCE_BARRIER b{};b.Transition={plate.picture.at.Get(),0,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST};c->ResourceBarrier(1,&b);
            D3D12_TEXTURE_COPY_LOCATION d{},q{};d.pResource=plate.picture.at.Get();d.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;q.pResource=plate.upload.Get();q.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;q.PlacedFootprint=plate.from;c->CopyTextureRegion(&d,0,0,0,&q,nullptr);
            std::swap(b.Transition.StateBefore,b.Transition.StateAfter);c->ResourceBarrier(1,&b);Mips(c,down_.Get(),plate.picture);plate.is=Plate::copied;}
        constexpr auto bgra=DXGI_FORMAT_B8G8R8A8_UNORM;
        const bool clean=kStage[s.arena].clean;const Input art{colours_.Get(),bgra},kinds{kinds_.Get(),DXGI_FORMAT_R8_UINT};
        if(clean)Pass(c,even_.Get(),{&evened_},0,{art,{},{},{},{},{},{},{},{},kinds});
        Pass(c,masks_.Get(),{&prep_[0],&prep_[1],&prep_[2],&prep_[3]},0,{clean?In(evened_):art,{},{},{},{},{},{},{},{},kinds});
        for(unsigned m=1;m<prep_[0].mips;++m)Pass(c,down4_.Get(),{&prep_[0],&prep_[1],&prep_[2],&prep_[3]},m,{In(prep_[0],m-1),In(prep_[1],m-1),In(prep_[2],m-1),In(prep_[3],m-1)});
        Pass(c,actors_.Get(),{&fig_},0,{{actors,bgra},{large,bgra}});Mips(c,down_.Get(),fig_);
        const auto draw=[&](ComPtr<ID3D12PipelineState> Shaders::*p,const Image& to,const Image* a,const Image* b){Pass(c,(st.*p).Get(),{&to},0,{In(prep_[0]),{colours_.Get(),bgra},In(prep_[1]),In(prep_[2]),In(prep_[3]),In(fig_),a?In(*a):Input{},b?In(*b):Input{},In(lat_),{},plate.is?In(plate.picture):Input{}},(up.*p).Get(),Above(s,to.height));};
        draw(&Shaders::scene,a_,nullptr,nullptr);Mips(c,down_hdr_.Get(),a_);draw(&Shaders::floor,b_,&a_,nullptr);Mips(c,down_hdr_.Get(),b_);draw(&Shaders::post,out_,&a_,&b_);
        if(Matched(s.arena))Pass(c,level_.Get(),{&light_},0,{In(out_),In(fig_)});}
    void Finish(ID3D12GraphicsCommandList* c){   // the end of a list with a Draw in it
        c->EndQuery(clock_.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);c->ResolveQueryData(clock_.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,clocked_.Get(),0);timed_=true;}
};
#endif
}  // namespace mk5stagegpu
