// XMVSF native charge convergence, from F9 46816-46843.
// Read only: use identical tile blocks flipped 180 degrees about the
// original charge origin. Use the same coordinate transform as CPS2 OAM.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <utility>

namespace cps2recomp::xmvsf_charge {
struct Center {int x=0,y=0;unsigned votes=0;bool opening=false;};
inline int Delta(int a,int b){return ((b-a+512)&1023)-512;}
inline int Screen(int v,int first){return ((v+first)&1023)-first;}
inline bool Find(const uint16_t* list,int last,int ox,int oy,Center& result){
    struct Piece {int x,y,w,h;unsigned tile,attr;};
    std::array<Piece,1024> pieces{};unsigned count=0;
    // Recorded native charge base tiles 1F241..1F801, priority 7.
    // Palette is not hardcoded: the two members must match instead.
    for(int i=0;i<=last&&i<4096;i+=4){
        const unsigned x=list[i],y=list[i+1],a=list[i+3];
        const unsigned tile=list[i+2]+((y&0x6000u)<<3);
        if((x>>13)!=7u||tile<0x1f241u||tile>0x1f801u)continue;
        pieces[count++]={int(x&1023u)-((a&0x80u)?0:ox),
            int(y&1023u)-((a&0x80u)?0:oy),
            16*int(1+((a>>8)&15u)),16*int(1+((a>>12)&15u)),tile,a};
    }
    struct Vote {unsigned count=0;bool opening=false;};
    std::map<std::pair<int,int>,Vote> votes;
    for(unsigned i=0;i<count;++i)for(unsigned j=i+1;j<count;++j){
        const auto& a=pieces[i];const auto& b=pieces[j];
        if(a.tile!=b.tile||(a.attr^b.attr)!=0x60u)continue;
        const int dx=Delta(a.x,b.x),dy=Delta(a.y,b.y);
        if((dx&1)||(dy&1))continue;
        const int x=Screen(a.x+(dx+a.w)/2,64);
        const int y=Screen(a.y+(dy+a.h)/2,16);
        // Accept native anchors just outside the screen as well.
        if(x< -64||x>448||y< -16||y>288)continue;
        auto& v=votes[{x,y}];++v.count;
        // First native phase includes this distinctive mirrored tile pair.
        v.opening=v.opening||a.tile==0x1f241u;
    }
    result={};bool tie=false;
    for(const auto& p:votes){
        if(p.second.count>result.votes){
            result={p.first.first,p.first.second,p.second.count,p.second.opening};tie=false;
        }else if(p.second.count==result.votes)tie=true;
    }
    return !tie&&result.votes>=2;
}
}
