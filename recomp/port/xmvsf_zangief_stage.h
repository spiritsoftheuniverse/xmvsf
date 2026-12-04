// Big Factory: authored CPS1 Zangief layers, native CPS2 donor camera.
#pragma once
#include "xmvsf_stage_raster.h"
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace port::xmvsf_home::zangief_stage {
constexpr int W=384,H=224;
constexpr int ArtW=1024,ArtH=512;
// The authored canvas is right-registered to the 768px playable world,
// like the preceding SF2 stages. Floor and foreground are full-speed;
// the rear factory moves at 45% horizontally. All share native Y.
inline constexpr int X(int width,int camera,int rate){
    return W-width+(384-std::clamp(camera,0,384))*rate/100;
}
inline constexpr int Y(int height,int camera){
    return H-height+256-std::clamp(camera,-14,256);
}
static_assert(X(ArtW,0,100)==-256 && X(ArtW,384,100)==-640);
static_assert(X(ArtW,0,45)==-468 && X(ArtW,384,45)==-640);
static_assert(Y(ArtH,256)+ArtH==H && Y(ArtH,-14)==-18);
template<class Image> class State {
    std::array<Image,3> art_{};
    std::vector<uint32_t> foreground_;
public:
    void Clear(){art_={};foreground_.clear();}
    template<class Loader> void Load(Loader load){
        Clear();
        const std::string root="../cps1_extractor/exports/sf2hf/stages/06_Zangief/";
        for(unsigned i=0;i<art_.size();++i){
            const auto path=root+"zs_scroll"+std::to_string(i+1)+".png";
            auto& a=art_[i];a=load(path);
            if(!a.Valid()||a.width!=ArtW||a.height!=ArtH)
                throw std::runtime_error("Big Factory expects authored 1024x512 PNG: "+path);
        }
        std::fprintf(stderr,"Big Factory: 3 authored scrolls loaded; zero bottom padding\n");
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y){
        for(int layer=3;layer>=2;--layer){
            const auto& a=art_[size_t(layer-1)];
            const int left=X(a.width,x,layer==3?45:100),top=Y(a.height,y);
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{left,top,a.width,a.height});
        }
        // Exact source alpha, composited after native fighters/FX by the
        // existing foreground pass; custom HC HUD remains above it.
        foreground_.assign(size_t(W)*H,0u);
        const auto& a=art_[0];
        const int left=X(a.width,x,100),top=Y(a.height,y);
        for(int py=std::max(0,top);py<std::min(H,top+a.height);++py)
            for(int px=std::max(0,left);px<std::min(W,left+a.width);++px)
                foreground_[size_t(py)*W+px]=a.pixels[size_t(py-top)*a.width+px-left];
    }
    const uint32_t* ForegroundLine(int line)const{
        if(line<0||line>=H||foreground_.size()!=size_t(W)*H)return nullptr;
        return foreground_.data()+size_t(line)*W;
    }
};
}
