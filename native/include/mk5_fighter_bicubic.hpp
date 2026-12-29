#pragma once
#include "mk5_stage_bicubic.hpp"

namespace mk5presentation {
struct FighterLayer {
    int x=0,y=0;
    unsigned width=0,height=0;
    bool smooth=false;
    std::vector<uint32_t> pixels;
    uint64_t order=0;
    bool light=false;   // the presenter's (mk5_fighter_8x.hpp MarkLights)
    bool thrown=false;   // what a fighter throws, no part of him
    bool cut=false;   // a side of the picture cut it (FighterCapture): another pose at every step
    template<class A> friend void Fields(A& a,FighterLayer& l){a(l.x,l.y,l.width,l.height,l.smooth,l.pixels,l.order);}
};

struct FighterFrame {
    uint64_t serial=0;
    std::vector<uint32_t> underlay,backdrop;
    std::vector<uint64_t> opaque_order;
    std::vector<uint8_t> covered;
    std::vector<FighterLayer> layers;
    mk5stage::Dressing dressing;   // the stage's, over the scenery alone (with no layers too)
    template<class A> friend void Fields(A& a,FighterFrame& f){a(f.serial,f.underlay,f.backdrop,f.opaque_order,f.covered,f.layers);}
};

inline constexpr int fighter_margin=2;
// Columns past each side of the picture that a layer keeps for the wide frame: half of the 512 - 400 the arcade shows nobody. With the
// margin alone a body over the side was another pose at every step, and what the wide frame showed of the rest stayed at 1x.
inline constexpr int fighter_reach=56;

// In the wide frame, past the arcade's columns (move: the first one's place; source: under 0 there): a layer is shown where the
// frame's own pixel (shown) is its own, so what the game drew over it stays over it, with its smooth outline.
inline void ShowBeyond(FighterFrame& frame,const int16_t* source,const uint32_t* shown,int move,int arcade,int width,int height){
    for(const auto& l:frame.layers){
        const int right=l.x+int(l.width);if(l.x>=move&&right<=move+arcade)continue;
        const auto solid=[&](int x,int y){x-=l.x;y-=l.y;return x>=0&&y>=0&&x<int(l.width)&&y<int(l.height)&&l.pixels[size_t(y)*l.width+unsigned(x)]>>24;};
        for(int y=std::max(0,l.y);y<std::min(height,l.y+int(l.height));++y)for(int x=std::max(0,l.x);x<std::min(width,right);++x){
            const size_t i=size_t(y)*unsigned(width)+unsigned(x);const uint32_t p=l.pixels[size_t(y-l.y)*l.width+unsigned(x-l.x)];
            if(source[i]>=0||!(p>>24)||((p^shown[i])&0xffffff))continue;
            frame.covered[i]=1;frame.opaque_order[i]=0;
            for(int v=std::max(0,y-fighter_margin);v<=std::min(height-1,y+fighter_margin);++v)for(int u=std::max(0,x-fighter_margin);u<=std::min(width-1,x+fighter_margin);++u)
                if(const size_t j=size_t(v)*unsigned(width)+unsigned(u);source[j]<0&&frame.opaque_order[j]==UINT64_MAX&&!solid(u,v))frame.opaque_order[j]=0;
        }
    }
}

inline std::vector<uint32_t> ScaleFighter4x(const FighterLayer& pose){
    if(!pose.width || !pose.height || pose.pixels.size()!=size_t(pose.width)*pose.height)
        throw std::logic_error("MK5 fighter pose geometry");
    constexpr unsigned scale=mk5stage::scale;
    const auto w=pose.width+2*fighter_margin,h=pose.height+2*fighter_margin;
    const auto stride=w*scale;
    const auto xtaps=mk5stage::BicubicAxis(w),ytaps=mk5stage::BicubicAxis(h);
    std::vector<uint32_t> horizontal(size_t(stride)*h);
    std::vector<uint32_t> row(w);
    for(unsigned y=0;y<pose.height;++y){
        for(unsigned x=0;x<pose.width;++x){
            const auto pixel=pose.pixels[size_t(y)*pose.width+x];
            const auto alpha=pixel>>24;
            if(alpha==0 || alpha==255){
                row[x+fighter_margin]=alpha?pixel:0;
                continue;
            }
            uint32_t premultiplied=alpha<<24;
            for(unsigned shift=0;shift<24;shift+=8)
                premultiplied|=((((pixel>>shift)&255)*alpha+127)/255)<<shift;
            row[x+fighter_margin]=premultiplied;
        }
        auto* output=horizontal.data()+size_t(y+fighter_margin)*stride;
        for(unsigned x=0;x<stride;++x){
            const auto& t=xtaps[x];
            output[x]=mk5stage::BicubicPixel<4>(row[t.index[0]],row[t.index[1]],
                                               row[t.index[2]],row[t.index[3]],t);
        }
    }
    std::vector<uint32_t> result(size_t(stride)*h*scale);
    mk5stage::ForRows(h*scale,[&](unsigned y){
        const auto& t=ytaps[y];
        const auto* a=horizontal.data()+size_t(t.index[0])*stride;
        const auto* b=horizontal.data()+size_t(t.index[1])*stride;
        const auto* c=horizontal.data()+size_t(t.index[2])*stride;
        const auto* d=horizontal.data()+size_t(t.index[3])*stride;
        auto* output=result.data()+size_t(y)*stride;
        for(unsigned x=0;x<stride;x+=scale)
#ifdef MK5_BICUBIC_SSE2
            _mm_storeu_si128(reinterpret_cast<__m128i*>(output+x),mk5stage::BicubicTile<4>(a+x,b+x,c+x,d+x,t));
#else
            mk5stage::BicubicTile<4>(output+x,a+x,b+x,c+x,d+x,t);
#endif
        for(unsigned x=0;x<stride;++x){
            const auto pixel=output[x];
            const auto alpha=pixel>>24;
            if(alpha && alpha!=255){
                uint32_t straight=alpha<<24;
                for(unsigned shift=0;shift<24;shift+=8)
                    straight|=std::min(255u,255*((pixel>>shift)&255)/alpha)<<shift;
                output[x]=straight;
            }
        }
    });
    return result;
}

// `large`: per layer, not zero where it is drawn at 8x instead (mk5_fighter_8x.hpp) and left out here.
// In a frame with a light, 254 is the alpha of its whole pixels and 255 of all others'. What covers half a pixel decides.
inline bool LightHere(const FighterLayer& layer,uint32_t alpha,uint32_t under){return alpha>=128?layer.light:under>>24==254;}
inline uint32_t LightMark(uint32_t pixel,bool light){return pixel>>24<254?pixel:(pixel&0xffffff)|(light?254u:255u)<<24;}
inline void ComposeFighters4x(std::vector<uint32_t>& image,unsigned width,unsigned height,
                              const std::vector<FighterLayer>& layers,
                              const std::vector<uint64_t>& opaque_order={},const std::vector<uint8_t>& large={},bool scene=false){
    constexpr int scale=mk5stage::scale;
    const int w=int(width)*scale,h=int(height)*scale;
    if(!width || !height || image.size()!=size_t(w)*h ||
       (!opaque_order.empty() && opaque_order.size()!=size_t(width)*height))
        throw std::logic_error("MK5 fighter frame geometry");
    const bool lit=scene&&std::any_of(layers.begin(),layers.end(),[](const FighterLayer& l){return l.light;});
    for(const auto& layer:layers){
        if(!layer.width || !layer.height || layer.pixels.size()!=size_t(layer.width)*layer.height)
            throw std::logic_error("MK5 fighter layer geometry");
        if(const size_t at=size_t(&layer-layers.data());at<large.size()&&large[at])continue;
        const int margin=layer.smooth?fighter_margin:0;
        const int left=(layer.x-margin)*scale,top=(layer.y-margin)*scale;
        const int stride=(int(layer.width)+2*margin)*scale;
        const int bottom=top+(int(layer.height)+2*margin)*scale;
        const auto scaled=layer.smooth?ScaleFighter4x(layer):std::vector<uint32_t>{};
        const int first=std::max(0,top),last=std::min(h,bottom);
        if(first<last)mk5stage::ForRows(unsigned(last-first),[&](unsigned row){const int y=first+int(row);
            for(int x=std::max(0,left);x<std::min(w,left+stride);++x){
                const auto source=layer.smooth?scaled[size_t(y-top)*stride+x-left]:
                    layer.pixels[size_t((y-top)/scale)*layer.width+(x-left)/scale];
                const auto alpha=source>>24;
                if(!alpha)continue;
                if(!opaque_order.empty() && opaque_order[size_t(y/scale)*width+x/scale]>=layer.order)
                    continue;
                auto& dest=image[size_t(y)*w+x];
                const bool light=LightHere(layer,alpha,dest);
                if(alpha==255){dest=lit?LightMark(source,light):source;continue;}
                // Over the GPU's scene (SceneBase4x) the coverage adds up in the alpha; over a pixel of its own (1/255) it is whole.
                const uint32_t under=dest>>24;uint32_t result=scene&&under!=1?std::max(2u,alpha+(under*(255-alpha)+127)/255)<<24:0xff000000;
                for(unsigned shift=0;shift<24;shift+=8){
                    const auto from=(source>>shift)&255,over=(dest>>shift)&255;
                    result|=((from*alpha+over*(255-alpha)+127)/255)<<shift;
                }
                dest=lit?LightMark(result,light):result;
            }
        });
    }
}

// What lies over a stage painted on the GPU, before the fighters: nothing on the scenery, each other pixel its colour with
// alpha 1/255 (the shader shows the source image there).
inline void SceneBase4x(const mk5stage::StagePass& stage,const std::vector<uint32_t>& colours,unsigned width,unsigned height,std::vector<uint32_t>& result){
    constexpr unsigned scale=mk5stage::scale;if(stage.kinds.size()!=size_t(width)*height||colours.size()!=stage.kinds.size())throw std::logic_error("MK5 stage pass geometry");
    result.resize(stage.kinds.size()*scale*scale);
    mk5stage::ForRows(height*scale,[&](unsigned y){for(unsigned x=0;x<width;++x){const size_t i=size_t(y/scale)*width+x;
        std::fill_n(result.data()+size_t(y)*width*scale+x*scale,scale,stage.kinds[i]&mk5stage::kStageFront?0x01000000u|(colours[i]&0xffffff):0u);}});
}
// The arcade's scenery beside what lies over a painted stage takes that one's colour: the filters read across a pixel's edge, and
// the hidden scenery showed there as a line of light.
inline void HideBeside(const mk5stage::StagePass& stage,std::vector<uint32_t>& colours,unsigned width){
    const size_t n=std::min(stage.kinds.size(),colours.size());const auto front=[&](size_t i){return (stage.kinds[i]&mk5stage::kStageFront)!=0;};
    // A read that rounds goes right or down: the pixel on the left is the one meant, then the one above.
    for(size_t i=0;i<n;++i)if(!front(i)){const unsigned x=unsigned(i%width);
        if(x&&front(i-1))colours[i]=colours[i-1];else if(i>=width&&front(i-width))colours[i]=colours[i-width];
        else if(x+1<width&&i+1<n&&front(i+1))colours[i]=colours[i+1];else if(i+width<n&&front(i+width))colours[i]=colours[i+width];}
}
// Into result (every pixel written; mk5stage::Bicubic4x keeps a same-sized result's memory).
inline void ComposeFighterFrame4x(const FighterFrame& frame,unsigned width,unsigned height,std::vector<uint32_t>& result,
                                  const std::vector<uint8_t>& large={}){
    constexpr unsigned scale=mk5stage::scale;
    const size_t area=size_t(width)*height;
    if(!frame.serial || frame.underlay.size()!=area || frame.covered.size()!=area ||
       frame.opaque_order.size()!=area || frame.layers.empty())
        throw std::logic_error("MK5 incomplete fighter frame");
    if(frame.backdrop.empty())result.resize(area*scale*scale);
    else mk5stage::Bicubic4x(frame.underlay,frame.backdrop,width,height,result);
    mk5stage::ForRows(height*scale,[&](unsigned y){
        for(unsigned x=0;x<width;++x){
            const auto pixel=size_t(y/scale)*width+x;
            auto* tile=result.data()+size_t(y)*width*scale+x*scale;
            if(frame.backdrop.empty())std::fill_n(tile,scale,frame.underlay[pixel]&0xffffff);
            if(frame.covered[pixel])
                for(unsigned dx=0;dx<scale;++dx)tile[dx]|=0xff000000;
        }
    });
    mk5stage::DrawDressing4x(result,width,height,frame.dressing);
    ComposeFighters4x(result,width,height,frame.layers,frame.opaque_order,large);
}
inline std::vector<uint32_t> ComposeFighterFrame4x(const FighterFrame& frame,unsigned width,unsigned height){
    std::vector<uint32_t> result;ComposeFighterFrame4x(frame,width,height,result);return result;
}
}
