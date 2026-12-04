// Las Vegas: native crowd deltas, authored neon and dark scrolling sky.
#pragma once
#include "xmvsf_sagat_stage.h"
#include <initializer_list>
#include <utility>
namespace port::xmvsf_home::balrog_stage {
constexpr int W=384,H=224,AW=1024,AH=512;
using sagat_stage::X;using sagat_stage::Y;using sagat_stage::Wrap;using sagat_stage::Noise;
template<class Image> class State {
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/10_Balrog/";
    struct Spec{int x,y,w,h;unsigned ticks;};
    struct Delta{size_t index;uint32_t ink;};
    struct Frame{unsigned ticks;std::vector<Delta> pixels;};
    struct Actor{std::vector<Frame> fight,win;};
    std::array<Image,4> art_{};
    Image crowd_,neon_,ground_;
    std::vector<Actor> actors_;
    std::vector<size_t> lamps_,floorInk_,goldInk_,wireInk_;
    struct Stripe {size_t index;unsigned color;};
    // ABGR8888; exact four-color stripe palette in the authored PNG,
    // ordered in the same sequence as its original repeating rows.
    static constexpr std::array<uint32_t,4> stripePalette_={
        0x00883300u, // #003388
        0x00ffdd44u, // #44ddff
        0x00cc8800u, // #0088cc
        0x00aa5500u  // #0055aa
    };
    static constexpr uint32_t letterBlue_=0x00ffee77u,letterYellow_=0x0099ffffu;
    struct Bulb {size_t a,b;unsigned phase;};
    std::vector<Stripe> stripes_[2];
    std::vector<size_t> letters_;
    std::vector<Bulb> bulbs_;
    static unsigned R(uint32_t c){return c&255u;}
    static unsigned G(uint32_t c){return (c>>8)&255u;}
    static unsigned B(uint32_t c){return (c>>16)&255u;}
    static uint32_t RGB(uint32_t a,unsigned r,unsigned g,unsigned b){
        return (a&0xff000000u)|r|(g<<8)|(b<<16);
    }
    static int StripeColor(uint32_t c){
        if(!(c>>24))return -1;
        for(unsigned i=0;i<stripePalette_.size();++i)
            if((c&0xffffffu)==stripePalette_[i])return int(i);
        return -1;
    }
    static bool BrightBulb(uint32_t c){
        return (c>>24)&&R(c)>=185u&&G(c)>=135u&&R(c)>=B(c)+38u&&G(c)>=B(c)+22u;
    }
    static bool DimBulb(uint32_t c){
        return (c>>24)&&R(c)>=35u&&R(c)>B(c)+15u&&R(c)>=G(c)&&G(c)<145u;
    }
    // Integer HSV hue rotation preserves the original min/max channels,
    // including the lettering and dither contrast. No resampling/blur.
    static uint32_t Hue(uint32_t c,unsigned shift){
        const int r=int(R(c)),g=int(G(c)),b=int(B(c));
        const int hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo;
        if(!d||!shift)return c;
        int h=r==hi?256*(g-b)/d:g==hi?512+256*(b-r)/d:1024+256*(r-g)/d;
        h=Wrap(h+int(shift),1536);
        const int q=h/256,k=h%256;
        const int u=lo+(d*k+128)/256,v=hi-(d*k+128)/256;
        switch(q){
            case 0:return RGB(c,hi,u,lo);case 1:return RGB(c,v,hi,lo);
            case 2:return RGB(c,lo,hi,u);case 3:return RGB(c,lo,v,hi);
            case 4:return RGB(c,u,lo,hi);default:return RGB(c,hi,lo,v);
        }
    }
    void BuildGroundFx(){
        const auto& a=art_[1];
        const auto at=[&](int x,int y){return a.pixels[size_t(y)*AW+x];};
        // Authored 1024x512 atlas: all effects on scroll2, attached to
        // the ground; scroll1 spectators/cars are never recolored.
        // Measured from balrogstage_0001_scroll2.png: the complete
        // floor begins at y=448 (including its four-row top light band).
        // 16 rows x 768 + 48 rows x 1024 = 61,440 opaque floor pixels.
        // Every original color in this plane participates, not just a
        // magenta threshold. Transparent atlas padding stays untouched.
        for(int y=448;y<AH;++y)for(int x=0;x<AW;++x)
            if(at(x,y)>>24)floorInk_.push_back(size_t(y)*AW+x);
        for(int y=264;y<353;++y)for(int x=575;x<705;++x){
            const auto c=at(x,y);
            if((c>>24)&&std::max({R(c),G(c),B(c)})>=35u)
                goldInk_.push_back(size_t(y)*AW+x);
        }
        // Exact four-color palette mask, including blue pixels beside
        // the oval roundel. No rectangular exclusion or positional sampling.
        constexpr int panelLeft[]={320,849};
        constexpr int textLeft[]={348,877};
        for(unsigned p=0;p<2;++p){
            const int x0=panelLeft[p],x1=x0+111;
            for(int y=354;y<450;++y)for(int x=x0;x<x1;++x){
                const int idx=StripeColor(at(x,y));
                if(idx>=0)stripes_[p].push_back({size_t(y)*AW+x,unsigned(idx)});
            }
            // The source already alternates cyan and yellow letters.
            // Swap only those exact colors in the interior of the
            // lettering, never the red/orange roundel or cyan border.
            for(int y=390;y<=409;++y)for(int x=textLeft[p];x<textLeft[p]+53;++x){
                const auto c=at(x,y),ink=c&0xffffffu;
                if((c>>24)&&(ink==letterBlue_||ink==letterYellow_))
                    letters_.push_back(size_t(y)*AW+x);
            }
        }
        // The mirrored neon ornaments above the two panels. Keep
        // their tubing in place and exclude neighboring warm towers.
        for(unsigned p=0;p<2;++p){
            for(int y=268;y<351;++y)for(int u=347;u<448;++u){
                const int x=p==0?u:1279-u;
                const auto c=at(x,y);
                if(!(c>>24))continue;
                const int r=int(R(c)),g=int(G(c)),b=int(B(c));
                const bool green=g>=r+10&&g>=b+10;
                const bool pink=r>=g+12&&b>=g+8;
                const bool orange=r>=g+8&&g>=b+8&&!(u>=418&&y>=319);
                if((green||pink||orange)&&std::max({r,g,b})>=24)
                    wireInk_.push_back(size_t(y)*AW+x);
            }
        }
        std::fprintf(stderr,"Las Vegas overhead wire pixels: %zu\n",wireInk_.size());
        // Register existing bright/dim adjacent pixels on the vertical
        // perspective structures, never add floating dots. Pair each
        // pixel at most once; swapping is a true one-pixel marquee chase.
        std::vector<uint8_t> used(a.pixels.size(),0);
        for(int y=325;y<386;++y)for(int x=256;x<AW;++x){
            // Exclude the casino emblems and the central named signs.
            if((x>=318&&x<449)||(x>=574&&x<788)||(x>=833&&x<962))continue;
            const size_t k=size_t(y)*AW+x;
            if(used[k]||!BrightBulb(at(x,y)))continue;
            // Dots must interrupt a vertical run, not a solid edge.
            const int next=(y&1)?-1:1;
            for(int dy:{next,-next}){
                const int yy=y+dy;if(yy<325||yy>=386)continue;
                const size_t q=size_t(yy)*AW+x;
                if(used[q]||!DimBulb(at(x,yy)))continue;
                // A bright/dim pair belongs to a warm vertical light
                // strip, not an isolated mark in the background.
                if(!BrightBulb(at(x,y-2))&&!BrightBulb(at(x,y+2))&&
                   !DimBulb(at(x,y-2))&&!DimBulb(at(x,y+2)))continue;
                used[k]=used[q]=1;
                bulbs_.push_back({k,q,unsigned((x/8+y/4)&1)});
                break;
            }
        }
        std::fprintf(stderr,"Las Vegas FX: %zu floor, %zu/%zu stripes, %zu letters, %zu bulb pairs, %zu gold pixels\\n",
            floorInk_.size(),stripes_[0].size(),stripes_[1].size(),letters_.size(),bulbs_.size(),goldInk_.size());
    }
    void Ground(unsigned t){
        ground_.pixels=art_[1].pixels;
        const auto& base=art_[1].pixels;
        // One complete spectrum cycle per eight seconds, starting magenta.
        const unsigned hue=(t%480u)*1536u/480u;
        for(size_t k:floorInk_)ground_.pixels[k]=Hue(base[k],hue);
        // Exactly twice the floor's hue rate: 240 frames per cycle.
        const unsigned wireHue=(t%240u)*1536u/240u;
        for(size_t k:wireInk_)ground_.pixels[k]=Hue(base[k],wireHue);
        const int step=int((t/4u)%stripePalette_.size());
        for(unsigned p=0;p<2;++p){
            const int direction=p==0?1:-1;
            for(const auto& s:stripes_[p]){
                const unsigned color=unsigned(Wrap(int(s.color)+direction*step,int(stripePalette_.size())));
                ground_.pixels[s.index]=(base[s.index]&0xff000000u)|stripePalette_[color];
            }
        }
        if((t/12u)&1u)for(size_t k:letters_){
            const auto c=base[k];
            ground_.pixels[k]=(c&0xff000000u)|((c&0xffffffu)==letterBlue_?letterYellow_:letterBlue_);
        }
        for(const auto& b:bulbs_)if(((t/5u+b.phase)&1u)!=0){
            ground_.pixels[b.a]=base[b.b];ground_.pixels[b.b]=base[b.a];
        }
        constexpr double tau=6.283185307179586;
        const double pulse=0.5-0.5*std::cos(tau*double(t%144u)/144.0);
        const unsigned gain=100u+unsigned(std::lround(pulse*45.0));
        for(size_t k:goldInk_){
            const auto c=base[k];
            const auto boost=[&](unsigned v){return std::min(255u,v*gain/100u);};
            ground_.pixels[k]=RGB(c,boost(R(c)),boost(G(c)),boost(B(c)));
        }
    }
    static bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
    template<class Loader> std::vector<Frame> Read(Loader& load,const Image& original,int id,const char* state,std::initializer_list<Spec> specs){
        std::vector<Frame> result;
        unsigned n=0;
        for(const auto& s:specs){
            char path[96];std::snprintf(path,sizeof(path),"actors/%03d/native_%s_%03u.png",id,state,n++);
            const auto a=load(root_+path);
            if(!a.Valid()||a.width!=s.w||a.height!=s.h||s.x<0||s.y<0||s.x+s.w>AW||s.y+s.h>AH)
                throw std::runtime_error("Balrog invalid native crowd frame: "+std::string(path));
            Frame frame{s.ticks,{}};
            for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
                const size_t k=size_t(s.y+y)*AW+s.x+x;
                const uint32_t from=original.pixels[k],to=a.pixels[size_t(y)*s.w+x];
                // Native frame rectangles contain mixed scenery. Only
                // changed source pixels still matching the authored crowd
                // are owned by this clip. Transparent pixels reveal ground.
                if(Same(from,art_[0].pixels[k])&&!Same(from,to))
                    frame.pixels.push_back({k,to});
            }
            result.push_back(std::move(frame));
        }
        return result;
    }
    static const Frame& Pose(const std::vector<Frame>& clip,unsigned t){
        unsigned total=0;for(const auto& f:clip)total+=f.ticks;
        t%=std::max(1u,total);
        for(const auto& f:clip){if(t<f.ticks)return f;t-=f.ticks;}
        return clip.front();
    }
    void Crowd(unsigned t,bool win,unsigned wt){
        crowd_.pixels=art_[0].pixels;
        for(const auto& a:actors_){
            const auto& f=Pose(win?a.win:a.fight,win?wt:t);
            for(const auto& p:f.pixels)crowd_.pixels[p.index]=p.ink;
        }
    }
    void Neon(unsigned t,bool win){
        neon_.pixels=art_[2].pixels;
        // Native neon controller clips are not decoded. Animate only
        // authored colored lamp ink, not its neutral #111111 backing.
        // Independently phase repeated signs in their own parallax plane.
        for(size_t k:lamps_){
            const unsigned x=unsigned(k%AW),y=unsigned(k/AW),c=art_[2].pixels[k];
            const unsigned group=x/48;
            const unsigned step=(t/(win?5u:9u)+group*7u)%24u;
            const unsigned chase=(y/6u+step)%12u;
            const unsigned gain=step<4u?65u:chase<3u?155u:115u;
            const auto ch=[&](unsigned n){return std::min(255u,n*gain/100u);};
            neon_.pixels[k]=(c&0xff000000u)|ch(c&255u)|(ch((c>>8)&255u)<<8)|(ch((c>>16)&255u)<<16);
        }
    }
    void Clouds(std::vector<uint32_t>& dst,int x,int y,unsigned t)const{
        const auto& a=art_[3];
        constexpr int start=256,period=768,cell=8,nx=W/cell+1,ny=H/cell+1;
        const int left=X(x,12),top=Y(y),drift=int((t/12u)%period);
        struct Vec{double x,y;};std::array<Vec,nx*ny> flow{};
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
            const int wx=i*cell-left-start-drift,wy=j*cell-top;
            flow[size_t(j)*nx+i]={3.0*Noise(wx,wy,t,period,0xcafe1782u),1.5*Noise(wx,wy,t,period,0x8417b0a1u)};
        }
        for(int py=0;py<H;++py)for(int px=0;px<W;++px){
            const int i=px/cell,j=py/cell;
            const double fx=double(px%cell)/cell,fy=double(py%cell)/cell;
            const auto& p=flow[size_t(j)*nx+i];const auto& q=flow[size_t(j)*nx+i+1];
            const auto& r=flow[size_t(j+1)*nx+i];const auto& s=flow[size_t(j+1)*nx+i+1];
            const auto mix=[&](double a0,double b,double c,double d){return (a0+(b-a0)*fx)*(1-fy)+(c+(d-c)*fx)*fy;};
            const int sx=start+Wrap(px-left-start-drift+int(std::lround(mix(p.x,q.x,r.x,s.x))),period);
            const int sy=std::clamp(py-top+int(std::lround(mix(p.y,q.y,r.y,s.y))),0,AH-1);
            const auto c=a.pixels[size_t(sy)*AW+sx];
            dst[size_t(py)*W+px]=(c>>24)?(c|0xff000000u):0xff111111u;
        }
    }
public:
    void Clear(){art_={};crowd_={};neon_={};ground_={};actors_.clear();lamps_.clear();floorInk_.clear();goldInk_.clear();wireInk_.clear();stripes_[0].clear();stripes_[1].clear();letters_.clear();bulbs_.clear();}
    template<class Loader> void Load(Loader load){
        Clear();
        for(unsigned n=0;n<4;++n){
            char file[96];std::snprintf(file,sizeof(file),"balrogstage_%04u_scroll%u.png",n,n+1);
            art_[n]=load(root_+file);
            if(!art_[n].Valid()||art_[n].width!=AW||art_[n].height!=AH)
                throw std::runtime_error("Balrog expects 1024x512: "+std::string(file));
        }
        const auto original=load(root_+"scroll3.png");
        if(!original.Valid()||original.width!=AW||original.height!=AH)
            throw std::runtime_error("Balrog original crowd atlas invalid");
        const auto add=[&](int id,std::initializer_list<Spec> f,std::initializer_list<Spec> v){
            Actor a{Read(load,original,id,"fight",f),Read(load,original,id,"round_over",v)};
            size_t count=0;for(const auto& c:a.fight)count+=c.pixels.size();for(const auto& c:a.win)count+=c.pixels.size();
            std::fprintf(stderr,"Balrog crowd %d: %zu changed pixels across frames\n",id,count);
            actors_.push_back(std::move(a));
        };
        add(16,{{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8},{416,352,32,32,8}},{{416,352,32,64,1},{416,352,32,32,6},{416,352,32,32,6}});
        add(17,{{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8},{416,384,32,32,8}},{{448,352,32,32,6},{448,352,32,32,6}});
        add(18,{{480,352,32,32,10},{480,352,32,32,10}},{{480,352,32,32,7},{480,352,32,32,7}});
        add(19,{{512,352,32,32,10},{512,352,32,32,10}},{{512,352,32,32,7},{512,352,32,32,7}});
        add(20,{{544,352,64,64,10},{544,352,64,64,10}},{{544,352,128,96,40},{544,352,128,96,17}});
        add(21,{{608,352,64,96,18},{608,352,64,96,18},{608,352,64,96,18},{608,352,64,96,18}},{{768,352,32,32,8},{768,352,32,32,8}});
        add(22,{{672,320,64,128,12},{672,320,64,128,12},{672,320,64,128,12}},{{672,320,64,128,7},{672,320,64,128,7},{672,320,64,128,7}});
        add(23,{{800,352,64,32,12},{800,352,64,32,12}},{{800,352,64,32,8},{800,352,64,32,8}});
        add(24,{{736,352,32,32,8},{736,352,32,32,8}},{{736,352,32,32,7},{736,352,32,32,7}});
        crowd_=art_[0];neon_=art_[2];ground_=art_[1];BuildGroundFx();
        for(size_t k=0;k<art_[2].pixels.size();++k){
            const auto c=art_[2].pixels[k];const unsigned r=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;
            if((c>>24)&&std::max({r,g,b})>=24&&std::max({r,g,b})-std::min({r,g,b})>=10)lamps_.push_back(k);
        }
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        Clouds(dst,x,y,t);Crowd(t,win,wt);Neon(t,win);Ground(t);
        const int top=Y(y);
        StageBlit(dst,W,H,neon_,{0,0,AW,AH},{X(x,45),top,AW,AH});
        StageBlit(dst,W,H,ground_,{0,0,AW,AH},{X(x,100),top,AW,AH});
        StageBlit(dst,W,H,crowd_,{0,0,AW,AH},{X(x,100),top,AW,AH});
    }
};
}
