#pragma once
// The Remastered fighters at 8x. A fighter layer whose upscaled version exists is drawn from it, over the 4x picture; the
// others stay 4x bicubic. The versions are made outside the game (tools/remaster/sprites.py), never by the game.
#include "mk5_fighter_bicubic.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_set>

namespace mk5presentation {
inline constexpr unsigned large_scale=8;
// A layer's 8x version: colour times coverage and coverage (BGRA), fighter_margin pixels of border on every side.
struct LargeFighter {unsigned width=0,height=0;std::vector<uint32_t> pixels;};
using LargeFighters=std::vector<std::shared_ptr<const LargeFighter>>;   // one per layer of a frame; empty: none
struct LargeBox {int left,top,right,bottom;};   // of the 8x frame
struct LargeTile {int x=0,y=0;unsigned width=0,height=0;std::vector<uint32_t> pixels;std::vector<LargeBox> drawn;};   // a rectangle of the 8x frame; drawn: the boxes that hold all its pixels (DrawnBoxes)

// What names a layer's 8x version: its size and pixels (FNV-1a), wherever it is on the screen.
// shortcut: 64 bits and the pixels are not compared; a clash would draw another pose's picture, take a longer key if one is ever seen.
inline uint64_t LayerKey(const FighterLayer& layer){
    uint64_t hash=14695981039346656037ull;
    const auto mix=[&hash](uint32_t value){hash=(hash^value)*1099511628211ull;};
    mix(layer.width);mix(layer.height);
    if(layer.width==55&&layer.height==70)mix(2);   // MK2's select portraits: drawn by a rule of their own since 24/12/2026 (sprites.py's portrait); the pictures of before are not theirs
    for(const auto pixel:layer.pixels)mix(pixel);
    return hash;
}

// The fighters of the three games (fighters_8x/mk1, mk2, mk3) are drawn refined since 27/12/2026: the game asks with "L8X2" and reads <key>-2.png; until the
// tool made it, the <key>.png of before stands in and the layer is asked for all the same (tools/remaster/sprites.py's FINE).
inline constexpr uint32_t kRefinedMagic=0x3258384c;
inline bool Refined(const std::filesystem::path& folder){const auto game=folder.filename();return game=="mk1"||game=="mk2"||game=="mk3";}

// How many layers wait in <folder>/pending for the tool. It never draws one seen in fewer than kRareFrames frames (sprites.py,
// launcher_backend.hpp): those filled the folder up to `most` in the end, and no common pose was left any more. A folder
// half full loses them first; one shown again is left again, and drawn once its frames add up.
inline constexpr uint64_t kRareFrames=3;
inline unsigned PendingLayers(const std::filesystem::path& folder,unsigned most){
    std::error_code failed;std::vector<std::filesystem::path> layers;
    for(std::filesystem::directory_iterator file(folder/"pending",failed),end;!failed&&file!=end;file.increment(failed))
        if(file->path().extension()==".layer")layers.push_back(file->path());
    if(layers.size()<most/2)return unsigned(layers.size());
    std::unordered_set<std::string> rare;std::ifstream seen(folder/"seen.txt");std::string key;
    for(uint64_t frames=0;seen>>key>>frames;)if(frames<kRareFrames)rare.insert(key);
    unsigned left=0;
    for(const auto& path:layers)if(!rare.count(path.stem().string())||!std::filesystem::remove(path,failed))++left;
    return left;
}

// The layers drawn at 8x: the smooth ones with a version of their size, but for one that a later layer left at 4x
// overlaps (the 8x picture lies over the whole 4x one, so it would come out on top of that layer).
inline std::vector<uint8_t> LargeLayers(const std::vector<FighterLayer>& layers,const LargeFighters& large){
    std::vector<uint8_t> chosen(layers.size());
    if(large.size()!=layers.size())return chosen;
    constexpr int border=2*fighter_margin;
    for(size_t i=layers.size();i--;){
        const auto& a=layers[i];const auto* art=large[i].get();
        const unsigned w=(a.width+border)*large_scale,h=(a.height+border)*large_scale;
        chosen[i]=a.smooth&&art&&art->width==w&&art->height==h&&art->pixels.size()==size_t(w)*h;
        for(size_t j=i+1;chosen[i]&&j<layers.size();++j){
            const auto& b=layers[j];
            if(!chosen[j]&&a.x<b.x+int(b.width)+border&&b.x<a.x+int(a.width)+border&&
               a.y<b.y+int(b.height)+border&&b.y<a.y+int(a.height)+border)chosen[i]=0;
        }
    }
    return chosen;
}

// The arcade draws some poses in pieces cut from one picture, and one with something drawn in between (a knife, a bolt) came as
// a layer each: made larger alone, they met with a line across a face. Pieces touch along a cut and do not lie over each
// other, as two fighters do: here they are one layer again. What was in front of a piece stays in front of it.
inline constexpr size_t kPiecesMost=32;   // of a frame's layers: Test Your Might has 18, the two actors' pieces in turns
inline void JoinPieces(FighterFrame& frame,unsigned width,unsigned height){
    auto& layers=frame.layers;auto& order=frame.opaque_order;if(layers.size()<2||layers.size()>kPiecesMost||order.size()!=size_t(width)*height)return;
    const auto solid=[](const FighterLayer& l,int x,int y){x-=l.x;y-=l.y;return x>=0&&y>=0&&x<int(l.width)&&y<int(l.height)&&l.pixels[size_t(y)*l.width+x]>>24;};
    // Pixels of both at one place, and those of one beside the other.
    const auto meet=[&](const FighterLayer& a,const FighterLayer& b){
        int over=0,beside=0;
        for(int y=std::max(a.y,b.y-1),down=std::min(a.y+int(a.height),b.y+int(b.height)+1);y<down;++y)
            for(int x=std::max(a.x,b.x-1),right=std::min(a.x+int(a.width),b.x+int(b.width)+1);x<right;++x)if(solid(a,x,y)){
                over+=solid(b,x,y);beside+=solid(b,x,y-1)+solid(b,x,y+1)+solid(b,x-1,y)+solid(b,x+1,y);}
        return std::make_pair(over,beside);
    };
    for(size_t i=0;i+1<layers.size();++i)for(size_t j=i+1;j<layers.size();++j){
        auto& a=layers[i];auto& b=layers[j];if(!a.smooth||!b.smooth||b.order<a.order+2)continue;   // one after the other: two actors
        const auto [over,beside]=meet(a,b);if(beside<8||over*16>beside)continue;   // pieces of one picture have a pixel in common at most
        bool between=false;for(size_t k=i+1;k<j;++k)between|=meet(a,layers[k]).first!=0;if(between)continue;
        for(int y=std::max(0,a.y-fighter_margin);y<std::min(int(height),a.y+int(a.height)+fighter_margin);++y)
            for(int x=std::max(0,a.x-fighter_margin);x<std::min(int(width),a.x+int(a.width)+fighter_margin);++x)
                if(auto& o=order[size_t(y)*width+x];o>=a.order&&o<b.order&&!solid(b,x,y))o=b.order;
        FighterLayer whole;whole.x=std::min(a.x,b.x);whole.y=std::min(a.y,b.y);whole.smooth=true;whole.order=b.order;
        whole.width=unsigned(std::max(a.x+int(a.width),b.x+int(b.width))-whole.x);whole.height=unsigned(std::max(a.y+int(a.height),b.y+int(b.height))-whole.y);
        whole.pixels.assign(size_t(whole.width)*whole.height,0);
        for(const auto* l:{&a,&b})for(unsigned y=0;y<l->height;++y)for(unsigned x=0;x<l->width;++x)
            if(const uint32_t p=l->pixels[size_t(y)*l->width+x])whole.pixels[size_t(l->y-whole.y+int(y))*whole.width+unsigned(l->x-whole.x)+x]=p;
        b=std::move(whole);layers.erase(layers.begin()+ptrdiff_t(i));j=i;   // the new layer against every other again
    }
}

// A layer without a dark pixel is a light, not a body (a thrown hat's trail, the emperor's flash; the lightest body has 6% of
// them): the light of a painted stage must not grey it, so the shader is told by its alpha (LightMark). True if there is one.
inline bool MarkLights(FighterFrame& frame){
    bool any=false;
    for(auto& l:frame.layers){
        size_t solid=0,dark=0;for(const uint32_t p:l.pixels)if(p>>24){++solid;dark+=std::max({p>>16&255,p>>8&255,p&255})<90;}
        any|=l.light=l.smooth&&solid&&dark*50<solid;
    }
    return any;
}

// A mark that no layer passes (UINT64_MAX: a shadow of the stage's own, a wide pixel the arcade has no column for) must not cut
// the smooth outline either: free within the margin of a fighter's shown pixel. Not where a fighter has a pixel himself: that
// one is hidden, so something stands in front (the Dead Pool's chain).
inline void FreeOutline(FighterFrame& frame,unsigned width,unsigned height){
    auto& order=frame.opaque_order;if(order.size()!=size_t(width)*height)return;
    const int w=int(width),h=int(height);std::vector<size_t> free;   // freed at the end: a freed place is not a shown pixel
    const auto body=[&](int x,int y){return std::any_of(frame.layers.begin(),frame.layers.end(),[&](const FighterLayer& l){
        const int i=x-l.x,j=y-l.y;return i>=0&&j>=0&&i<int(l.width)&&j<int(l.height)&&l.pixels[size_t(j)*l.width+unsigned(i)]>>24;});};
    for(const auto& l:frame.layers){
        const int right=std::min(w,l.x+int(l.width)),down=std::min(h,l.y+int(l.height));
        const auto beside=[&](int x,int y){
            for(int j=std::max({0,l.y,y-fighter_margin});j<=std::min(down-1,y+fighter_margin);++j)for(int i=std::max({0,l.x,x-fighter_margin});i<=std::min(right-1,x+fighter_margin);++i)
                if(l.pixels[size_t(j-l.y)*l.width+unsigned(i-l.x)]>>24&&order[size_t(j)*width+unsigned(i)]<l.order)return true;
            return false;
        };
        for(int y=std::max(0,l.y-fighter_margin);y<std::min(h,down+fighter_margin);++y)for(int x=std::max(0,l.x-fighter_margin);x<std::min(w,right+fighter_margin);++x)
            if(order[size_t(y)*width+unsigned(x)]==UINT64_MAX&&beside(x,y)&&!body(x,y))free.push_back(size_t(y)*width+unsigned(x));
    }
    for(const size_t at:free)order[at]=0;
}

// The chosen layers' 8x picture: one tile per group of layers whose rectangles of the frame meet (merged until no two
// tiles meet), every layer of the group composed once in the layers' order, behind the scenery the game drew in front of
// each (opaque_order, per original pixel as at 4x); 0 where none reaches. A tile per layer with every layer that reached it
// composed again made a trail of shadows (MK1's Shadow Kick, 9 layers) cost 19 ms a frame: the user's report of 11/12.
inline void ComposeFighters8x(const FighterFrame& frame,unsigned width,unsigned height,const LargeFighters& large,
                              const std::vector<uint8_t>& chosen,std::vector<LargeTile>& tiles){
    constexpr int scale=large_scale,margin=fighter_margin;
    if(chosen.size()!=frame.layers.size()||large.size()!=frame.layers.size()||frame.opaque_order.size()!=size_t(width)*height)
        throw std::logic_error("MK5 8x fighter frame geometry");
    struct Box{int left,top,right,bottom;std::vector<size_t> layers;};
    std::vector<Box> boxes;
    for(size_t i=0;i<frame.layers.size();++i){
        if(!chosen[i])continue;
        const auto& own=frame.layers[i];
        Box b{std::max(0,(own.x-margin)*scale),std::max(0,(own.y-margin)*scale),std::min(int(width)*scale,(own.x+int(own.width)+margin)*scale),
              std::min(int(height)*scale,(own.y+int(own.height)+margin)*scale),{i}};
        if(b.left<b.right&&b.top<b.bottom)boxes.push_back(std::move(b));
    }
    for(bool merged=true;merged;){
        merged=false;
        for(size_t a=0;a<boxes.size();++a)for(size_t b=a+1;b<boxes.size();){
            auto& p=boxes[a];const auto& q=boxes[b];
            if(!(p.left<q.right&&q.left<p.right&&p.top<q.bottom&&q.top<p.bottom)){++b;continue;}
            p.left=std::min(p.left,q.left);p.top=std::min(p.top,q.top);p.right=std::max(p.right,q.right);p.bottom=std::max(p.bottom,q.bottom);
            p.layers.insert(p.layers.end(),q.layers.begin(),q.layers.end());boxes.erase(boxes.begin()+ptrdiff_t(b));merged=true;
        }
    }
    const bool lit=std::any_of(frame.layers.begin(),frame.layers.end(),[](const FighterLayer& l){return l.light;});
    tiles.resize(boxes.size());
    for(size_t count=0;count<boxes.size();++count){
        auto& box=boxes[count];std::sort(box.layers.begin(),box.layers.end());
        const int left=box.left,top=box.top,right=box.right,bottom=box.bottom;
        auto& tile=tiles[count];
        tile.x=left;tile.y=top;tile.width=unsigned(right-left);tile.height=unsigned(bottom-top);
        tile.pixels.assign(size_t(tile.width)*tile.height,0);
        for(const size_t j:box.layers){
            const auto& layer=frame.layers[j];const auto& art=*large[j];
            const int x0=(layer.x-margin)*scale,y0=(layer.y-margin)*scale;
            const int from=std::max(left,x0),to=std::min(right,x0+int(art.width));
            const int first=std::max(top,y0),last=std::min(bottom,y0+int(art.height));
            if(from>=to||first>=last)continue;
            mk5stage::ForRows(unsigned(last-first),[&](unsigned row){
                const int y=first+int(row);
                const auto* source=art.pixels.data()+size_t(y-y0)*art.width;
                const auto* order=frame.opaque_order.data()+size_t(y/scale)*width;
                auto* dest=tile.pixels.data()+size_t(y-top)*tile.width;
                for(int x=from;x<to;++x){
                    const auto pixel=source[x-x0];const auto alpha=pixel>>24;
                    if(!alpha||order[x/scale]>=layer.order)continue;
                    auto& under=dest[x-left];
                    const bool light=LightHere(layer,alpha,under);
                    if(alpha==255||!under){under=lit?LightMark(pixel,light):pixel;continue;}
                    uint32_t result=0;
                    for(unsigned shift=0;shift<32;shift+=8)
                        result|=std::min(255u,((pixel>>shift)&255)+(((under>>shift)&255)*(255-alpha)+127)/255)<<shift;
                    under=lit?LightMark(result,light):result;
                }
            });
        }
    }
}

// The parts of a tile with a pixel: runs of cells of 64, a run the row above has too made one box with it. An ice burst's
// tile is 4 million pixels, nearly all empty; sent whole it took the memory from the game's thread (20/12/2026: 18.4 ms a
// frame against 15.3 without the 8x fighters). maybe: a byte a cell, 0 for one known to be empty; none: every cell is looked at.
inline constexpr unsigned kDrawnCell=64;
inline void DrawnBoxes(LargeTile& tile,const std::vector<uint8_t>& maybe={}){
    constexpr unsigned cell=kDrawnCell;const unsigned across=(tile.width+cell-1)/cell;
    tile.drawn.clear();
    for(unsigned top=0;top<tile.height;top+=cell){
        const unsigned bottom=std::min(top+cell,tile.height);
        const auto before=tile.drawn.size();int from=-1;
        for(unsigned left=0;left<tile.width+cell;left+=cell){
            uint32_t any=0;
            if(left<tile.width&&(maybe.empty()||maybe[size_t(top/cell)*across+left/cell]))for(unsigned y=top;y<bottom&&!any;++y){
                const auto* p=tile.pixels.data()+size_t(y)*tile.width;
                for(unsigned x=left,end=std::min(left+cell,tile.width);x<end;++x)any|=p[x];
            }
            if(any){if(from<0)from=int(left);continue;}
            if(from<0)continue;
            const LargeBox run{tile.x+from,tile.y+int(top),tile.x+int(std::min(left,tile.width)),tile.y+int(bottom)};from=-1;
            const auto above=std::find_if(tile.drawn.begin(),tile.drawn.begin()+ptrdiff_t(before),[&](const LargeBox& b){return b.left==run.left&&b.right==run.right&&b.bottom==run.top;});
            if(above!=tile.drawn.begin()+ptrdiff_t(before))above->bottom=run.bottom;else tile.drawn.push_back(run);
        }
    }
}

// SceneBase4x and the fighters over it, into a tile kept from frame to frame: only the cells drawn last time are emptied and only
// those with something in them written and looked at (the whole 4x frame is 8.7 MB, nearly all of it empty).
inline void SceneOver4x(const mk5stage::StagePass& stage,const std::vector<uint32_t>& colours,unsigned width,unsigned height,const FighterFrame* fighters,const std::vector<uint8_t>& large,LargeTile& tile){
    constexpr unsigned scale=mk5stage::scale,step=kDrawnCell/scale;if(stage.kinds.size()!=size_t(width)*height||colours.size()!=stage.kinds.size())throw std::logic_error("MK5 stage pass geometry");
    if(tile.width!=width*scale||tile.height!=height*scale||tile.pixels.size()!=stage.kinds.size()*scale*scale){tile.width=width*scale;tile.height=height*scale;tile.pixels.assign(stage.kinds.size()*scale*scale,0);}
    else for(const auto& b:tile.drawn)for(int y=b.top;y<b.bottom;++y)std::fill_n(tile.pixels.data()+size_t(y)*tile.width+b.left,b.right-b.left,0u);
    const unsigned across=(width+step-1)/step,down=(height+step-1)/step;std::vector<uint8_t> maybe(size_t(across)*down,0);
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const size_t i=size_t(y)*width+x;if(!(stage.kinds[i]&mk5stage::kStageFront))continue;
        maybe[size_t(y/step)*across+x/step]=1;for(unsigned row=0;row<scale;++row)std::fill_n(tile.pixels.data()+(size_t(y)*scale+row)*tile.width+x*scale,scale,0x01000000u|(colours[i]&0xffffff));
    }
    if(fighters){
        for(size_t k=0;k<fighters->layers.size();++k)if(k>=large.size()||!large[k]){
            const auto& l=fighters->layers[k];const int m=l.smooth?fighter_margin:0,right=std::min(int(width),l.x+int(l.width)+m),bottom=std::min(int(height),l.y+int(l.height)+m);
            for(int y=std::max(0,l.y-m)/int(step);y*int(step)<bottom;++y)for(int x=std::max(0,l.x-m)/int(step);x*int(step)<right;++x)maybe[size_t(y)*across+unsigned(x)]=1;
        }
        ComposeFighters4x(tile.pixels,width,height,fighters->layers,fighters->opaque_order,large,true);
    }
    DrawnBoxes(tile,maybe);
}

// Brings a picture of the 8x frame that holds the boxes `shown` and nothing else to these tiles. row(x,y): its pixel's
// address. copies: gains every box written.
template<class Row> void WriteLarge(const std::vector<LargeTile>& tiles,std::vector<LargeBox>& shown,std::vector<LargeBox>& copies,Row&& row){
    std::vector<LargeBox> stale=std::move(shown),rest;shown.clear();
    for(const auto& tile:tiles)for(const auto& b:tile.drawn){
        for(int y=b.top;y<b.bottom;++y)std::memcpy(row(b.left,y),tile.pixels.data()+size_t(y-tile.y)*tile.width+(b.left-tile.x),size_t(b.right-b.left)*4);
        shown.push_back(b);copies.push_back(b);
        rest.clear();   // what was shown, less this box
        for(const auto& s:stale){
            const LargeBox in{std::max(s.left,b.left),std::max(s.top,b.top),std::min(s.right,b.right),std::min(s.bottom,b.bottom)};
            if(in.left>=in.right||in.top>=in.bottom){rest.push_back(s);continue;}
            if(s.top<in.top)rest.push_back({s.left,s.top,s.right,in.top});
            if(in.bottom<s.bottom)rest.push_back({s.left,in.bottom,s.right,s.bottom});
            if(s.left<in.left)rest.push_back({s.left,in.top,in.left,in.bottom});
            if(in.right<s.right)rest.push_back({in.right,in.top,s.right,in.bottom});
        }
        stale.swap(rest);
    }
    for(const auto& s:stale){
        for(int y=s.top;y<s.bottom;++y)std::memset(row(s.left,y),0,size_t(s.right-s.left)*4);
        copies.push_back(s);
    }
}

// The tiles' pixel at a place of the 8x frame, 0 where no tile reaches (the window's reference and the tests).
inline uint32_t LargePixel(const std::vector<LargeTile>& tiles,int x,int y){
    for(const auto& tile:tiles)
        if(x>=tile.x&&y>=tile.y&&x<tile.x+int(tile.width)&&y<tile.y+int(tile.height))
            return tile.pixels[size_t(y-tile.y)*tile.width+unsigned(x-tile.x)];
    return 0;
}
}
