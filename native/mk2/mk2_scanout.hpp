#pragma once
#include "mk2_video.hpp"
#include "mk2_art.hpp"
#include "mk5_storm.hpp"
#include "mk2_doors.hpp"
#include "mk2_select.hpp"
#include "../include/mk5_stage_bicubic.hpp"
#include "../include/mk5_projectiles.hpp"
#include "../include/mk5_hud_pens.hpp"
#include "../include/mk5_finish.hpp"
#include <bitset>
#include <climits>
#include <optional>
#include <utility>

namespace mk2 {
class Scanout {
    unsigned width_=0,height_=0,rows_=0;
    uint64_t frames_=0;
    bool collecting_=false;
    bool remastered_;
    bool scenery_visible_=false;
    bool fighter_capture_started_=false;
    std::bitset<289> display_enabled_;
    std::vector<uint32_t> work_,complete_;
    std::vector<uint32_t> blood_work_,presentation_;
    std::vector<size_t> blood_cover_;
    // The floor of this frame's stains (mk5_blood_shade.hpp): their first covered pens through each line's palette,
    // against their references; stains dim with it at the frame's end (palette fades), never brighten. fighter_blood_: pixels
    // whose actor underlay is a covered stain.
    mk5blood::Shade shade_,frame_shade_;
    std::vector<size_t> fighter_blood_;
    std::vector<uint32_t> backdrop_work_,backdrop_;
    mk5presentation::FighterCapture fighter_work_;
    mk5presentation::FighterFrame fighters_;
    // Widescreen: every VRAM column of each line, the visible ones at the centre, from the shadow pass's wide layer when it
    // runs (BootVideo::EnableWide). Raw colours of the original scanout.
    mk5wide::Audit wide_audit_work_,wide_audit_;   // diagnostics, not state (mk5wide::Layer::debug)
    bool wide_on_=false;std::vector<uint32_t> wide_work_,wide_;uint64_t wide_added_work_=0,wide_added_=0,wide_centre_work_=0,wide_centre_=0;
    int wide_shift_work_=0,wide_shift_=0;bool wide_whole_work_=false,wide_whole_=false,wide_soft_work_=false;   // the frame's window offset; its wide camera is not the arcade's (mk5wide::Layer::whole)
    // Widescreen presentation (Remastered, W3): each wide pixel's arcade column, where its pen is the arcade's own at that
    // column (the world's x = L-56+d; a pixel of a screen-fixed draw, the layer's fixed mark, the HUD's x = L-56), so the
    // Remastered layers of that column apply; kRaw where only the shadow pass has it (margins, fitted planes): its raw
    // colour, as scenery; kBlank on a blanked line. Lower ones: from a save state of before 25/12/2026, shown as kRaw.
    static constexpr int16_t kRaw=-1,kBlank=-2;
    bool wide_present_=false;std::vector<int16_t> wide_source_work_,wide_source_;
    std::vector<uint32_t> wide_blood_work_,wide_blood_;   // the floor stain on a kRaw pixel (0: none), dimmed as the frame's
    std::vector<uint32_t> wide_presentation_,wide_backdrop_;mk5presentation::FighterFrame wide_fighters_;
    // The draw record of the wide frame (mk5_draw_record.hpp), sampled with it; not state (a load drops the frame begun).
    mk5draw::Sampler draw_sampler_;mutable mk5draw::Frame draw_frame_;
    bool look_read_=false;   // the frame's facts are read at its first line (and again after a load)
    // The emissives (mk5look23::kEmitKeys2 and kProjectiles2, HDR ARCADE): the frame's, read under its fight gate (Original
    // too); per pixel, 1 over an emissive pen; the last whole frame's and the layer's (empty: none). Presentation only, not state.
    mk5look23::Emits emit_;std::vector<uint8_t> emissive_work_,emissive_,wide_emit_work_,wide_emit_,wide_emissive_;bool emissive_seen_=false;
    mk5look23::HudFrame hud_;   // the fight's HUD pens (Remastered; mk5look23::ReadHud): bits 1..7 of the mask
    mk5look23::HudFrame screen_;   // a chosen screen's text pens (Remastered; mk5look23::kScreens2): bits 4..7 of the mask
    // The painted stages (mk2_art.hpp): the frame's facts, each pixel's layer and its scenery's arcade colour (the arcade
    // frame's, and the wide layer's own in the margins). Presentation only, not state: a load shows one frame without them.
    std::vector<size_t> stars_;std::vector<mk5gore::Stain> gore_;   // the floor's stains of the frame being collected, then of the last one
    mk2art::Frame art_,art_done_;bool art_on_=false;std::vector<uint8_t> art_work_,art_complete_,wide_art_work_,wide_art_,wide_mask_;
    std::vector<uint32_t> raw_work_,raw_complete_,wide_raw_work_,wide_raw_,wide_under_;mk2art::Work art_cache_;
    // Returns whether a palette names the arena.
    template<class Slot,class Word> bool ReadArt(const BootVideo& video,Slot&& slot,Word&& word,unsigned page,unsigned column){
        using S=mk2art::Stage;const S stage=mk2art::Keyed(slot);
        if(stage==S::none||!(stages>>(unsigned(stage)-1)&1))return stage!=S::none;
        const auto& ram=*video.slot_ram;
        // After a fight the game clears its camera and reloads its palette table while the fight's last page still shows: that page keeps its facts.
        // The Tower's and the Armory's palettes go first, some frames earlier, and the Forest's, the Portal's, Kahn's Arena's, the Pit II's and the Lair's pages break up: from their second frame after the fight.
        const auto mode=ram[(mk2::wide::kMode-0x01000000)/16];const bool left=mode==3,fight=mode==2||mode==5;   // in a fight 0, 0 is a place, no cleared camera: the Portal's left end, in a jump
        bool under=stage==S::pit2&&!left;for(unsigned s=0;under&&s<128;++s)under=slot(s)!=mk2art::kKeys[0].palette;   // the Pit II's bottom: no moon
        if(art_.gpu&&art_.stage==stage&&!under&&((left&&(art_.left||art_.step)&&(stage==S::tower||stage==S::forest||stage==S::armory||stage==S::portal||stage==S::kahn||stage==S::pit2||stage==S::lair))||(!fight&&!ram[(mk2::wide::kCameraX-0x01000000)/16]&&!ram[(mk2::wide::kCameraY-0x01000000)/16]))){++art_.tick;art_.held=art_on_=true;return true;}
        art_.left=left;
        const auto inside=[&](uint32_t p){return p>=0xff800000u&&size_t(p-0xff800000u)/8+2*257<=video.wide_rom->size();};
        mk2art::Read(art_,stage,[&](unsigned s){const uint32_t p=slot(s);return inside(p)?p:0u;},word,[&](unsigned pen){return video.palette_ram[pen];},int(int16_t(ram[(mk2::wide::kCameraX-0x01000000)/16])));
        if(!art_.gpu)return true;
        art_.step=stage==S::pit2?video.ground[page&1].step:0;art_.sway=art_.step?video.ground[page&1].sway:0;
        if(stage==S::forest)art_.shift=mk2art::Moor(art_.cam,(wide_present_?video.wide_stands:video.stands)[page&1],!wide_present_,[&](const mk2art::Stand& b){return wide_present_?int(b.left):((int(b.left)-int(column)+100)&511)-100;});
        return art_on_=true;
    }
    mk5finish::Frame finish_;std::vector<uint8_t> wall_work_;   // wall_work_: Patch's kinds, empty without a wall
    mk2select::Follow select_;   // the select screen, painted by the window (mk2_select.hpp)
    mk5screens::Follow other_;std::shared_ptr<const mk5screens::Shape> emblem_;   // the other screens it paints a background for (mk5_screens.hpp)
    template<class Slot,class Word> void ReadScreen(const BootVideo& video,unsigned mode,Slot&& slot,Word&& word){
        unsigned which=0,fade=256,scenery=0;
        if(remastered_&&video.wide_rom&&video.look_graphics&&(mode==1||mode==10)&&!mk5stage::gpu_slow.load(std::memory_order_relaxed)&&(mk5stage::gpu_stages.load(std::memory_order_relaxed)>>(mk5screens::kArena2-1)&1)){
            bool plain=false,tall=false,plate=false,board=false,slate=false;
            for(unsigned s=0;s<mk2::wide::kPaletteSlots;++s)switch(const uint32_t p=slot(s)){
            case 0:case 0xffafe5a0:break;
            case 0xffaf3130:plain=true;fade=video.PaletteShade(p,s);break;
            case 0xffaf3020:tall=true;break;
            case 0xff853320:case 0xffd3b760:plate=true;break;
            case 0xffad6ba0:board=true;break;
            case 0xffad6ce0:slate=true;break;
            default:++scenery;}
            if(mode==10)which=board&&slate?mk5screens::kInitials:mk5screens::kNone;
            else if(plain&&!scenery&&!board&&!slate)which=plate?mk5screens::kSound:tall?mk5screens::kPresents:mk5screens::kKontinues;
            if(which&&!emblem_)emblem_=mk2select::Emblem(word,*video.look_graphics);
        }
        other_.Read(which,fade);
    }
    void ShowScreen(mk5presentation::FighterFrame& f,const std::vector<uint32_t>& shown){
        if(!other_.See(shown,frames_))return;
        auto& stage=f.dressing.stage;stage={};stage.arena=mk5screens::kArena2;stage.screen=other_.screen;stage.light=float(other_.light)/256;stage.tick=uint32_t(frames_-other_.since);stage.emblem=emblem_;stage.colours=shown;stage.kinds.assign(shown.size(),0);
    }
    void ShowSelect(mk5presentation::FighterFrame& f,const std::vector<uint32_t>& shown,unsigned width){
        if(!select_.See(shown.data(),width,height_))return;
        if(select_.now.light==0)f.layers.clear();
        auto& stage=f.dressing.stage;stage={};stage.arena=mk5select::kArena2;stage.tick=uint32_t(frames_);stage.select=select_.now;stage.colours=shown;stage.kinds.assign(shown.size(),0);
    }
    // Any other screen that shows a stage the window paints: the palettes alone name it, two of them with their own colours still (a stage's others may cycle).
    mk5blood::Slots wet_;   // the page's blood, on a painted stage
    unsigned lone_=0;   // frames in a row with one of a stage's palettes alone
    template<class Slot,class Word> void ReadScene(const BootVideo& video,Slot&& slot,Word&& word){
        const auto own=[&](unsigned s){const uint32_t p=slot(s);return p>=0xff800000u&&size_t(p-0xff800000u)/8+2*257<=video.wide_rom->size()?p:0u;};
        unsigned found=0;const auto stage=mk2art::Named([&](unsigned s){const uint32_t p=own(s);return p&&video.PaletteShade(p,s)!=mk5draw::kNoFade?p:0u;},found);
        lone_=found==1?lone_+1:0;if(stage==mk2art::Stage::none||lone_>3||!(stages>>(unsigned(stage)-1)&1))return;
        const bool same=stage==art_.stage;   // its table is cleared a frame before its page goes: the slots keep what they held
        mk2art::Read(art_,stage,[&](unsigned s){const uint32_t p=own(s);return !p&&same&&!slot(s)?art_.palette[s]:p;},word,[&](unsigned pen){return video.palette_ram[pen];},int(int16_t((*video.slot_ram)[(mk2::wide::kCameraX-0x01000000)/16])));
        art_.left=false;if(!art_.gpu)return;if(lone_)art_.fresh=true;   // a frame or two of a page half drawn: dark
        art_on_=true;
    }
    void ReadFrame(const BootVideo& video,unsigned page,unsigned column){
        look_read_=true;art_on_=false;mode_=0;door_slot_=-1;doors_work_={};emit_={};hud_={};screen_={};wet_={};
        finish_={};
        if(!video.slot_ram)return;
        const auto& ram=*video.slot_ram;
        const auto slot=[&](unsigned s)->uint32_t{const size_t i=(mk2::wide::kPaletteTable+s*mk2::wide::kPaletteEntry-0x01000000)/16;
            return s<mk2::wide::kPaletteSlots&&i+1<ram.size()?ram[i]|uint32_t(ram[i+1])<<16:0;};
        // Only the fight's modes (mk2_widescreen.hpp): the keys stay loaded on the title, the attract and the ending (11,
        // Kahn's death included): there the palettes alone name the stage (ReadScene).
        const size_t at=(mk2::wide::kMode-0x01000000)/16;
        const unsigned mode=at<ram.size()?ram[at]:0;mode_=mode;
        if(remastered_)finish_=mk5finish::Read2(mode,slot);
        if(mode==mk2doors::kMode)for(unsigned s=0;s<mk2::wide::kPaletteSlots;++s)if(slot(s)==mk2::wide::kDoorTrim)door_slot_=int(s);
        const auto word=[&](uint32_t bit){const auto& rom=*video.wide_rom;const size_t at=(bit-0xff800000u)/8;return bit>=0xff800000u&&at+1<rom.size()?uint16_t(rom[at]|rom[at+1]<<8):uint16_t(0);};
        if(remastered_&&video.wide_rom&&!mk5stage::gpu_slow.load(std::memory_order_relaxed)&&(mk5stage::gpu_stages.load(std::memory_order_relaxed)>>(mk5select::kArena2-1)&1))
            select_.Read(mode,[&](uint32_t bit){return unsigned(uint16_t(ram[(bit-0x01000000)/16]));},word,video.look_graphics);
        else select_.now={};
        ReadScreen(video,mode,slot,word);
        if(remastered_&&mode==kAttract){booked_=0;for(unsigned s=0;s<mk2::wide::kPaletteSlots;++s)booked_+=slot(s)!=0;unsigned found=0;named_=mk2art::Named(slot,found)!=mk2art::Stage::none;}
        if(remastered_&&video.wide_rom)if(const auto* k=mk5look23::Screen(mk5look23::kScreens2,mode,slot)){
            screen_=mk5look23::ReadHud(k->rules,k->count,256,2,slot,word,[&](unsigned pen){return video.palette_ram[pen];},mk5look23::kScreenFade2);screen_.low=k->low;}
        if(!mk2::wide::Shifting(mode)&&!(mode<16&&(mk2::wide::kAfterModes>>mode&1))&&mode!=mk2::wide::kStageFinishMode){if(remastered_&&stages&&video.wide_rom)ReadScene(video,slot,word);return;}
        // A projectile's slot lights only while its colours are its ROM palette, exact or faded: the game loads other colours
        // under a stale pointer (09/12: the Battle Plan's portraits, blood specks after a fight).
        emit_=mk5look23::Emissive(mk5look23::kEmitKeys2,mk5look23::kEmitRules2,mk5look23::kProjectiles2,slot,
                                  [&](unsigned s,uint32_t p){return video.PaletteShade(p,s)!=mk5draw::kNoFade;});
        if(!remastered_||!video.wide_rom)return;
        hud_=mk5look23::ReadHud(mk5look23::kHud2,mk5look23::kHudBand2,2,slot,word,[&](unsigned pen){return video.palette_ram[pen];});
        const bool named=stages&&ReadArt(video,slot,word,page,column);
        video.scenery_known=art_on_;
        for(unsigned s=0;s<128;++s)wet_.on[s]=art_on_&&std::find(std::begin(mk5blood::kMk2),std::end(mk5blood::kMk2),slot(s))!=std::end(mk5blood::kMk2);
        if(video.scenery_known)for(unsigned s=0;s<128;++s){const uint8_t k=art_.parts[s*256+1];video.scenery_slots[s]=s==0||(k&&k!=mk2art::kShadeL);}   // slot 0: the page clear's pen
        if(art_on_)emit_.scene={};   // the window's scene says itself where it is lit (mk5_scanout.cpp): not the arcade's sky, moon and lava under it
        art_.wait=mode==unsigned(mk2doors::kMode)&&door_slot_<0;
        if(stages&&!named)ReadScene(video,slot,word);
    }
    void ComposeWide(const mk5gore::Stamp* stamps=nullptr){
        const size_t n=size_t(kWideWidth)*height_;const int move=int(kWideWidth-width_)/2-wide_shift_;
        const bool backdrop=!backdrop_.empty(),fighters=fighters_.serial!=0,fighter_backdrop=fighters&&!fighters_.backdrop.empty();
        // Every pixel of each layer is written below: sized, not cleared.
        wide_presentation_.resize(n);wide_backdrop_.resize(backdrop?n:0);
        auto& f=wide_fighters_;f.serial=fighters_.serial;f.layers.clear();f.dressing.stage.arena=0;
        f.underlay.resize(fighters?n:0);f.backdrop.resize(fighter_backdrop?n:0);f.opaque_order.resize(fighters?n:0);f.covered.resize(fighters?n:0);
        // Plain pointers: the loop's stores cannot move the layers.
        const int16_t* sources=wide_source_.data();const uint32_t *raws=wide_.data(),*bloods=wide_blood_.data(),*shown_from=presentation_.data(),
            *backdrop_from=backdrop_.data(),*underlay_from=fighters_.underlay.data(),*fighter_backdrop_from=fighters_.backdrop.data();
        const uint64_t* order_from=fighters_.opaque_order.data();const uint8_t* covered_from=fighters_.covered.data();
        uint32_t *shown_to=wide_presentation_.data(),*backdrop_to=wide_backdrop_.data(),*underlay_to=f.underlay.data(),*fighter_backdrop_to=f.backdrop.data();
        uint64_t* order_to=f.opaque_order.data();uint8_t* covered_to=f.covered.data();
        // The emissive mask (HDR ARCADE): the arcade frame's by column, the layer's elsewhere; none when neither has one.
        const bool arcade_lit=emissive_.size()==size_t(width_)*height_,layer_lit=wide_emit_.size()==n;
        wide_emissive_.assign(arcade_lit||layer_lit?n:0,0);
        for(size_t y=0;y<height_;++y)for(size_t x=0,line=y*width_;x<kWideWidth;){   // line: the arcade frame's
            const size_t i=y*kWideWidth+x;const int source=sources[i];
            if(source>=0){   // arcade columns in a row (a frame's whole centre, most of the time) are copied as one run
                size_t run=1;while(x+run<kWideWidth&&sources[i+run]==source+int(run))++run;
                const size_t a=line+size_t(source);
                std::copy_n(shown_from+a,run,shown_to+i);if(backdrop)std::copy_n(backdrop_from+a,run,backdrop_to+i);
                if(arcade_lit)std::copy_n(emissive_.data()+a,run,wide_emissive_.data()+i);
                if(fighters){std::copy_n(underlay_from+a,run,underlay_to+i);std::copy_n(order_from+a,run,order_to+i);std::copy_n(covered_from+a,run,covered_to+i);
                    if(fighter_backdrop)std::copy_n(fighter_backdrop_from+a,run,fighter_backdrop_to+i);}
                x+=run;continue;
            }
            const uint32_t raw=raws[i],blood=bloods[i]?frame_shade_.Apply(bloods[i]):0,shown=blood?blood:raw;
            const uint32_t scenery=source!=kBlank&&!blood?(raw&0xffffff)|mk5stage::scenery:0;
            shown_to[i]=shown;if(backdrop)backdrop_to[i]=scenery;if(layer_lit)wide_emissive_[i]=wide_emit_[i]&&!blood;
            if(fighters){underlay_to[i]=shown&0xffffff;order_to[i]=UINT64_MAX;covered_to[i]=0;if(fighter_backdrop)fighter_backdrop_to[i]=scenery;}
            ++x;
        }
        if(backdrop)mk5wide::SeamBackdrop(sources,shown_to,backdrop_to,kWideWidth,height_);
        if(fighter_backdrop)mk5wide::SeamBackdrop(sources,underlay_to,fighter_backdrop_to,kWideWidth,height_);
        if(fighters)for(auto layer:fighters_.layers){layer.x+=move;f.layers.push_back(std::move(layer));}   // the fighters are world
        if(fighters)mk5presentation::ShowBeyond(f,sources,shown_to,move,int(width_),int(kWideWidth),int(height_));
        // What a pose of the select screen has beyond the arcade's sides (BootVideo::SelectScreen) shows in the margins: the wide layer has none of it.
        if(fighters&&(mode_==4||mode_==13))for(const auto& l:f.layers)for(int side=0;side<2;++side){
            constexpr int m=mk5presentation::fighter_margin;const int edge=side?move+int(width_):move,from=side?std::max(edge,l.x-m):std::max(0,l.x-m),
                to=side?std::min(int(kWideWidth),l.x+int(l.width)+m):std::min(edge,l.x+int(l.width)+m);
            if(side?l.x+int(l.width)<=edge+m:l.x>=edge-m)continue;
            for(int y=std::max(0,l.y-m);y<std::min(int(height_),l.y+int(l.height)+m);++y)for(int x=from;x<to;++x){
                const size_t i=size_t(y)*kWideWidth+size_t(x);if(sources[i]>=0)continue;
                order_to[i]=0;const int u=x-l.x,v=y-l.y;
                if(u<0||v<0||u>=int(l.width)||v>=int(l.height))continue;
                if(const uint32_t p=l.pixels[size_t(v)*l.width+size_t(u)])covered_to[i]=1,shown_to[i]=p;
            }
        }
        if(art_done_&&art_complete_.size()==size_t(width_)*height_&&wide_art_.size()==n){   // the painted stage: the layers as the pixels came
            wide_mask_.resize(n);wide_under_.resize(n);
            for(size_t y=0;y<height_;++y)for(size_t x=0,line=y*width_;x<kWideWidth;){
                const size_t i=y*kWideWidth+x;const int source=sources[i];size_t run=1;
                const bool arcade=source>=0;   // copied by runs, as above: arcade columns in a row, or the layer's own pixels
                while(x+run<kWideWidth&&(arcade?sources[i+run]==source+int(run):sources[i+run]<0))++run;
                const size_t a=arcade?line+size_t(source):i;
                std::copy_n((arcade?art_complete_:wide_art_).data()+a,run,wide_mask_.data()+i);std::copy_n((arcade?raw_complete_:wide_raw_).data()+a,run,wide_under_.data()+i);x+=run;
            }
            // Under a fighter or his shadow the layer's own scenery: its planes may stand off the arcade's.
            for(size_t i=0;i<n;++i)if(sources[i]>=0)if(const uint8_t shown=wide_mask_[i]&15;(!shown||shown==mk2art::kShadeL)&&wide_art_[i]>>4){
                wide_mask_[i]=uint8_t(shown|(wide_art_[i]&0xf0));wide_under_[i]=wide_raw_[i];}
            mk2art::Apply(art_done_,{nullptr,nullptr,nullptr,nullptr,wide_mask_.data(),kWideWidth,height_,art_done_.cam+wide_shift_,fighters?f.covered.data():nullptr},wide_under_.data(),art_cache_);
            if(stamps)Bleed(stamps,int(kWideWidth-width_)/2-wide_shift_);
            f.dressing.stage=art_cache_.stage;
        }
    }
    // The stage's floor blood (mk5_gore.hpp). The fight over, the game drops its stains before the page: the last ones stay.
    void Bleed(const mk5gore::Stamp* stamps,int move){
        auto& s=art_cache_.stage;if(!s.arena)return;
        if(art_done_.step){if(const auto& f=wide_present_?wide_fighters_:fighters_;!art_done_.held)mk2art::Splash((wide_present_?wide_presentation_:presentation_).data(),f.serial?f.covered.data():nullptr,art_done_,art_cache_);return;}
        if((art_done_.held&&gore_.empty()))return;
        s.gore=!gore_.empty();if(!s.gore)return;
        auto stains=gore_;for(auto& g:stains)g.x=int16_t(g.x+move);
        mk5gore::Pour(s.colours,unsigned(s.colours.size()/height_),height_,stains,stamps);
    }
    // The continue's doors over the fight's frame (mk2_doors.hpp): each frame after a fight is kept until they come in.
    mk2doors::Doors doors_work_;mk2doors::Picture before_doors_;int door_slot_=-1;unsigned mode_=0;
    void CloseDoors(){
        if(!remastered_||mode_!=unsigned(mk2doors::kMode)){before_doors_={};return;}
        auto& shown=wide_present_?wide_presentation_:presentation_;auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        if(!doors_work_){before_doors_={shown,backdrop,lit,fighters,wide_present_?draw_frame_:mk5draw::Frame{}};return;}
        if(doors_work_==mk2doors::kRest){   // shut: nothing of the fight is seen, nor its page's colour (Kahn's sky) on the lines the doors leave open at the top
            fighters.dressing.stage.arena=0;const size_t W=shown.size()/height_,side=(W-width_)/2;
            for(size_t y=0;y<4;++y){const auto line=shown.begin()+y*W+side;if(!std::all_of(line,line+width_,[&](uint32_t c){return c==*line;}))break;
                std::fill_n(shown.begin()+y*W,W,0xff000000u);if(fighters.serial)std::fill_n(fighters.underlay.begin()+y*W,W,0u);}
            return;}
        if(!before_doors_)return;
        if(before_doors_.record.serial)before_doors_.record.Resolve();
        ++before_doors_.fighters.dressing.stage.tick;   // the painted stage goes on moving
        mk2doors::Picture now{std::move(shown),std::move(backdrop),std::move(lit),std::move(fighters),wide_present_?std::move(draw_frame_):mk5draw::Frame{}};
        if(wide_present_){mk2doors::Close(before_doors_,now,doors_work_,wide_soft_,frames_);draw_frame_=std::move(now.record);}
        else mk2doors::Cover(before_doors_,now,doors_work_,width_,frames_);
        shown=std::move(now.shown);backdrop=std::move(now.backdrop);lit=std::move(now.lit);fighters=std::move(now.fighters);
    }
    // Between two rounds the game shows a page it is still drawing, for a frame (the one after the mode turns 6): half the scenery,
    // narrow, in the arcade's colours; and leaving the last one, the fight's page once more with its palettes' table cleared, so that
    // no stage is named, and somebody's fall under the Pit II's bridge. The frame before stays instead. The stage's first one is dark already (Frame::fresh).
    static constexpr unsigned kRoundMode=6,kEndMode=11;mk2doors::Picture round_;
    void HoldRound(const BootVideo& video){
        if(!remastered_||!video.slot_ram){round_={};return;}
        const unsigned next=(*video.slot_ram)[(mk2::wide::kMode-0x01000000)/16];const bool painted=art_done_&&!art_done_.fresh;
        auto& shown=wide_present_?wide_presentation_:presentation_;auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        const bool bare=!art_done_||(!art_done_.fresh&&!fighters.dressing.stage.arena);   // nothing of a stage on the page
        const size_t from=wide_present_?mk5wide::kWideMargin:0,width=wide_present_?kWideWidth:width_;bool flash=false;
        const bool torn=mode_==mk2::wide::kStageFinishMode&&!art_done_;   // somebody falls off the Pit II: two pages in a row with nothing named
        if(bare&&(art_done_||torn)&&mode_!=kEndMode){   // a finisher's flash, the scenery hidden: one colour over the whole window, not the arcade's moon and soft sides
            const uint32_t plain=shown[size_t(height_/2)*width+width/2]&0xffffff;size_t n=0;   // the moon and its glow are some 6% of it
            for(size_t y=0;y<height_;++y)for(size_t x=from;x<width-from;++x)n+=(shown[y*width+x]&0xffffff)==plain;
            if((flash=n*8>=(width-2*from)*height_*7&&(!fighters.serial||std::find(fighters.covered.begin(),fighters.covered.end(),1)==fighters.covered.end()))){
                std::fill(shown.begin(),shown.end(),plain|0xff000000u);std::fill(backdrop.begin(),backdrop.end(),0u);std::fill(lit.begin(),lit.end(),uint8_t(0));fighters.serial=0;draw_frame_={};}
        }
        if(round_&&mode_!=kEndMode&&(bare?!flash:painted&&(mode_==kRoundMode||mode_==kRoundMode+1))){mk2doors::Picture again;if(torn)again=round_;Again(round_,shown,backdrop,lit,fighters);round_=std::move(again);return;}   // it may be in the next mode by then
        round_={};if(painted&&!bare&&(next==kRoundMode||next==mk2::wide::kStageFinishMode||next!=mode_))round_={shown,backdrop,lit,fighters,wide_present_?draw_frame_:mk5draw::Frame{}};
    }
    // The attract (mode 1) cuts from one page to the next through the arcade's: the old one half wiped, its palettes gone, then the
    // next one's ground alone, a flash of one colour for a frame or two; or the old one whole, in the next fight's palettes. Black
    // instead, as the cut's other frames. A fight's own flash stays: its palettes are still there.
    static constexpr unsigned kAttract=1;enum Cut:uint8_t{kNothing,kPicture,kFight};   // the last page seen whole
    Cut cut_=kNothing;unsigned booked_=0;bool named_=false;   // this frame's palettes: how many, and whether they name a stage
    void CutToBlack(){
        if(!remastered_||mode_!=kAttract){cut_=kNothing;return;}
        if(other_.open){cut_=kPicture;return;}
        auto& shown=wide_present_?wide_presentation_:presentation_;
        const size_t from=wide_present_?mk5wide::kWideMargin:0,width=wide_present_?kWideWidth:width_;
        const bool torn=(cut_==kFight&&!named_)||(cut_&&booked_<=1);bool bare=true;const uint32_t ground=shown[from]&0xffffff;   // the page is wiped from its first line down
        for(size_t y=0;bare&&y<height_;++y)for(size_t x=from;bare&&x<width-from;++x){const uint32_t c=shown[y*width+x]&0xffffff;bare=!c||c==ground;}
        const bool stale=cut_==kPicture&&named_&&!bare;
        if(!torn&&!stale&&(!bare||cut_==kFight)){if(!bare)cut_=named_?kFight:booked_>1?kPicture:kNothing;return;}
        cut_=stale?kFight:kNothing;   // once: a page of one palette alone shows from the next frame on
        if(bare&&!ground)return;   // black already
        auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        std::fill(shown.begin(),shown.end(),0xff000000u);std::fill(backdrop.begin(),backdrop.end(),0u);std::fill(lit.begin(),lit.end(),uint8_t(0));
        fighters.serial=0;fighters.layers.clear();fighters.dressing.stage={};draw_frame_={};
    }
    // Kahn's end (mode 11): he goes through every arena, a white flash before each, then the next one's page of one colour,
    // then its scenery. Three things of the arcade's would show between the painted stages: the flash's soft sides, the
    // page the game is still wiping (a frame of scraps: the one before stays), and the colour of the page (its sky's).
    mk2doors::Picture end_;
    std::tuple<mk2art::Frame,mk2art::Frame,unsigned,mk2select::Follow,mk2doors::Picture,mk2doors::Picture,mk2doors::Picture,Cut> kept_;   // as Fields lists them
    template<class Touched> bool PlainSides(Touched&& touched){
        constexpr size_t W=kWideWidth,M=mk5wide::kWideMargin;if(!remastered_||mode_!=kEndMode)return false;
        const uint32_t plain=wide_work_[size_t(height_/2)*W+M];size_t n=0;if(!(plain&0xffffff))return false;
        for(size_t y=0;y<height_;++y)n+=(wide_work_[y*W+M]==plain)+(wide_work_[(y+1)*W-1-M]==plain);
        if(n*4<size_t(height_)*2*3)return false;
        for(size_t y=0;y<height_;++y)for(size_t k=0;k<M;++k)for(const size_t i:{y*W+k,(y+1)*W-1-k}){wide_work_[i]=plain;touched(i);}
        return true;
    }
    std::vector<std::pair<size_t,size_t>> patched_;   // the frame's pixels that took the wall's own stone, and from where
    void Patch(){
        mk5finish::Patch(int(width_),int(height_),[&](int x,int y){return wall_work_[size_t(y)*width_+size_t(x)];},[&](int x,int y,int from){
            const size_t line=size_t(y)*width_,to=line+size_t(x),a=line+size_t(from);
            patched_.push_back({to,a});blood_work_[to]=blood_work_[a];
            if(!backdrop_work_.empty())backdrop_work_[to]=backdrop_work_[a];
            if(!wide_on_||wide_work_.size()!=size_t(kWideWidth)*height_)return;
            const size_t wide=size_t(y)*kWideWidth+(kWideWidth-width_)/2;
            wide_work_[wide+size_t(x)]=wide_work_[wide+size_t(from)];
            if(wide_present_){wide_source_work_[wide+size_t(x)]=int16_t(from);wide_blood_work_[wide+size_t(x)]=0;}
            if(draw_sampler_.valid)draw_sampler_.Generated(wide+size_t(x));
        });
    }
    void KahnsEnd(){
        if(!remastered_||!stages||mode_!=kEndMode){end_={};return;}
        auto& shown=wide_present_?wide_presentation_:presentation_;auto& backdrop=wide_present_?wide_backdrop_:backdrop_;auto& lit=wide_present_?wide_emissive_:emissive_;auto& fighters=wide_present_?wide_fighters_:fighters_;
        if(art_done_&&fighters.dressing.stage.arena){if(!art_done_.fresh)end_={shown,backdrop,lit,fighters,wide_present_?draw_frame_:mk5draw::Frame{}};else end_={};return;}
        const uint32_t plain=shown[shown.size()/2]&0xffffff;size_t n=0;for(const uint32_t c:shown)n+=(c&0xffffff)==plain;
        if(!plain||n*5<shown.size()*2){if(end_&&n<shown.size()){Again(end_,shown,backdrop,lit,fighters);return;}}
        end_={};if(!mk2art::Painted(mk2art::Stage::kahn))return;
        struct Page{uint32_t was,now;};static constexpr Page pages[]={{0x6b426b,0xa86a4c},{0x182908,0x46180e}};   // Kahn's sky, the Dead Pool's wall
        for(const Page& p:pages){
            const auto swap=[&](std::vector<uint32_t>& v){for(uint32_t& c:v)if((c&0xffffff)==p.was)c=(c&~0xffffffu)|p.now;};
            if(std::find_if(shown.begin(),shown.end(),[&](uint32_t c){return (c&0xffffff)==p.was;})==shown.end())continue;
            swap(shown);swap(backdrop);swap(fighters.underlay);swap(fighters.backdrop);}
    }
    // A kept frame in place of this one.
    template<class A,class B,class C,class D> void Again(mk2doors::Picture& kept,A& shown,B& backdrop,C& lit,D& fighters){
        shown=std::move(kept.shown);backdrop=std::move(kept.backdrop);lit=std::move(kept.lit);fighters=std::move(kept.fighters);if(fighters.serial)fighters.serial=frames_;
        if(draw_frame_.serial&&kept.record.serial){kept.record.serial=draw_frame_.serial;kept.record.contexts=std::move(draw_frame_.contexts);draw_frame_=std::move(kept.record);}
        kept={};
    }
    // Save-state value fields; remastered_ is the edition, checked by the file header.
    template<class A> friend void Fields(A& a,Scanout& s){
        if(a.snapshot)a(s.storm.arena,s.storm.next,s.storm.last);
        else if constexpr(A::reading){s.storm={};s.wall_work_.clear();}
        if(a.snapshot){
            // Run-ahead's, taken between two frames: the pictures, which every frame makes anew before it reads them, stay out
            // (some 10 MB of 24 each way). What one frame leaves the next beyond the save state is in.
            bool within=s.collecting_;a(within);
            auto live=std::tie(s.art_,s.art_done_,s.lone_,s.select_,s.before_doors_,s.round_,s.end_,s.cut_);
            if constexpr(A::reading)live=s.kept_;else s.kept_=live;
            if(!within){
                a(s.width_,s.height_,s.rows_,s.frames_,s.collecting_,s.scenery_visible_,s.fighter_capture_started_,s.shade_,s.frame_shade_);
                if constexpr(A::reading){s.look_read_=false;s.draw_sampler_.valid=false;}
                return;
            }
        }
        auto enabled=s.display_enabled_.to_string();std::vector<uint32_t> old_vents;uint8_t old_look=0;uint16_t old_sky=0;   // the looks' that left on 25/12/2026 (BootVideo::OldLooks)
        a(s.width_,s.height_,s.rows_,s.frames_,s.collecting_,s.scenery_visible_,s.fighter_capture_started_,enabled,
          s.work_,s.complete_,s.blood_work_,s.presentation_,s.blood_cover_,s.backdrop_work_,s.backdrop_,
          s.fighter_work_,s.fighters_,s.shade_,s.frame_shade_,s.fighter_blood_,old_vents,old_look,old_sky);
        if constexpr(A::reading){s.display_enabled_=std::bitset<289>(enabled);s.look_read_=false;if(!a.snapshot)s.cut_=kNothing;}
        s.WideFields(a);
    }
    // Widescreen state (W4), kept when the session captures the wide layer (as BootVideo::WideFields): the composed frame
    // is not state, ComposeWide makes it again from the rest.
    template<class A> void WideFields(A& a){
        const bool enabled=wide_on_;bool present=enabled;a(present);
        if(present)a(wide_work_,wide_,wide_added_work_,wide_added_,wide_centre_work_,wide_centre_,wide_source_work_,wide_source_,wide_blood_work_,wide_blood_,
                     wide_shift_work_,wide_shift_,wide_whole_work_,wide_whole_);
        if constexpr(A::reading){
            draw_sampler_.valid=false;
            const size_t n=size_t(kWideWidth)*height_;
            if(!enabled){wide_work_.clear();wide_.clear();wide_source_work_.clear();wide_source_.clear();wide_blood_work_.clear();wide_blood_.clear();}
            else if(!present){   // a state saved without widescreen: blank wide frames until the next one completes
                wide_work_.assign(n,0xff000000);wide_=wide_work_;
                wide_added_work_=wide_added_=wide_centre_work_=wide_centre_=0;
                if(wide_present_){wide_source_work_.assign(n,kBlank);wide_source_=wide_source_work_;wide_blood_work_.assign(n,0);wide_blood_=wide_blood_work_;}
            }
            if(wide_present_&&wide_.size()==n&&wide_source_.size()==n&&wide_blood_.size()==n&&presentation_.size()==size_t(width_)*height_)ComposeWide();
        }
    }
public:
    mk5storm::Storm storm;
    explicit Scanout(bool remastered=false):remastered_(remastered){}
    bool remastered() const { return remastered_; }
    uint32_t stages=0;   // the painted stages shown, one bit an arena (mk2art::Stage - 1; MK2_DARK_STAGES, the launcher's darkstages; absent: none)
    unsigned width() const { return width_; }
    unsigned height() const { return height_; }
    uint64_t frames() const { return frames_; }
    const std::vector<uint32_t>& pixels() const { return complete_; }
    const std::vector<uint32_t>& presentation() const { return remastered_?presentation_:complete_; }
    const std::vector<uint32_t>& backdrop_pixels() const { return backdrop_; }
    const std::vector<uint8_t>& emissive() const { return emissive_; }   // per pixel, 1 over an emissive pen (HDR ARCADE; empty: none)
    const mk5presentation::FighterFrame& fighter_frame() const { return fighters_; }
    const mk5blood::Shade& blood_shade() const { return frame_shade_; }   // the last complete frame's
    static constexpr unsigned kWideWidth=mk5wide::kLayerWidth;   // the 16:9 layer (mk5_wide.hpp)
    void EnableWide(){wide_on_=true;}
    bool wide_whole()const{return wide_whole_;}   // the last complete frame's wide camera is not the arcade's (offset window, held far plane)
    int wide_shift()const{return wide_shift_;}     // its window offset: arcade column x is wide column x+67-shift
    const std::vector<uint32_t>& wide_pixels() const { return wide_; }
    const mk5wide::Audit& wide_audit() const { return wide_audit_; }   // the last complete frame's margins (Layer::debug)   // kWideWidth x height(), the last complete frame
    uint64_t wide_centre() const { return wide_centre_; }   // its visible pixels that differ from VRAM (0 when exact)
    bool wide_soft() const { return wide_soft_; }   // the last complete frame has soft sides (diagnostics, not state)
    bool wide_soft_=false;
    // Its visible pixels the background continuation filled where the arcade leaves its edge columns in the page clear's pen
    // (mk5wide::Layer::edge_fill; not counted in wide_centre).
    uint64_t wide_added() const { return wide_added_; }   // its margin pixels the shadow drew beyond the arcade's own spill
    // Widescreen presentation (Remastered): the frame, backdrop and fighter layers over kWideWidth columns.
    void EnableWidePresentation(){wide_on_=true;wide_present_=remastered_;}
    bool wide_presentation_enabled() const { return wide_present_; }
    const std::vector<uint32_t>& wide_presentation() const { return wide_presentation_; }
    const std::vector<uint32_t>& wide_backdrop_pixels() const { return wide_backdrop_; }
    const mk5presentation::FighterFrame& wide_fighter_frame() const { return wide_fighters_; }
    const mk5draw::Frame& draw_frame() const { draw_frame_.Resolve(); return draw_frame_; }   // the last complete wide frame's draw record (serial 0: none)
    const mk5draw::Frame& draw_record() const { return draw_frame_; }   // the same as sampled (mk5draw::Frame::raw): the window resolves its copy on its own thread
    // The wide frame and its record handed to present(pixels,backdrop,fighters,record), Mk5Window::PresentSwap's: they come
    // back an older frame's until the next frame (or a load) composes them; the record is not (draw_frame() after it reads
    // an older frame).
    template<class Present> void PresentWide(Present&& present) { present(wide_presentation_, wide_backdrop_, wide_fighters_, draw_frame_, wide_emissive_); }
    // Sample live memory before DPYADR advances; never rebuild past rows from final VRAM.
    void Line(const BoardBootControls& board, const BootVideo& video) {
        const auto& io=board.io;
        if (io[1]>=io[2] || io[2]>io[3]+1 || io[5]>=io[6] || io[6]>io[7]+1 ||
            io[3]!=252 || io[7]!=288 || (io[8]&0x6000)!=0x6000 ||
            video.vram.size()!=524288 || video.palette_ram.size()!=32768)
            throw std::runtime_error("MK2 scanout outside supported T-unit geometry or memory");
        const unsigned width=2u*(io[2]-io[1]),height=io[6]-io[5];
        if (width_ && (width_!=width || height_!=height))
            throw std::runtime_error("MK2 scanout geometry changed during collection");
        if (!width_) {
            width_=width;height_=height;work_.resize(size_t(width)*height);
            if(remastered_)blood_work_.resize(work_.size());
            if(wide_on_)wide_work_.resize(size_t(kWideWidth)*height);
            if(wide_present_){wide_source_work_.resize(size_t(kWideWidth)*height);wide_blood_work_.resize(size_t(kWideWidth)*height);}
        }
        if (board.vcount==io[6]) {
            if (collecting_ && rows_==height_) {
                complete_=work_;
                patched_.clear();
                if(wall_work_.size()==work_.size())Patch();
                if(remastered_&&!art_on_&&!wide_on_&&width_==unsigned(mk5wide::kVisible)){
                    const auto grown=[&](size_t i,int column){
                        const size_t from=i/width_*width_+size_t(column);patched_.push_back({i,from});if(!backdrop_work_.empty())backdrop_work_[i]=backdrop_work_[from];};
                    mk5wide::FlatMargins(blood_work_.data(),height_,grown,0);
                }
                if(emissive_seen_)emissive_=emissive_work_;else emissive_.clear();
                // A menu's soft sides (mk5wide::SoftMargins). The sound logo's page is not taken for one: its bands stand between black sides.
                const auto dark=[&]{for(size_t i=0;i<wide_work_.size();++i)if(!mk5wide::ArcadeColumn(int(i%kWideWidth))&&(wide_work_[i]&0xffffff))return false;return true;};
                if(wide_on_&&wide_work_.size()==size_t(kWideWidth)*height_&&(wide_soft_work_||(remastered_&&!art_on_&&dark()))){
                    // A picture that ends short of the arcade's edge on a straight edge has its soft side start where it
                    // ends (mk5wide::StraightEnd): no black bar between the two.
                    const auto touched=[&](size_t i){if(wide_present_){wide_source_work_[i]=kRaw;wide_blood_work_[i]=0;}if(!wide_emit_work_.empty())wide_emit_work_[i]=0;
                                             if(draw_sampler_.valid)draw_sampler_.Generated(i);};
                    const auto flat=[&](size_t i,int column){touched(i);if(wide_present_)wide_source_work_[i]=int16_t(column);};
                    if(!(wide_soft_work_&&PlainSides(touched))&&!(remastered_&&mk5wide::FlatMargins(wide_work_.data(),height_,flat))&&wide_soft_work_)mk5wide::SoftMargins(wide_work_.data(),height_,mk5wide::StraightEnd(wide_work_.data(),height_,mk5wide::kSoftSkip),touched);
                }
                if(wide_on_){wide_=wide_work_;wide_audit_=wide_audit_work_;wide_added_=wide_added_work_;wide_centre_=wide_centre_work_;
                    wide_shift_=wide_shift_work_;wide_whole_=wide_whole_work_;wide_soft_=wide_soft_work_;}
                if(remastered_){
                    for(const auto pixel:blood_cover_)blood_work_[pixel]=shade_.Apply(blood_work_[pixel]);
                    presentation_=blood_work_;
                    frame_shade_=shade_;
                }
                if(scenery_visible_)backdrop_=backdrop_work_;
                else backdrop_.clear();
                ++frames_;
                if(draw_sampler_.valid){video.WideFades(draw_sampler_.work.fade);video.WideExact(draw_sampler_.work);}
                if(draw_sampler_.valid&&!draw_sampler_.work.stain.empty()){   // F4: the stains' pictures, their place among the draws, a fade
                    draw_sampler_.work.stains=video.StainPictures();draw_sampler_.work.stain_order=video.BloodOrder();draw_sampler_.work.stain_shade=shade_.Factor();}
                draw_sampler_.Complete(video.wide.book,frames_,draw_frame_,video.WideContexts(),video.wide.fight);   // serial 0 when the frame has no record (begun before a load)
                if(fighter_capture_started_){
                    fighter_work_.Complete(frames_,fighters_);
                    if(fighters_.serial)for(const auto pixel:fighter_blood_)
                        if(fighters_.covered[pixel])fighters_.underlay[pixel]=shade_.Apply(fighters_.underlay[pixel]);
                    if(fighters_.serial)for(const auto& [to,from]:patched_){fighters_.underlay[to]=fighters_.underlay[from];if(!fighters_.backdrop.empty())fighters_.backdrop[to]=fighters_.backdrop[from];}
                    if(fighters_.serial)for(const size_t pixel:stars_)fighters_.opaque_order[pixel]=0;   // a splash's star is no pixel there: the feet it covered show
                    // Persistent blood can cover actor texels retained on the page.
                    if(fighters_.serial&&!art_on_)for(const auto pixel:blood_cover_){
                        fighters_.opaque_order[pixel]=UINT64_MAX;
                        fighters_.covered[pixel]=0;
                        fighters_.underlay[pixel]=blood_work_[pixel]&0xffffff;
                        if(!fighters_.backdrop.empty())fighters_.backdrop[pixel]&=~mk5stage::scenery;
                    }
                }
                fighters_.dressing.stage.arena=0;
                if(art_on_&&art_work_.size()==complete_.size()){art_done_=art_;art_complete_.swap(art_work_);raw_complete_.swap(raw_work_);}
                else art_done_.stage=mk2art::Stage::none;
                if(wide_present_){wide_source_=wide_source_work_;wide_blood_=wide_blood_work_;wide_emit_=wide_emit_work_;wide_art_.swap(wide_art_work_);wide_raw_.swap(wide_raw_work_);ComposeWide(video.Stamps());CloseDoors();if(select_.now)ShowSelect(wide_fighters_,wide_presentation_,kWideWidth);else ShowScreen(wide_fighters_,wide_presentation_);}
                else if(art_done_){   // 4:3: the arcade frame itself
                    mk2art::Apply(art_done_,{nullptr,nullptr,nullptr,nullptr,art_complete_.data(),width_,height_,art_done_.cam,fighters_.serial?fighters_.covered.data():nullptr},raw_complete_.data(),art_cache_);
                    Bleed(video.Stamps(),0);fighters_.dressing.stage=art_cache_.stage;}
                if(!wide_present_)CloseDoors();
                if(!wide_present_){if(select_.now)ShowSelect(fighters_,presentation_,width_);else ShowScreen(fighters_,presentation_);}
                HoldRound(video);
                KahnsEnd();
                CutToBlack();
                if(remastered_){
                    auto& stage=(wide_present_?wide_fighters_:fighters_).dressing.stage;
                    stage.storm=storm.Frame(frames_,stage.arena,mode_==2);
                }
            }
            collecting_=false;return;
        }
        if (board.vcount==io[5]) {
            collecting_=true;rows_=0;scenery_visible_=false;wide_added_work_=0;wide_centre_work_=0;
            if(remastered_ && video.BackdropEnabled())backdrop_work_.resize(work_.size());
            else backdrop_work_.clear();
            fighter_capture_started_=false;
            blood_cover_.clear();stars_.clear();fighter_blood_.clear();shade_={};look_read_=false;emissive_seen_=false;
        }
        if (!collecting_ || board.vcount<io[5] || board.vcount>=io[6]) return;
        if (rows_!=unsigned(board.vcount-io[5])) { collecting_=false;return; }
        uint16_t dpy=board.display_address;
        if (!(io[8]&0x0400)) dpy^=0xfffc;
        const unsigned row=((unsigned(dpy>>4)<<9)&0x3fe00);
        const unsigned column=(((dpy&0x7c)<<4)|(io[27]&0x3fff))<<1;
        const bool enabled=(io[8]&0x8000)!=0;
        if(!look_read_){ReadFrame(video,(row>>17)&1,column&511);
            gore_=video.Pools((row>>17)&1);for(auto& g:gore_){g.x=int16_t(g.x-int(column&511));g.y=int16_t(g.y-int(row>>9&255));}}   // in the arcade's frame
        const unsigned page_line=row>>9;
        {   // The line as plain pointers (a stain's push_back in the loop would make every vector be read again).
            const size_t first=size_t(rows_)*width_;
            const uint16_t* pens=video.vram.data()+row;const uint16_t* palette=video.palette_ram.data();
            uint32_t* out=work_.data()+first;uint32_t* shown=remastered_?blood_work_.data()+first:nullptr;
            uint32_t* behind=remastered_&&!backdrop_work_.empty()?backdrop_work_.data()+first:nullptr;
            bool scenery_seen=false;
            uint8_t* glow=nullptr;   // the line's emissive pens (not under the blood)
            if(emit_||hud_||screen_){   // the HUD's kind and fade, a screen's text, above the emissive bit
                if(!emissive_seen_){emissive_work_.assign(work_.size(),0);emissive_seen_=true;}
                glow=emissive_work_.data()+first;const bool hud_line=hud_&&hud_.Line(page_line),screen_line=screen_&&screen_.Line(page_line);
                if(emit_||hud_line||screen_line)for(unsigned x=0;x<width_;++x){const unsigned at=(column+x)&511;   // off it the frame's 0 stays
                    glow[x]=enabled&&!(remastered_&&video.BloodPixel(row+at))?uint8_t((emit_&&emit_.Of(pens[at])==mk5look23::kEmit)|(hud_line?hud_.Of(pens[at]):0)|(screen_line?screen_.Of(pens[at]):0)):0;}
            }
            for (unsigned x=0;x<width_;++x) {
                const unsigned at=(column+x)&511;
                const uint32_t rgb=enabled?ExpandRgb555(wet_(pens[at],palette)):0xff000000;
                out[x]=rgb;
                if(!shown)continue;
                const auto blood=enabled?video.BloodPixel(row+at):0;
                shown[x]=blood?blood:rgb;
                if(blood){blood_cover_.push_back(first+x);shade_.Cover(video.BloodPen(row+at),video.BloodFloor(row+at),palette);}
                if(behind) {
                    const uint16_t pen=enabled?video.BackdropPixel(row+at):0;
                    const bool scenery=(pen&BootVideo::backdrop_owner) && !blood;
                    const uint32_t bg=enabled?ExpandRgb555(palette[pen&0x7fff])&0xffffff:0;
                    behind[x]=bg|(scenery?mk5stage::scenery:0);
                    scenery_seen|=scenery;
                }
            }
            if(enabled && shown && finish_.active)
                finish_.Row(width_,rows_,[&](unsigned x,int dy=0){
                                const auto i=((row+dy*512)&0x3fe00)+((column+x)&511);
                                return video.BloodPixel(i)?0x7fff:video.vram[i];},
                            shown,behind,[&](unsigned x){const auto i=(column+x)&511;return (video.BackdropPixel(row+i)&0x7fff)==pens[i];});
            if(!rows_)wall_work_.resize(shown&&finish_.active&&finish_.walled()?work_.size():0);
            if(!wall_work_.empty())for(unsigned x=0;x<width_;++x)wall_work_[first+x]=enabled?finish_.Kind(pens[(column+x)&511],out[x]):uint8_t(0);
            scenery_visible_|=scenery_seen;
            if(door_slot_>=0&&!wide_present_&&rows_==mk2doors::kLine)for(unsigned x=0;x<width_&&!doors_work_;++x)
                if(int(pens[(column+x)&511]>>8&0x7f)==door_slot_)doors_work_=mk2doors::At(int(x));
            if(art_on_){   // the kinds and the arcade's colours, in a loop of their own (mk5_scanout.cpp)
                art_work_.resize(work_.size());raw_work_.resize(work_.size());
                uint8_t* art=art_work_.data()+first;uint32_t* raw=raw_work_.data()+first;const uint8_t* parts=art_.parts.data();const bool exact=video.BackdropEnabled()&&!(art_.held&&art_.step);   // the doors over the Pit II's bottom: as they show
                std::copy_n(out,width_,raw);   // the high byte is never read
                if(!enabled)std::fill_n(art,width_,uint8_t(0));
                else for(unsigned x=0;x<width_;++x){const unsigned at=(column+x)&511;
                    const unsigned pen=pens[at]&0x7fff,back=behind?video.BackdropPixel(row+at):pen,own=back&0x7fff;
                    const uint8_t kind=parts[pen];art[x]=uint8_t(kind*17);   // the scenery's pen is most often the pixel's own
                    // The window's stages: what a fighter or his shadow stands over. Guessed from the pixel beside, a shadow next to a trunk was
                    // a trunk, and threw a tree's shadow of its own on the path (24/12, the Forest).
                    if(exact&&(!kind||kind==mk2art::kShadeL)){unsigned under=video.Beneath(row+at)&0x7fff;uint8_t k=parts[under];
                        if(!k){under=own;k=parts[own];if(k==mk2art::kSkyL&&rows_>=140)k=0;}   // a piece the game does not name as a fighter's: the scenery list's last, which knows no floor
                        if(k&&k!=mk2art::kShadeL){const bool star=!kind&&video.Star(row+at);if(star)stars_.push_back(first+x);art[x]=uint8_t((star?k:kind)|k<<4);raw[x]=ExpandRgb555(palette[under]);continue;}}
                    if(own!=pen&&(back&BootVideo::backdrop_owner)){art[x]=uint8_t(kind|parts[own]<<4);raw[x]=ExpandRgb555(palette[own]);}}
            }
        }
        if(wide_on_){
            const unsigned margin=(kWideWidth-width_)/2;
            const bool layer=video.WideEnabled();
            if(!rows_){wide_audit_work_={};wide_shift_work_=layer?video.wide.page_shift[(row>>17)&1]:0;wide_whole_work_=layer&&video.wide.page_whole[(row>>17)&1];
                wide_soft_work_=layer&&video.wide.page_soft[(row>>17)&1];
                if(layer&&video.wide.book.On())draw_sampler_.Begin(video.wide.book,size_t(kWideWidth)*height_,height_);else draw_sampler_.valid=false;
                if(wide_present_&&emit_)wide_emit_work_.assign(size_t(kWideWidth)*height_,0);else wide_emit_work_.clear();}
            if(draw_sampler_.valid)draw_sampler_.Row(video.wide.book,rows_,uint16_t(row>>9));
            const int shift=wide_shift_work_;
            // The wide layer when the shadow pass composes it (BootVideo::EnableWide), else VRAM itself.
            const size_t base=size_t(row>>9)*mk5wide::kLayerWidth;   // the layer's line (mk5_wide.hpp)
            const uint16_t* vram=video.vram.data()+row;const uint16_t* palette=video.palette_ram.data();
            const size_t line=size_t(rows_)*kWideWidth;uint32_t* out=wide_work_.data()+line;
            int16_t* sources=wide_present_?wide_source_work_.data()+line:nullptr;uint32_t* bloods=wide_present_?wide_blood_work_.data()+line:nullptr;
            uint64_t added=0,centre=0;
            // The layer's line as plain pointers (the loop's stores cannot move them).
            const uint16_t* pens=layer?video.wide.pens.data()+base:nullptr;
            const uint16_t* stains=layer&&!video.wide.blood.empty()?video.wide.blood.data()+base:nullptr;
            const uint8_t* marks=layer?video.wide.fixed.data()+base:nullptr;
            const auto* written=layer?video.wide.written.data()+base:nullptr;   // Layer::Shown, column by column
            static_assert(kWideWidth<=mk5wide::kLayerWidth);
            // The record's stain test, per pixel, only on a line that holds a stain (most hold none).
            const bool stained=draw_sampler_.valid&&(video.BloodRow(row)||(stains&&std::any_of(stains,stains+kWideWidth,[](uint16_t s){return s!=0;})));
            for(unsigned dest_x=0;dest_x<kWideWidth;++dest_x){
                const uint16_t own=vram[(column+dest_x-margin)&511];
                const uint16_t pen=layer?pens[dest_x]:own;
                const bool side=dest_x<margin||dest_x>=margin+width_;
                const bool shown=!layer||mk5wide::ArcadeColumn(int(dest_x))||(written[dest_x]&&!(marks[dest_x]&mk5wide::Layer<uint16_t>::kMask));
                // The pixel's arcade column: the HUD's (screen space) or, with a window offset, the world's.
                const int hud=int(dest_x)-int(margin),at=!shift||(marks[dest_x]&mk5wide::Layer<uint16_t>::kFixed)?hud:hud+shift;
                const bool same=at>=0&&at<int(width_)&&pen==vram[(column+unsigned(at))&511];
                added+=side&&pen!=own;centre+=!wide_whole_work_&&!side&&pen!=own;
                out[dest_x]=enabled?ExpandRgb555(pen&0x8000?wet_.Booked(art_on_&&std::find(std::begin(mk5blood::kMk2),std::end(mk5blood::kMk2),video.wide.booked_pointer[pen>>8&0x7f])!=std::end(mk5blood::kMk2),video.wide.Colour(base+dest_x,pen,palette)):wet_(pen,palette)):0xff000000;   // Layer::Book
                if(enabled&&!shown)out[dest_x]=video.wide.debug&&!video.wide.written[base+dest_x]?mk5wide::kSentinel:mk5wide::kMasked;
                if(draw_sampler_.valid)draw_sampler_.Pixel(video.wide.book,line+dest_x,base+dest_x,pen,enabled&&shown);
                // A floor stain shown there (the presenter's, over the draw the record names) is no draw's: no 8x block covers it.
                if(stained&&enabled&&shown&&(same?video.BloodPixel(row+((column+unsigned(at))&511))!=0:stains&&stains[dest_x])){
                    draw_sampler_.Generated(line+dest_x);
                    // F4: where the stain's picture stands (mk5presentation::PlaceStains)
                    if(const uint32_t tag=same?video.BloodTag(row+((column+unsigned(at))&511)):video.WideBloodTag(base+dest_x)){
                        auto& s=draw_sampler_.work.stain;if(s.empty())s.assign(draw_sampler_.work.writer.size(),0u);s[line+dest_x]=tag;}
                }
                if(sources){
                    const int16_t source=!enabled?kBlank:same&&shown?int16_t(at):kRaw;
                    sources[dest_x]=source;
                    uint8_t* lit=wide_emit_work_.empty()?nullptr:wide_emit_work_.data()+line+dest_x;   // the margins' emissives
                    if(lit)*lit=enabled&&shown&&!(stains&&stains[dest_x])&&emit_.Of(pen)==mk5look23::kEmit;
                    bloods[dest_x]=source==kRaw&&shown&&stains&&stains[dest_x]?ExpandRgb555(stains[dest_x]):0;
                }
            }
            if(art_on_&&sources){   // the margins' kinds: the pixel is its own scenery (an arcade column's come from the arcade frame's)
                wide_art_work_.resize(size_t(kWideWidth)*height_);wide_raw_work_.resize(wide_art_work_.size());
                const uint16_t* beneath=layer&&video.layer_beneath.size()==video.wide.pens.size()?video.layer_beneath.data()+base:nullptr;
                const auto named=[&](uint16_t pen){return pen&0x8000?art_.Booked(video.wide.booked_pointer[pen>>8&0x7f],pen&0xff):art_.Of(pen);};
                for(unsigned x=0;x<kWideWidth;++x){const bool arcade=sources[x]>=0;if(arcade&&!beneath)continue;
                    if(beneath)if(const uint8_t kind=named(pens[x]);!kind||kind==mk2art::kShadeL){   // the window's stages: what the layer has under a fighter or his shadow
                        const uint8_t k=enabled?named(beneath[x]):uint8_t(0);const bool known=k&&k!=mk2art::kShadeL;wide_art_work_[line+x]=uint8_t(known&&!kind&&video.WideStar(base+x)?k*17:kind|(known?k<<4:0));
                        wide_raw_work_[line+x]=known?ExpandRgb555(beneath[x]&0x8000?video.wide.Colour(base+x,beneath[x],palette):palette[beneath[x]&0x7fff])&0xffffff:out[x]&0xffffff;
                        if(arcade||known)continue;}
                    if(arcade){wide_art_work_[line+x]=0;continue;}
                    const uint16_t pen=layer?pens[x]:vram[(column+x-margin)&511];
                    const bool open=enabled&&(!layer||mk5wide::ArcadeColumn(int(x))||(written[x]&&!(marks[x]&mk5wide::Layer<uint16_t>::kMask)));   // as shown, above
                    const uint8_t kind=!open?uint8_t(enabled&&art_.stage==mk2art::Stage::pit2?mk2art::kSkyL:0):named(pen);   // a margin's hole there: the painted distance, no black
                    wide_art_work_[line+x]=uint8_t(kind|kind<<4);wide_raw_work_[line+x]=out[x]&0xffffff;}
            }
            if(door_slot_>=0&&layer&&rows_==mk2doors::kLine){   // the continue's doors: where their trims stand
                int from=-1,to=-1;for(int x=0;x<int(kWideWidth);++x)if(int(pens[x]>>8&0x7f)==door_slot_){if(from<0)from=x;to=x;}
                if(from>=0)doors_work_=mk2doors::At(from,to);}
            wide_added_work_+=added;wide_centre_work_+=centre;
            if(layer)video.wide.AuditRow(wide_audit_work_,row>>9);
        }
        if(remastered_ && video.FightersEnabled()){
            if(video.FighterVideo().enabled()){
                const auto sample=[&](const auto& surface,unsigned y,size_t base,unsigned x,bool on){
                    const auto start=size_t(y)*width_;
                    fighter_work_.Line(surface,y,base,x,blood_work_.data()+start,
                                       backdrop_work_.empty()?nullptr:backdrop_work_.data()+start,
                                       [&](uint16_t pen){return ExpandRgb555(wet_(pen,video.palette_ram.data()));},on,wide_present_?mk5presentation::fighter_reach:mk5presentation::fighter_margin);
                };
                if(!fighter_capture_started_){
                    fighter_work_.Begin(width_,height_);
                    if(rows_){
                        // Earlier scanlines had no actor writes. Reuse their sampled colors and blanking.
                        static const mk5presentation::FighterSurface empty_line(512);
                        for(unsigned y=0;y<rows_;++y)sample(empty_line,y,0,0,display_enabled_[y]);
                    }
                    fighter_capture_started_=true;
                }
                sample(video.FighterVideo(),rows_,row,column,enabled);
                for(unsigned x=0;x<width_;++x)
                    if(video.FighterVideo().Blood(row+((column+x)&511)))fighter_blood_.push_back(size_t(rows_)*width_+x);
                if(art_on_)fighter_work_.Covered(rows_,[&](unsigned x,uint32_t&,uint32_t& behind){   // the scenery under a fighter
                    const size_t at=row+((column+x)&511),i=size_t(rows_)*width_+x;const bool marked=behind&mk5stage::scenery;
                    const uint16_t pen=(marked?video.BackdropPixel(at):video.FighterVideo().Under(at))&0x7fff;if(!marked&&((art_work_[i]&15)!=mk2art::kSolidL||!art_.Of(pen)))return;   // unmarked, only where his own palette passes for scenery: the loop above knew the rest
                    art_work_[i]=uint8_t((art_work_[i]&15)|art_.Of(pen)<<4);raw_work_[i]=ExpandRgb555(video.palette_ram[pen])&0xffffff;});
            }else display_enabled_[rows_]=enabled;
        }
        ++rows_;
    }
};
}
