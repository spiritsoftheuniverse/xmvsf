// Original Stage23/41 card renderer, translated from SDL2 rectangles to SDL3.
// The game is never drawn through this pane; its native texture remains separate.
#pragma once
#include "xmvsf_home.h"
#include "../games/xmvsf/src/frame_data_float.h"
namespace port::xmvsf_home::frame_pane {
// Pane coordinates are logical 240x540. Translate primitives explicitly
// into physical output pixels, rather than mixing a scaled SDL viewport
// with a physical-pixel origin (which can place the pane offscreen).
inline SDL_FRect paneDest{};
inline void Fill(SDL_Renderer* r,const SDL_Rect* q){
    const float sx=paneDest.w/240.f,sy=paneDest.h/540.f;
    const SDL_FRect a{paneDest.x+q->x*sx,paneDest.y+q->y*sy,q->w*sx,q->h*sy};
    SDL_RenderFillRect(r,&a);
}
inline void Line(SDL_Renderer* r,int x1,int y1,int x2,int y2){
    const SDL_Rect a{std::min(x1,x2),std::min(y1,y2),std::abs(x2-x1)+1,std::abs(y2-y1)+1};
    Fill(r,&a);
}
inline void Point(SDL_Renderer* r,int x,int y){Line(r,x,y,x,y);}
inline void Outline(SDL_Renderer* r,const SDL_Rect* q){
    Line(r,q->x,q->y,q->x+q->w-1,q->y);
    Line(r,q->x,q->y+q->h-1,q->x+q->w-1,q->y+q->h-1);
    Line(r,q->x,q->y,q->x,q->y+q->h-1);
    Line(r,q->x+q->w-1,q->y,q->x+q->w-1,q->y+q->h-1);
}
struct XM23Glyph { char c; unsigned char rows[7]; };
static const XM23Glyph xm23Font[] = {
    {'A', {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'B', {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}},
    {'C', {0x0f, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0f}},
    {'D', {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}},
    {'E', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}},
    {'F', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}},
    {'G', {0x0f, 0x10, 0x10, 0x17, 0x11, 0x11, 0x0f}},
    {'H', {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'I', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0c}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}},
    {'M', {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'P', {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}},
    {'Q', {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d}},
    {'R', {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}},
    {'S', {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}},
    {'T', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11}},
    {'X', {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}},
    {'0', {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}},
    {'1', {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'2', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}},
    {'3', {0x1e, 0x01, 0x01, 0x06, 0x01, 0x01, 0x1e}},
    {'4', {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}},
    {'5', {0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x1e}},
    {'6', {0x0f, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', {0x1f, 0x01, 0x02, 0x04, 0x04, 0x04, 0x04}},
    {'8', {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}},
    {'9', {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x1e}},
    {'+', {0x00,0x04,0x04,0x1f,0x04,0x04,0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}},
    {':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c}},
    {'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
    {'>', {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10}},
    {'?', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},
};
static inline const unsigned char* xm23Glyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    for (unsigned i=0;i<sizeof(xm23Font)/sizeof(xm23Font[0]);++i)
        if(xm23Font[i].c==ch) return xm23Font[i].rows;
    return nullptr;  // Spaces are deliberately blank.
}
static inline void xm23DrawTextSized(SDL_Renderer* r,const char* text,int x,int y,int maxWidth,int requestPixel=2) {
    if(!r || !text)return;
    const int length=(int)std::strlen(text);
    // Use the same original small SF2 atlas as the Training menu.
    // Only fall back to the original 5x7 glyphs if the source is absent.
    static const Font source=[](){Font f;f.Load("sf2fontsmall.png",8);return f;}();
    if(source.sheet.Valid()){
        const int scale=source.Measure(text)*std::max(1,requestPixel)>maxWidth?1:std::max(1,requestPixel);
        int pen=x;
        for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p){
            const auto& g=source.glyphs[*p<128?*p:32u];
            if(pen+g.rect.w*scale>x+maxWidth)break;
            for(int yy=0;yy<g.rect.h;++yy)for(int xx=0;xx<g.rect.w;++xx){
                const auto c=source.sheet.pixels[size_t(g.rect.y+yy)*source.sheet.width+g.rect.x+xx];
                if(!(c>>24))continue;
                SDL_SetRenderDrawColor(r,Uint8((c&255u)*235u/255u),Uint8(((c>>8)&255u)*235u/255u),
                    Uint8(((c>>16)&255u)*235u/255u),Uint8(c>>24));
                const SDL_Rect dot{pen+xx*scale,y+yy*scale,scale,scale};
                Fill(r,&dot);
            }
            pen+=g.advance*scale;
        }
        return;
    }
    const int pixel=(length*6*requestPixel>maxWidth)?1:requestPixel;
    const int step=6*pixel;
    // A subtle dark shadow matches the native menu without FBNeo font APIs.
    for(int pass=0;pass<2;++pass) {
        SDL_SetRenderDrawColor(r,pass?210:0,pass?225:0,pass?255:0,255);
        int pen=x+(pass?0:pixel/2);
        const int top=y+(pass?0:pixel/2);
        for(const char* p=text;*p && pen+5*pixel<=x+maxWidth;++p,pen+=step) {
            const unsigned char* rows=xm23Glyph(*p);
            if(!rows)continue;
            for(int row=0;row<7;++row)for(int col=0;col<5;++col) {
                if(rows[row] & (1u<<(4-col))) {
                    SDL_Rect dot={pen+col*pixel,top+row*pixel,pixel,pixel};
                    Fill(r,&dot);
                }
            }
        }
    }
}

// Palette-constrained colored pixel text, with a subtle dark shadow.
// S = yellow, A = green, numeric values = light peach. Single source glyphs.
static inline void xm32ColoredText(SDL_Renderer* r,const char* value,int x,int y,int px,
                                  Uint8 red,Uint8 green,Uint8 blue){
    if(!r||!value)return;
    for(int pass=0;pass<2;++pass){
        SDL_SetRenderDrawColor(r,pass?red:0,pass?green:0,pass?blue:0,255);
        int xx=x+(pass?0:1),yy=y+(pass?0:1),pen=xx;
        for(const char* t=value;*t;++t,pen+=6*px){
            const unsigned char* glyph=xm23Glyph(*t);
            if(!glyph)continue;
            for(int row=0;row<7;++row)for(int col=0;col<5;++col)
                if(glyph[row]&(1u<<(4-col))){
                    SDL_Rect dot={pen+col*px,yy+row*px,px,px};
                    Fill(r,&dot);
                }
        }
    }
}
// Single-pixel rounded rectangular outline and dark navy card fill.
static inline void xm39RoundedCard(SDL_Renderer* r,const SDL_Rect& a){
    SDL_SetRenderDrawColor(r,10,20,39,225);
    SDL_Rect inner={a.x+1,a.y,a.w-2,a.h};Fill(r,&inner);
    SDL_Rect mid={a.x,a.y+1,a.w,a.h-2};Fill(r,&mid);
    SDL_SetRenderDrawColor(r,83,119,165,255);
    Line(r,a.x+2,a.y,a.x+a.w-3,a.y);
    Line(r,a.x+2,a.y+a.h-1,a.x+a.w-3,a.y+a.h-1);
    Line(r,a.x,a.y+2,a.x,a.y+a.h-3);
    Line(r,a.x+a.w-1,a.y+2,a.x+a.w-1,a.y+a.h-3);
    Point(r,a.x+1,a.y+1);
    Point(r,a.x+a.w-2,a.y+1);
    Point(r,a.x+1,a.y+a.h-2);
    Point(r,a.x+a.w-2,a.y+a.h-2);
}
// Stable input display: only actual pressed directions and buttons.
static inline void xm41AppendInput(char* out,unsigned cap,const char* part){
    if(!cap)return;
    const unsigned used=(unsigned)std::strlen(out);
    if(used<cap)std::snprintf(out+used,cap-used,"%s",part);
}
static inline void xm41InputTitle(const XM30Event& e,char* out,unsigned cap){
    if(!cap)return;
    out[0]=0;
    if(!e.inputObserved){
        std::snprintf(out,cap,"INPUT ?");
        return;
    }
    for(unsigned i=0;i<e.inputDirectionCount && i<XM30Event::INPUT_DIRS;++i){
        const unsigned dir=e.inputDirections[i];
        if(dir<1u || dir>9u)continue;
        char part[4];std::snprintf(part,sizeof(part),"%u",dir);
        if(out[0])xm41AppendInput(out,cap,">");
        xm41AppendInput(out,cap,part);
    }
    unsigned buttons=e.inputButtons;
    if(!buttons && e.code>=0x80 && e.code<=0x85)
        buttons=1u<<(unsigned)(e.code-0x80);
    static const char* buttonNames[6]={"LP","MP","HP","LK","MK","HK"};
    bool first=true;
    for(unsigned i=0;i<6;++i){
        if(!(buttons&(1u<<i)))continue;
        if(first && out[0])xm41AppendInput(out,cap," + ");
        else if(!first)xm41AppendInput(out,cap,"+");
        xm41AppendInput(out,cap,buttonNames[i]);
        first=false;
    }
    if(!buttons)std::snprintf(out,cap,"INPUT ?");
}
// Fixed physical-width timeline. Three display pixels per host observation:
// two colored pixels, one gutter, numbered each ten frames.
struct XM41FrameCardLayout {
    static const int PIXELS_PER_FRAME=3;
    static const int HEAD=20,ROW=26,TAIL=4;
    XM30TimelineWrap wrap;
    int height=0;
};
static inline XM41FrameCardLayout xm41FrameCardLayout(
        const XM30Event& e,const XM30FrameData& f,int cardWidth){
    XM41FrameCardLayout out{};
    unsigned long long nativeFinish=e.inputFrame;
    if(e.closed || e.noBox)nativeFinish=std::max(nativeFinish,e.endFrame);
    if(!e.closed && !e.noBox)
        nativeFinish=std::max(nativeFinish,e.hitboxLastFrame);
    if(e.attackObserved)
        nativeFinish=std::max(nativeFinish,
            e.attackEnded?e.attackEndFrame:e.attackLastFrame);
    if(e.despawnFrame)nativeFinish=std::max(nativeFinish,e.despawnFrame);
    if(e.projectileBase)
        nativeFinish=std::max(nativeFinish,e.lastProjectileFrame);
    for(int i=0;i<e.contactCount;++i)
        nativeFinish=std::max(nativeFinish,e.contactFrames[i]);
    out.wrap.start=e.inputWallFrame;
    out.wrap.finish=std::max(e.lastWallFrame,
        f.wallForNative(e.player,nativeFinish,out.wrap.start));
    for(int i=0;i<e.contactCount;++i)
        out.wrap.finish=std::max(out.wrap.finish,e.contactWallFrames[i]);
    if(out.wrap.finish<out.wrap.start)out.wrap.finish=out.wrap.start;
    out.wrap.ticksPerRow=(unsigned)std::max(1,
        std::max(1,cardWidth-17)/XM41FrameCardLayout::PIXELS_PER_FRAME);
    out.height=XM41FrameCardLayout::HEAD+
        (int)out.wrap.rows()*XM41FrameCardLayout::ROW+
        XM41FrameCardLayout::TAIL;
    return out;
}
static inline void xm41DrawFrameCard(SDL_Renderer* r,const SDL_Rect& card,
                                       const XM30Event& e,const XM30FrameData& f){
    if(!r || card.w<105 || card.h<49)return;
    xm39RoundedCard(r,card);
    const int left=card.x+7,right=card.x+card.w-7;
    const int x0=left+2;
    const XM41FrameCardLayout layout=xm41FrameCardLayout(e,f,card.w);
    const XM30TimelineWrap& t=layout.wrap;
    const unsigned long long startWall=t.start,finishWall=t.finish;
    const int HEAD=XM41FrameCardLayout::HEAD;
    const int ROW=XM41FrameCardLayout::ROW;
    const int STEP=XM41FrameCardLayout::PIXELS_PER_FRAME;
    static const int HIT_Y=13,MOVE_Y=19,BAR_H=3;
    char title[128];xm41InputTitle(e,title,sizeof(title));
    // Keep the integer right-aligned in the existing card header.
    char damage[24];std::snprintf(damage,sizeof(damage),"%u",e.damage);
    const int damageX=right-int(std::strlen(damage))*6;
    const int titleChars=std::max(0,(damageX-left-8)/6);
    if(titleChars<int(sizeof(title)))title[titleChars]='\0';
    xm32ColoredText(r,title,left,card.y+5,1,183,218,253);
    xm32ColoredText(r,damage,damageX,card.y+5,1,255,207,153);
    SDL_SetRenderDrawColor(r,53,78,110,255);
    Line(r,left,card.y+17,right,card.y+17);
    auto nativeWall=[&](unsigned long long native)->unsigned long long{
        return f.wallForNative(e.player,native,startWall);
    };
    auto tick=[&](int x,int y,int h,Uint8 red,Uint8 green,Uint8 blue){
        SDL_SetRenderDrawColor(r,red,green,blue,245);
        const SDL_Rect bar={x,y,1,h};
        Fill(r,&bar);
    };
    const unsigned long long actionEnd=e.attackEnded?
        e.attackEndFrame:e.attackLastFrame;
    const unsigned rows=t.rows();
    const unsigned maxRows=card.h>=HEAD+ROW?
        (unsigned)((card.h-HEAD)/ROW):0u;
    for(unsigned row=0;row<rows && row<maxRows;++row){
        const int y=card.y+HEAD+(int)row*ROW;
        const unsigned long long base=startWall+
            (unsigned long long)row*t.ticksPerRow;
        const unsigned long long last=std::min(
            finishWall,base+(unsigned long long)t.ticksPerRow-1u);
        for(unsigned long long at=base;at<=last;++at){
            const XM30WallTick sample=f.wallTick(e.player,at);
            const unsigned long long native=sample.wall?sample.native:
                e.inputFrame+(at-startWall);
            const bool held=xm30VisualHeld(sample,e,at,native);
            const int x=x0+(int)(at-base)*STEP;
            const unsigned long long number=at-startWall+1u;
            const bool ten=number%10u==0u,five=number%5u==0u;
            // Every frame has an individual notch, with 5/10 emphasis.
            tick(x+1,y+(ten?8:(five?9:10)),ten?4:(five?3:1),
                 ten?225:(five?151:81),
                 ten?235:(five?169:106),
                 ten?246:(five?198:135));
            if(number==1u || ten){
                char label[16];std::snprintf(label,sizeof(label),"%llu",number);
                const int w=(int)std::strlen(label)*6;
                const int labelX=std::max(left,std::min(x+1-w/2,right-w));
                xm32ColoredText(r,label,labelX,y,1,159,181,204);
            }
            Uint8 red=113,green=133,blue=160;
            if(xm30ActiveAt(e,native)){
                red=93;green=224;blue=135;
            }else if(e.source==1 && e.spawnFrame &&
                     native>=e.spawnFrame &&
                     (!e.despawnFrame || native<e.despawnFrame)){
                if(!e.noBox && native>e.hitboxLastFrame){
                    red=86;green=157;blue=204;
                }else{red=253;green=204;blue=96;}
            }
            for(int w=0;w<STEP-1;++w)
                tick(x+w,y+HIT_Y,BAR_H,red,green,blue);
            if(e.source==1 && !held && native>=e.inputFrame){
                const unsigned long long j=native-e.inputFrame;
                if(j<1024 && (e.motionBits[j/64]&(1ull<<(j%64))))
                    tick(x+1,y+HIT_Y+BAR_H,1,86,193,243);
            }
            for(int w=0;w<STEP-1;++w){
                if(held)tick(x+w,y+MOVE_Y,BAR_H,109,116,128);
                else if(e.attackObserved && native>=e.attackStartFrame &&
                        native<=actionEnd)
                    tick(x+w,y+MOVE_Y,BAR_H,236,150,99);
                else tick(x+w,y+MOVE_Y,BAR_H,74,88,111);
            }
        }
    }
    // Isolated red confirmations on the hit lane, never a red strip
    // cutting through both hit and action bars.
    for(int i=0;i<e.contactCount && i<XM30Event::CONTACTS;++i){
        const unsigned long long at=e.contactWallFrames[i]?
            e.contactWallFrames[i]:nativeWall(e.contactFrames[i]);
        if(at<startWall || at>finishWall)continue;
        const unsigned row=t.row(at);
        if(row>=maxRows)continue;
        const int x=x0+(int)t.column(at)*STEP;
        const int y=card.y+HEAD+(int)row*ROW;
        tick(x+1,y+HIT_Y-3,3,249,57,66);
        // Red is a separate marker; never overwrite the collision lane.
    }
}

inline void Draw(SDL_Renderer* r,const SDL_FRect& dest){
    auto& f=cps2recomp::xmvsf_frames::data;
    if(!r||dest.w<=0||dest.h<=0)return;
    // Header is independent of collector readiness; an empty gutter is
    // never a valid presentation when the frontend requested the pane.
    static int lastState=-1;
    const int state=(f.enabled?1:0)|(f.inCombat?2:0)|(f.count?4:0);
    if(state!=lastState){
        lastState=state;
        std::fprintf(stderr,"XMVSF FRAME PANE DRAW enabled=%u combat=%u cards=%d rect=%.0f,%.0f %.0fx%.0f\n",
            unsigned(f.enabled),unsigned(f.inCombat),f.count,dest.x,dest.y,dest.w,dest.h);
    }
    SDL_Rect previousViewport{},previousClip{};
    const bool clipped=SDL_RenderClipEnabled(r);
    float sx=1,sy=1;SDL_BlendMode blend=SDL_BLENDMODE_NONE;
    Uint8 red=0,green=0,blue=0,alpha=255;
    SDL_GetRenderViewport(r,&previousViewport);
    SDL_GetRenderClipRect(r,&previousClip);
    SDL_GetRenderScale(r,&sx,&sy);
    SDL_GetRenderDrawBlendMode(r,&blend);
    SDL_GetRenderDrawColor(r,&red,&green,&blue,&alpha);
    SDL_SetRenderScale(r,1.f,1.f);
    SDL_SetRenderViewport(r,nullptr);
    const SDL_Rect clip{int(dest.x+.5f),int(dest.y+.5f),int(dest.w+.5f),int(dest.h+.5f)};
    SDL_SetRenderClipRect(r,&clip);
    paneDest=dest;
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    const int panelX=6,panelW=228;
    if(panelW>40) {
        const int top=7;
        SDL_Rect panel={panelX,top,panelW,540-14};
        SDL_SetRenderDrawColor(r,4,8,20,165);Fill(r,&panel);
        SDL_SetRenderDrawColor(r,92,147,219,210);Outline(r,&panel);
        xm23DrawTextSized(r,"FRAME DATA",panel.x+8,top+8,panelW-16,2);
        xm32ColoredText(r,"S",panel.x+7,top+27,1,255,218,84);
        xm32ColoredText(r,":START  ",panel.x+13,top+27,1,179,199,231);
        xm32ColoredText(r,"A",panel.x+61,top+27,1,102,236,142);
        xm32ColoredText(r,":ACTIVE",panel.x+67,top+27,1,179,199,231);
        // Source cards grow vertically as stable 1px host ticks wrap.
        // Retain as many NEWEST complete cards as actually fit; long
        // supers never rescale, overwrite, or erase their first row.
        if(!f.enabled||!f.inCombat)xm23DrawTextSized(r,"WAITING FOR COMBAT",panel.x+8,top+54,panelW-16,1);
        const int available=std::max(0,panel.h-85);
        int first=f.count,used=0;
        const int cardWidth=panelW-8;
        for(int i=f.count-1;i>=0;--i){
            const int h=xm41FrameCardLayout(f.history[i],f,cardWidth).height;
            if(used+h+(used?3:0)>available)break;
            used+=h+(used?3:0);
            first=i;
        }
        if(first==f.count && f.count>0)first=f.count-1;
        int cardY=top+52;
        for(int i=first;i<f.count;++i){
            const XM30Event& e=f.history[i];
            const int h=xm41FrameCardLayout(e,f,cardWidth).height;
            SDL_Rect card={panel.x+4,cardY,cardWidth,
                           std::min(h,std::max(0,available-(cardY-top-52)))};
            if(card.h>=50)xm41DrawFrameCard(r,card,e,f);
            cardY+=h+3;
        }
        xm23DrawTextSized(r,"QC QD DP HC DQ  PR=PROJECTILE",panel.x+8,top+panel.h-26,panelW-14,1);
        xm23DrawTextSized(r,"NEWEST AT BOTTOM",panel.x+8,top+panel.h-13,panelW-14,1);
    }

    SDL_SetRenderScale(r,1.f,1.f);
    SDL_SetRenderScale(r,sx,sy);
    SDL_SetRenderViewport(r,&previousViewport);
    SDL_SetRenderClipRect(r,clipped?&previousClip:nullptr);
    SDL_SetRenderDrawBlendMode(r,blend);
    SDL_SetRenderDrawColor(r,red,green,blue,alpha);
}
inline void Float(std::vector<uint32_t>& pixels,int width,int height){
    auto& f=cps2recomp::xmvsf_frames::data;
    if(width!=384||height!=224||pixels.size()<384u*224u||!XM87217::any(f))return;
    static const Image atlas=LoadPng("sf2fontsmall.png");
    if(!atlas.Valid())return;
    XM87217::Font font;
    if(!font.prepare(reinterpret_cast<const uint8_t*>(atlas.pixels.data()),atlas.width,atlas.height,atlas.width*4))return;
    static std::vector<uint32_t> rgba(384u*224u);
    std::fill(rgba.begin(),rgba.end(),0u);
    XM87217::draw({reinterpret_cast<uint8_t*>(rgba.data()),384,224,384*4},font,f);
    for(size_t i=0;i<rgba.size();++i){
        const unsigned a=rgba[i]>>24;if(!a)continue;
        uint32_t out=0xff000000u;
        for(unsigned shift:{0u,8u,16u}){
            const unsigned src=(rgba[i]>>shift)&255u,dst=(pixels[i]>>shift)&255u;
            out|=((src*a+dst*(255u-a)+127u)/255u)<<shift;
        }
        pixels[i]=out;
    }
}
}
