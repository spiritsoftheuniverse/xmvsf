// Recomp CPU port of FBNeo Boomer scenery 87.407. Native frame clock,
// no SDL textures, no guest writes, no fighter or collision changes.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cmath>
#include <utility>

namespace port::xmvsf_home::boomer {
inline constexpr int W=384,H=224;
inline constexpr int GunX(bool left){return left?104:629;}
inline constexpr int RotorPan(int x){return (192-x)*60/100;}
inline constexpr bool Separated(int ax,int aw,int bx,int bw,int gap){
    return ax+aw+gap<=bx||bx+bw+gap<=ax;
}
inline constexpr bool Middle(int y,int h){return y+h/2>=75&&y+h/2<=149;}
inline int Drift(uint64_t born,uint64_t now,unsigned speed){
    return now>=born?int(now/speed-born/speed):0;
}
template<class Image> struct Sprite {
    std::vector<Image> frames;
    std::vector<unsigned> starts;
    unsigned cycle=0;
    int w=0,h=0;
    bool Add(Image image,unsigned ticks){
        if(!image.Valid()||!ticks||(!frames.empty()&&(image.width!=w||image.height!=h)))return false;
        w=image.width;h=image.height;starts.push_back(cycle);cycle+=ticks;
        frames.push_back(std::move(image));return true;
    }
    unsigned Index(uint64_t age)const{
        if(!cycle)return 0;
        const unsigned t=unsigned(age%cycle);
        return unsigned(std::upper_bound(starts.begin(),starts.end(),t)-starts.begin()-1);
    }
    void Draw(std::vector<uint32_t>& dst,int x,int y,bool flipX,bool flipY,uint64_t age)const{
        if(!cycle||dst.size()!=size_t(W*H))return;
        const auto& a=frames[Index(age)];
        for(int py=std::max(0,y);py<std::min(H,y+h);++py){
            const int sy=flipY?h-1-(py-y):py-y;
            for(int px=std::max(0,x);px<std::min(W,x+w);++px){
                const int sx=flipX?w-1-(px-x):px-x;
                StageBlend(dst[size_t(py)*W+px],a.pixels[size_t(sy)*w+sx],255,255);
            }
        }
    }
};
struct Random {
    uint32_t state=0x6d2b79f5u;
    unsigned Range(unsigned lo,unsigned hi){
        state^=state<<13;state^=state>>17;state^=state<<5;
        return lo+state%(hi-lo+1u);
    }
};
struct Rotor {
    bool active=false;uint64_t born=0,next=0;
    int x=0,startY=0,hoverY=0,bob=0;
};
struct Gun {
    bool active=false;uint64_t born=0,next=0,lastAge=0;
    int x=0,startY=0;bool primed=false;
};
struct Projectile {
    bool bullet=false,left=false,up=false;uint64_t born=0;int x=0,y=0;
};
template<class Image> struct State {
    Sprite<Image> rotor,gun,shot,bullet;
    std::array<Rotor,3> rotors{};
    std::array<Gun,2> guns{};
    std::vector<Projectile> projectiles;
    Random rng;
    uint64_t last=~uint64_t(0);
    int anchorY=0;
    bool Ready()const{return rotor.cycle&&gun.cycle&&shot.cycle&&bullet.cycle&&gun.frames.size()>10;}
    void Restart(){last=~uint64_t(0);rotors={};guns={};projectiles.clear();}
    void Reset(uint64_t frame,int cameraY){
        Restart();last=frame;anchorY=cameraY;rng=Random{};
        for(auto& r:rotors)r.next=frame+rng.Range(0,70);
        for(unsigned i=0;i<guns.size();++i){
            guns[i].x=GunX(i==1);guns[i].next=frame+rng.Range(0,80)+(i==1?45:0);
        }
    }
    static int GunY(const Gun& g,uint64_t frame){return g.startY+Drift(g.born,frame,2);}
    static int RotorY(const Rotor& r,uint64_t frame){
        const auto age=frame-r.born;
        return std::min(r.hoverY,r.startY+int(age))+Drift(r.born,frame,3)+
            int(std::lround(3.0*std::sin(double(age+unsigned(r.bob))*0.08)));
    }
    bool SpawnClear(int x,int cameraX)const{
        for(int cam:{cameraX,0,384})for(const auto& g:guns){
            const int projected=x+RotorPan(cam)-RotorPan(cameraX);
            if(!Separated(projected,rotor.w,g.x-cam,gun.w,38))return false;
        }
        for(const auto& r:rotors)if(r.active&&
            !Separated(x,rotor.w,r.x+RotorPan(cameraX),rotor.w,std::max(42,88-rotor.w)))return false;
        return true;
    }
    bool PickX(unsigned slot,int cameraX,int& result){
        const int lo=8,hi=std::max(lo,W-rotor.w-lo),range=hi-lo+1;
        const int laneLo=lo+int(unsigned(range)*slot/3u);
        const int laneHi=std::max(laneLo,lo+int(unsigned(range)*(slot+1u)/3u)-1);
        for(unsigned n=0;n<96;++n){
            const int x=int(rng.Range(unsigned(laneLo),unsigned(laneHi)));
            if(SpawnClear(x,cameraX)){result=x;return true;}
        }
        for(int x=laneLo;x<=laneHi;++x)if(SpawnClear(x,cameraX)){result=x;return true;}
        for(int x=lo;x<=hi;++x)if(SpawnClear(x,cameraX)){result=x;return true;}
        return false;
    }
    bool Up(const Gun& g,uint64_t when,int shift)const{
        return ((when-g.born)/gun.cycle&1u)!=0&&Middle(GunY(g,when)+shift,gun.h);
    }
    void Fire(const Gun& g,bool left,bool up,bool isBullet,uint64_t when){
        if(projectiles.size()>=24)return;
        const auto& art=isBullet?bullet:shot;
        const int lx=isBullet?27:8,ly=isBullet?47:26;
        const int x=left?gun.w-lx-art.w:lx,y=up?gun.h-ly-art.h:ly;
        const int nudge=isBullet?(left?2:-2):0;
        projectiles.push_back({isBullet,left,up,when,g.x+x+nudge,GunY(g,when)+y});
    }
    void Events(Gun& g,bool left,uint64_t frame,int shift){
        const uint64_t now=frame-g.born,prev=g.primed?g.lastAge:0;
        const uint64_t cycle=now/gun.cycle,first=std::max(prev/gun.cycle,cycle>3?cycle-3:0);
        for(uint64_t k=first;k<=cycle;++k)for(unsigned idx:{1u,10u}){
            const uint64_t trigger=k*gun.cycle+gun.starts[idx];
            if(trigger>now||(g.primed&&trigger<=prev)||(!g.primed&&trigger<now))continue;
            const uint64_t when=g.born+trigger;
            Fire(g,left,Up(g,when,shift),idx==1,when);
        }
        g.primed=true;g.lastAge=now;
    }
    static int PX(const Projectile& p,uint64_t frame,int cam){
        const int age=int(frame-p.born);
        return p.x-cam+(p.bullet?0:(p.left?age:-age));
    }
    static int PY(const Projectile& p,uint64_t frame,int shift){
        const int age=int(frame-p.born);
        return p.y+shift+Drift(p.born,frame,2)+(p.bullet?(p.up?-age:age):0);
    }
    void Update(uint64_t frame,int cameraX,int cameraY){
        if(!Ready())return;
        if(last==~uint64_t(0)||frame<last)Reset(frame,cameraY);
        const int shift=anchorY-cameraY;last=frame;
        for(unsigned i=0;i<rotors.size();++i){
            auto& r=rotors[i];
            if(r.active){
                if(RotorY(r,frame)+shift>H+rotor.h+12){r.active=false;r.next=frame+rng.Range(5,50);}
                continue;
            }
            if(frame<r.next)continue;
            int x=0;
            if(!PickX(i,cameraX,x)){r.next=frame+10;continue;}
            r.active=true;r.born=frame;r.x=x-RotorPan(cameraX);
            r.startY=-rotor.h-int(rng.Range(12,64))-shift;
            r.hoverY=int(rng.Range(28,138));r.bob=int(rng.Range(0,80));
        }
        for(unsigned i=0;i<guns.size();++i){
            auto& g=guns[i];
            if(g.active&&GunY(g,frame)+shift>H+gun.h){g.active=false;g.next=frame+rng.Range(60,150);}
            if(!g.active&&frame>=g.next){
                g.active=true;g.born=frame;g.startY=-gun.h-int(rng.Range(8,90))-shift;
                g.lastAge=0;g.primed=false;
            }
            if(g.active)Events(g,i==1,frame,shift);
        }
        projectiles.erase(std::remove_if(projectiles.begin(),projectiles.end(),[&](const Projectile& p){
            if(frame-p.born>900)return true;
            const auto& a=p.bullet?bullet:shot;const int x=PX(p,frame,cameraX),y=PY(p,frame,shift);
            return x< -a.w-64||x>W+64||y< -a.h-160||y>H+a.h+96;
        }),projectiles.end());
    }
    void DrawRotors(std::vector<uint32_t>& dst,uint64_t frame,int cam,int cameraY)const{
        if(!Ready())return;
        const int shift=anchorY-cameraY;
        for(const auto& r:rotors)if(r.active)
            rotor.Draw(dst,r.x+RotorPan(cam),RotorY(r,frame)+shift,false,false,frame-r.born);
    }
    void DrawGuns(std::vector<uint32_t>& dst,uint64_t frame,int cam,int cameraY)const{
        if(!Ready())return;
        const int shift=anchorY-cameraY;
        for(unsigned i=0;i<guns.size();++i){
            const auto& g=guns[i];if(!g.active)continue;
            gun.Draw(dst,g.x-cam,GunY(g,frame)+shift,i==1,Up(g,frame,shift),frame-g.born);
        }
        for(const auto& p:projectiles){
            const auto& a=p.bullet?bullet:shot;
            a.Draw(dst,PX(p,frame,cam),PY(p,frame,shift),p.left,p.up,frame-p.born);
        }
    }
};
} // namespace port::xmvsf_home::boomer
