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
    Image crowd_,neon_;
    std::vector<Actor> actors_;
    std::vector<size_t> lamps_;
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
    void Clear(){art_={};crowd_={};neon_={};actors_.clear();lamps_.clear();}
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
        crowd_=art_[0];neon_=art_[2];
        for(size_t k=0;k<art_[2].pixels.size();++k){
            const auto c=art_[2].pixels[k];const unsigned r=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;
            if((c>>24)&&std::max({r,g,b})>=24&&std::max({r,g,b})-std::min({r,g,b})>=10)lamps_.push_back(k);
        }
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        Clouds(dst,x,y,t);Crowd(t,win,wt);Neon(t,win);
        const int top=Y(y);
        StageBlit(dst,W,H,neon_,{0,0,AW,AH},{X(x,45),top,AW,AH});
        StageBlit(dst,W,H,art_[1],{0,0,AW,AH},{X(x,100),top,AW,AH});
        StageBlit(dst,W,H,crowd_,{0,0,AW,AH},{X(x,100),top,AW,AH});
    }
};
}
