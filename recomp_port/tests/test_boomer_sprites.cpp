#include "../../recomp/port/xmvsf_boomer_sprites.h"
#include <cassert>
using namespace port::xmvsf_home::boomer;
struct Art {
    int width=0,height=0;
    std::vector<uint32_t> pixels;
    bool Valid()const{return width>0&&height>0&&pixels.size()==size_t(width*height);}
};
int main(){
    static_assert(GunX(true)==104&&GunX(false)-384==245);
    static_assert(Middle(48,54)&&!Middle(47,54)&&Middle(122,54)&&!Middle(123,54));
    Sprite<Art> a;
    assert(a.Add({2,2,{0xff000001u,0xff000002u,0xff000003u,0xff000004u}},6));
    assert(a.Add({2,2,{0xff000005u,0xff000006u,0xff000007u,0xff000008u}},6));
    assert(a.Index(0)==0&&a.Index(5)==0&&a.Index(6)==1&&a.Index(12)==0);
    std::vector<uint32_t> dst(W*H,0xff000000u);
    a.Draw(dst,0,0,true,true,6);
    assert(dst[0]==0xff000008u&&dst[1]==0xff000007u&&dst[W]==0xff000006u);
    a.Draw(dst,-1,-1,false,false,0);assert(dst[0]==0xff000004u);
    State<Art> s;
    const auto load=[](auto& sprite,int w,int h,unsigned count){
        for(unsigned i=0;i<count;++i)assert(sprite.Add({w,h,std::vector<uint32_t>(size_t(w*h),0xff000011u+i)},6));
    };
    load(s.rotor,28,28,8);load(s.gun,34,54,12);load(s.shot,21,13,3);load(s.bullet,9,8,4);
    assert(s.Ready());
    s.Reset(0,256);Gun g;g.active=true;g.x=629;g.born=0;g.startY=70;
    assert(!s.Up(g,0,0));assert(s.Up(g,72,0));assert(!s.Up(g,72,100));
    s.Events(g,false,0,0);s.Events(g,false,6,0);assert(s.projectiles.size()==1&&s.projectiles[0].bullet);
    const auto p=s.projectiles.front();assert(p.x==654&&p.y==120);
    s.Events(g,false,6,0);assert(s.projectiles.size()==1);
    s.Events(g,false,60,0);assert(s.projectiles.size()==2&&!s.projectiles[1].bullet);
    assert(State<Art>::PX(p,10,384)==270&&State<Art>::PY(p,10,12)==138);
    s.Restart();bool visible=false,projectile=false,rotorSeen=false;
    for(unsigned f=0;f<2500;++f){
        const int cam=f<1250?384:0,y=256-int(f%60);
        s.Update(f,cam,y);assert(s.projectiles.size()<=24);
        projectile|=!s.projectiles.empty();
        for(const auto& r:s.rotors)rotorSeen|=r.active;
        std::fill(dst.begin(),dst.end(),0xff000000u);
        s.DrawRotors(dst,f,cam,y);s.DrawGuns(dst,f,cam,y);
        visible|=std::any_of(dst.begin(),dst.end(),[](uint32_t c){return c!=0xff000000u;});
    }
    assert(visible&&projectile&&rotorSeen);
    s.Update(0,192,240);assert(s.anchorY==240&&s.last==0);
}
