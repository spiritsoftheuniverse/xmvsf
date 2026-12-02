// XMVSF native 384x224 character-select composition.
// The nine 384x224 PNGs are coordinate maps, not manually rebuilt UI.
// Canvas is composed at CPS-2 resolution and presented through the existing
// Presenter::Show path (including F6, F10, reveal overlay and aspect scaling).
#pragma once
#include "xmvsf_home.h"
#include "xmvsf_character_select_backdrop.h"
#include "xmvsf_character_select_layout.h"
#include "xmvsf_selection_palette.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace port::xmvsf_home {
class CharacterSelectScreen {
    CharacterSelectBackdrop background_;
    CharacterSelectPortraitBackdrop portraitVideo_{"menu/characterselect/portraitbackground.fdb"};
    Image characters_, grid_, p1Cursor_, p2Cursor_, maskL_, maskR_, stageBrace_, controls_;
    bool controlsShown_[2]{};
    uint64_t controlsSince_[2]{}, lastControlsFrame_=0;
    std::array<Image, 18> portraits_{};
    std::array<std::array<Image,9>,18> coloredPortraits_{},coloredGrid_{};
    std::array<Image, 18> stageThumbs_{};
    std::vector<std::string> stageNames_;
    Image canvas_;
    bool loaded_ = false;
    bool valid_ = false;

    static Image Source(const char *name) {
        return LoadPng(name);
    }
    static Image Layer(const char *name) {
        return LoadPng((std::string("menu/characterselect/screencomposition/") + name).c_str());
    }
    static bool NativeLayer(const Image &image) {
        return image.Valid() && image.width == 384 && image.height == 224;
    }
    static bool NativePortrait(const Image &image) {
        return image.Valid() && image.width == 160 && image.height == 120;
    }
    // The two mask PNGs define the actual transparent panel silhouettes.
    // Ignore the opposite-side white blocking areas of those masks.
    void AnimatedPanel(const Image &video, const Image &mask, bool left) {
        if (!video.Valid() || !mask.Valid() || !canvas_.Valid()) return;
        const int atX = left ? 6 : 218;
        constexpr int atY = 6;
        constexpr int cropY = 20; // 160x160 animation, 160x120 visible portrait canvas
        Image masked;
        masked.width = 160;
        masked.height = 120;
        masked.pixels.resize(160u * 120u, 0u);
        for (int y = 0; y < 120; ++y) {
            for (int x = 0; x < 160; ++x) {
                const std::uint32_t coverage =
                    mask.pixels[static_cast<size_t>(atY + y) * 384u + static_cast<size_t>(atX + x)] >> 24;
                if (coverage == 0u) continue;
                const std::uint32_t src =
                    video.pixels[static_cast<size_t>(y + cropY) * 160u + static_cast<size_t>(x)];
                const unsigned a = (src >> 24) * coverage / 255u;
                const unsigned red = src & 255u;
                const unsigned green = (src >> 8) & 255u;
                const unsigned blue = (src >> 16) & 255u;
                // Blue animation turns into red on P1. P2 keeps native blue.
                const unsigned outR = left ? blue : red;
                const unsigned outG = left ? green / 2u : green;
                const unsigned outB = left ? red : blue;
                masked.pixels[static_cast<size_t>(y) * 160u + static_cast<size_t>(x)] =
                    (a << 24) | (outB << 16) | (outG << 8) | outR;
            }
        }
        Blit(canvas_.pixels, 384, 224, masked, {0,0,160,120}, {atX,atY,160,120});
        // The supplied red/blue mask artwork retains its frame/detail without
        // covering the animation; its opposite-side blockers are cropped out.
        Blit(canvas_.pixels, 384, 224, mask, {atX,atY,160,120},
             {atX,atY,160,120}, 255, 58);
    }
    void Cursor(const Image &source, int sourceIndex, int targetIndex) {
        const int dx = xmvsf_select::X(targetIndex) - xmvsf_select::X(sourceIndex);
        const int dy = xmvsf_select::Y(targetIndex) - xmvsf_select::Y(sourceIndex);
        Blit(canvas_.pixels, 384, 224, source, {0,0,384,224},
             {dx,dy,384,224});
    }
    // Original 384x224 authored overlay, no filtered scaling. Recolor
    // only the nine swatch cells; all check/X/button/dotted ink is source art.
    void Controls(unsigned side, unsigned id, bool selecting, uint64_t frame) {
        if(!selecting){controlsShown_[side]=false;return;}
        if(!NativeLayer(controls_))return;
        if(!controlsShown_[side]){controlsShown_[side]=true;controlsSince_[side]=frame;}
        const unsigned reveal=unsigned(std::min<uint64_t>(16,frame-controlsSince_[side]+1));
        static constexpr unsigned bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
        const auto& catalog=xmvsf_select_palette::Current();
        const unsigned selected=catalog.Selected(side,id);
        // Pixel-space source layout: left x35..38, right x345..348;
        // nine 4x4 swatches, y137..212, stride 9.
        const int stripX=side?345:35;
        const int buttonX=side?367:16;
        const auto intensity=[frame](float offset){
            constexpr float tau=6.28318530718f;
            return 0.9f+0.1f*std::cos(tau*(float(frame%72u)/72.f-offset));
        };
        const auto shade=[](uint32_t c,float v){
            return (c&0xff000000u)|uint32_t(float(c&255u)*v)|
                (uint32_t(float((c>>8)&255u)*v)<<8)|
                (uint32_t(float((c>>16)&255u)*v)<<16);
        };
        for(int y=130;y<224;++y)for(int x=side?341:0;x<(side?384:43);++x){
            if(bayer[(y&3)*4+(x&3)]>=reveal)continue;
            uint32_t c=controls_.pixels[size_t(y)*384+x];
            if(!(c>>24))continue;
            const int row=(y-137)/9;
            const bool swatch=x>=stripX&&x<stripX+4&&y>=137&&row<9&&(y-137)%9<4;
            if(swatch){
                const auto* slot=catalog.Get(id,unsigned(row));
                c=slot?slot->swatch:0xff303030u;
                c=shade(c,intensity(float(row)/9.f));
            }else{
                // All pixels of one face button share a value. The actual
                // four artwork bounds are 9x9, not a radial per-pixel fade.
                const int dx=x-buttonX;
                const bool strip=side?x>=343&&x<=351:x>=32&&x<=40;
                float phase=0.f;
                if(strip){
                    const int stripRow=std::clamp((y-135)/9,0,8);
                    phase=float(stripRow)/9.f;
                }else if(dx>=-4&&dx<=4&&y>=164&&y<=172)phase=0.f; // Y, top
                else if(dx>=4&&dx<=12&&y>=171&&y<=179)phase=side?.75f:.25f; // B
                else if(dx>=-4&&dx<=4&&y>=178&&y<=186)phase=.5f; // A
                else if(dx>=-12&&dx<=-4&&y>=171&&y<=179)phase=side?.25f:.75f; // X
                else {
                    // The source dots travel UP each branch, then INWARD
                    // along the horizontal connection to the swatches.
                    const int lineY=side?156:157;
                    const int inward=side?367-x:x-8;
                    const float distance=float(std::max(0,170-y)+
                        (y<=lineY?std::max(0,inward):0));
                    phase=distance/36.f;
                }
                c=shade(c,intensity(phase));
            }
            Blend(canvas_.pixels[size_t(y)*384+x],c);
        }
        // An outline identifies the remembered slot without changing its
        // color or adding another swatch to the authored nine.
        if(catalog.Get(id,selected)){
            const int sy=137+int(selected)*9;
            for(int y=sy-1;y<=sy+4;++y)for(int x=stripX-1;x<=stripX+4;++x)
                if((x==stripX-1||x==stripX+4||y==sy-1||y==sy+4)&&
                   bayer[(y&3)*4+(x&3)]<reveal)
                    Blend(canvas_.pixels[size_t(y)*384+x],0xffeeeeeeu);
        }
    }
    const Image& ColoredPortrait(unsigned cell,unsigned choice){
        const auto id=xmvsf_select::kSlots[cell].rom;
        const auto& catalog=xmvsf_select_palette::Current();
        const auto* base=catalog.Get(id,0);const auto* selected=catalog.Get(id,choice);
        if(!choice||!base||!selected)return portraits_[cell];
        auto& result=coloredPortraits_[cell][choice];
        if(!result.Valid()){
            result=portraits_[cell];
            for(int y=0;y<result.height;++y)for(int x=0;x<result.width;++x){
                auto& pixel=result.pixels[size_t(y)*result.width+x];
                pixel=xmvsf_select_palette::ProjectSelectorPortraitPixel(id,pixel,unsigned(x),unsigned(y),*base,*selected);
            }
        }
        return result;
    }
    void PrepareGridColors(const std::array<unsigned,18>& choices){
        const auto& catalog=xmvsf_select_palette::Current();
        for(unsigned cell=0;cell<xmvsf_select::kSlots.size();++cell){
            const auto id=xmvsf_select::kSlots[cell].rom;
            const unsigned choice=choices[cell];
            const auto* base=catalog.Get(id,0);const auto* selected=catalog.Get(id,choice);
            if(!choice||!base||!selected)continue;
            const int x=xmvsf_select::X(int(cell)),y=xmvsf_select::Y(int(cell));
            auto& result=coloredGrid_[cell][choice];
            if(!result.Valid()){
                result.width=xmvsf_select::kStepX;result.height=xmvsf_select::kStepY;
                result.pixels.resize(size_t(result.width)*result.height);
                for(int j=0;j<result.height;++j)for(int i=0;i<result.width;++i)
                    result.pixels[size_t(j)*result.width+i]=xmvsf_select_palette::ProjectGridPixel(id,
                        characters_.pixels[size_t(y+j)*384+x+i],unsigned(i),unsigned(j),*base,*selected);
            }
        }
    }
    void DrawGridColors(unsigned p1,unsigned p2,bool showP1,bool showP2,
                        bool cursorP1,bool cursorP2,unsigned firstP1,unsigned firstP2,bool trainingRoster){
        const auto& catalog=xmvsf_select_palette::Current();
        std::array<unsigned,18> choices{};
        for(unsigned cell=0;cell<choices.size();++cell){
            const unsigned id=xmvsf_select::kSlots[cell].rom;
            choices[cell]=catalog.DisplayChoice(id,p1,p2,
                cursorP1,cursorP2,firstP1,firstP2,showP1,showP2,trainingRoster);
        }
        // Rendering is read-only. X/Y is the sole palette-memory editor;
        // no hover-dependent writes, no per-frame disk churn.
        PrepareGridColors(choices);
        for(unsigned cell=0;cell<xmvsf_select::kSlots.size();++cell){
            const unsigned choice=choices[cell];
            const auto& img=coloredGrid_[cell][choice];
            const int x=xmvsf_select::X(int(cell)),y=xmvsf_select::Y(int(cell));
            const Rect rect{x,y,xmvsf_select::kStepX,xmvsf_select::kStepY};
            if(choice&&img.Valid())Blit(canvas_.pixels,384,224,img,{0,0,img.width,img.height},rect);
            else Blit(canvas_.pixels,384,224,characters_,rect,rect);
        }
        // Preserve any authored ink outside the cell rectangles.
        for(int y=0;y<224;++y)for(int x=0;x<384;++x)
            if(x<xmvsf_select::kX0||x>=xmvsf_select::kX0+9*xmvsf_select::kStepX||
               y<xmvsf_select::kY0||y>=xmvsf_select::kY0+2*xmvsf_select::kStepY)
                Blend(canvas_.pixels[size_t(y)*384+x],characters_.pixels[size_t(y)*384+x]);
    }
    bool LoadArt() {
        if (loaded_) return valid_;
        loaded_ = true;
        characters_ = Layer("Characters.png");
        grid_ = Layer("character grid.png");
        p1Cursor_ = Layer("1p Selector.png");
        p2Cursor_ = Layer("2p Selector.png");
        maskL_ = Layer("Portrait Mask L.png");
        maskR_ = Layer("Portrait Mask R.png");
        stageBrace_ = Layer("Stage Brace.png");
        controls_ = Layer("controlpalette.png");
        valid_ = NativeLayer(characters_) && NativeLayer(grid_) &&
            NativeLayer(p1Cursor_) && NativeLayer(p2Cursor_) &&
            NativeLayer(maskL_) && NativeLayer(maskR_) &&
            NativeLayer(stageBrace_);
        for (unsigned i = 0; i < portraits_.size(); ++i) {
            const std::string file = std::string("menu/characterselect/portraits/") +
                xmvsf_select::kSlots[i].portrait;
            portraits_[i] = Source(file.c_str());
            valid_ = NativePortrait(portraits_[i]) && valid_;
            // Extracted portrait sheets retain an opaque hot-magenta key
            // behind Ryu/Akuma/etc. Clear that key at runtime so the new
            // portrait FDB remains visible; never rewrite the source PNG.
            if (portraits_[i].Valid())
                for (auto &pixel : portraits_[i].pixels) {
                    const unsigned red = pixel & 255u;
                    const unsigned green = (pixel >> 8) & 255u;
                    const unsigned blue = (pixel >> 16) & 255u;
                    if (red >= 240u && green <= 25u && blue >= 240u)
                        pixel &= 0x00ffffffu;
                }
        }
        for (int i = 0; i < 11; ++i)
            stageThumbs_[static_cast<size_t>(i)] =
                Source((std::string("stagethumbs/") + std::to_string(i) + ".png").c_str());
        constexpr const char *extra[] = {
            "01_wilystage.png", "02_finaldestination.png", "03_guilestage.png",
            "04_sigmastage.png", "05_akumastage.png", "06_ryustage.png",
            "07_boomerstage.png"
        };
        for (int i = 0; i < 7; ++i)
            stageThumbs_[static_cast<size_t>(i + 11)] =
                Source((std::string("stagethumbs/xmvsf2/") + extra[i]).c_str());
        if (const auto file = FindAsset("stagethumbs/levelnames.csv"); !file.empty()) {
            std::ifstream stream(file);
            std::string line;
            while (std::getline(stream, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!line.empty()) stageNames_.push_back(line);
            }
        }
        if(valid_){
            std::array<unsigned,18> initialChoices{};
            for(unsigned cell=0;cell<initialChoices.size();++cell)
                initialChoices[cell]=xmvsf_select_palette::Current().GridSelected(xmvsf_select::kSlots[cell].rom);
            PrepareGridColors(initialChoices); // all remembered cells ready before the first visible frame
        }
        if (!valid_)
            std::fprintf(stderr, "XMVSF character select: incomplete native composition/portraits\n");
        return valid_;
    }
public:
    ~CharacterSelectScreen() { Release(); }
    // Kick asynchronous decode while the main menu is still showing.
    // Both FDBs are ready before most users enter selection, avoiding
    // a one-frame flash of the original ROM chooser while decoding.
    bool Preload(SDL_Renderer *renderer) {
        return renderer && LoadArt() && background_.Open(renderer) &&
               portraitVideo_.Open(renderer);
    }
    void Release() {
        background_.Close();
        portraitVideo_.Close();
        canvas_ = {};
    }
    // Character IDs come from the ROM choosing records, not image order.
    // stageVisible is false until an observed ROM stage-announcement signal;
    // never display the brace from a guessed frame count.
    const Image *Build(SDL_Renderer *renderer, std::uint64_t nativeFrames,
                       std::uint16_t p1, std::uint16_t p2, bool showP1,
                       bool showP2, bool cursorP1, bool cursorP2,
                       const Font &font, bool stageVisible = false,
                       int stageIndex = -1,
                       std::uint16_t firstP1 = 0xFFFFu,
                       std::uint16_t firstP2 = 0xFFFFu,
                       bool controlsP1 = true, bool controlsP2 = true,
                       bool trainingRoster = false,
                       bool announcement = false, bool cpuOpponent = false,
                       const uint32_t* nativeFighters = nullptr,
                       unsigned gridCoverage = 64u,
                       bool retainedP1 = false,bool retainedP2 = false,
                       int pointPaletteP1 = -1,int pointPaletteP2 = -1) {
        if (!renderer || !LoadArt() || !background_.Open(renderer) ||
            !portraitVideo_.Open(renderer)) return nullptr;
        const Image *base = background_.Frame(nativeFrames);
        if (!base) return nullptr;
        canvas_ = *base;
        const Image *portraitFrame = portraitVideo_.Frame(nativeFrames);
        if (portraitFrame) {
            AnimatedPanel(*portraitFrame, maskL_, true);
            AnimatedPanel(*portraitFrame, maskR_, false);
        }
        const int a = xmvsf_select::Find(p1);
        const int b = xmvsf_select::Find(p2);
        const unsigned portraitP1=announcement?firstP1:p1;
        const unsigned portraitP2=announcement?firstP2:p2;
        const int pa=xmvsf_select::Find(portraitP1),pb=xmvsf_select::Find(portraitP2);
        // The point portrait and the animated sprites use the same
        // accepted costume. Only an editable hover reads saved preferences.
        const auto& catalog=xmvsf_select_palette::Current();
        const unsigned paletteP1=(announcement||retainedP1)?
            unsigned(std::max(0,pointPaletteP1)):catalog.Selected(0,portraitP1);
        const unsigned paletteP2=(announcement||retainedP2||cpuOpponent)?
            unsigned(std::max(0,pointPaletteP2)):catalog.Selected(1,portraitP2);
        if (showP1 && pa >= 0) {
            const Image &portrait = ColoredPortrait(static_cast<unsigned>(pa),paletteP1);
            Blit(canvas_.pixels, 384, 224, portrait, {0,0,160,120}, {6,6,160,120});
        }
        if (showP2 && pb >= 0) {
            const Image &portrait = ColoredPortrait(static_cast<unsigned>(pb),paletteP2);
            Blit(canvas_.pixels, 384, 224, portrait, {0,0,160,120}, {218,6,160,120});
        }
        // Native animated fighters sit over the large portrait panels,
        // but below every authored grid pixel and its frame.
        if(nativeFighters)
            for(size_t i=0;i<canvas_.pixels.size();++i)Blend(canvas_.pixels[i],nativeFighters[i]);
        // Dissolve only the authored grid artwork, in native pixel space.
        // Later matchups have coverage zero from their first frame.
        if(gridCoverage){
            std::vector<uint32_t> underneath;
            if(gridCoverage<64u)underneath=canvas_.pixels;
            DrawGridColors(p1,p2,showP1,showP2,cursorP1,cursorP2,firstP1,firstP2,trainingRoster);
            Blit(canvas_.pixels, 384, 224, grid_, {0,0,384,224}, {0,0,384,224});
            if(gridCoverage<64u){
                static constexpr unsigned bayer[64]={
                    0,32,8,40,2,34,10,42,48,16,56,24,50,18,58,26,
                    12,44,4,36,14,46,6,38,60,28,52,20,62,30,54,22,
                    3,35,11,43,1,33,9,41,51,19,59,27,49,17,57,25,
                    15,47,7,39,13,45,5,37,63,31,55,23,61,29,53,21};
                for(int y=0;y<224;++y)for(int x=0;x<384;++x)
                    if(bayer[(y&7)*8+(x&7)]>=gridCoverage)
                        canvas_.pixels[size_t(y)*384+x]=underneath[size_t(y)*384+x];
            }
        }
        const bool ink = (nativeFrames / 4u) % 2u == 0u;
        // Once pick 1 is confirmed it remains visibly outlined while
        // the movable selector blinks for pick 2. The second confirmed
        // selector ALSO stays visible permanently instead of vanishing.
        // Both positions come from the authoritative custom pick IDs,
        // never the ROM's transient native cursor or pending pick RAM.
        const int fixedP1 = xmvsf_select::Find(firstP1);
        const int fixedP2 = xmvsf_select::Find(firstP2);
        if (!announcement && !retainedP1 && showP1 && fixedP1 >= 0 && (cursorP1 || fixedP1 != a))
            Cursor(p1Cursor_, 9, fixedP1);
        if (!announcement && !retainedP2 && showP2 && fixedP2 >= 0 && (cursorP2 || fixedP2 != b))
            Cursor(p2Cursor_, 8, fixedP2);
        if (!announcement && !retainedP1 && showP1 && a >= 0 && (!cursorP1 || ink))
            Cursor(p1Cursor_, 9, a);
        if (!announcement && !retainedP2 && showP2 && b >= 0 && (!cursorP2 || ink))
            Cursor(p2Cursor_, 8, b);
        if (showP1 && pa >= 0)
            font.Text(canvas_.pixels, 384, 224,
                      xmvsf_select::kSlots[static_cast<size_t>(pa)].name,
                      86, 115, 0.78f, 255, 1);
        if (showP2 && pb >= 0)
            font.Text(canvas_.pixels, 384, 224,
                      xmvsf_select::kSlots[static_cast<size_t>(pb)].name,
                      298, 115, 0.78f, 255, 1);
        if (stageVisible && stageIndex >= 0 &&
            stageIndex < static_cast<int>(stageThumbs_.size()) &&
            stageThumbs_[static_cast<size_t>(stageIndex)].Valid()) {
            const Image &thumb = stageThumbs_[static_cast<size_t>(stageIndex)];
            Blit(canvas_.pixels, 384, 224, thumb,
                 {0,0,thumb.width,thumb.height}, {154,36,76,75});
            Blit(canvas_.pixels, 384, 224, stageBrace_, {0,0,384,224}, {0,0,384,224});
            if (stageIndex < static_cast<int>(stageNames_.size())) {
                const auto &name = stageNames_[static_cast<size_t>(stageIndex)];
                const int measured = std::max(1, font.Measure(name.c_str()));
                const float size = std::min(0.59f, 76.0f / measured);
                font.Text(canvas_.pixels, 384, 224, name.c_str(),
                          192, 151, size, 255, 1);
            }
        }
        // Control ink is independent of the frozen portrait/selector.
        // A new selection or training handoff begins a fresh dither.
        if(nativeFrames<lastControlsFrame_)controlsShown_[0]=controlsShown_[1]=false;
        lastControlsFrame_=nativeFrames;
        Controls(0,p1,showP1&&cursorP1&&controlsP1,nativeFrames);
        Controls(1,p2,showP2&&cursorP2&&controlsP2,nativeFrames);
        return &canvas_;
    }
};
} // namespace port::xmvsf_home
