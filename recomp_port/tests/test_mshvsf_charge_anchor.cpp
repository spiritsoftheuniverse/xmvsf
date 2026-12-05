// Standalone native charge anchor regression. Compile with C++17 or later.
#include "../../recomp/video/xmvsf_charge_anchor.h"
#include <array>
#include <cassert>
using namespace cps2recomp::xmvsf_charge;
static void Put(std::array<uint16_t,40>& a,int i,int x,int y,unsigned tile,unsigned attr){
    a[i*4]=uint16_t((7u<<13)|(x&1023));a[i*4+1]=uint16_t(((tile>>3)&0x6000u)|(y&1023));
    a[i*4+2]=uint16_t(tile);a[i*4+3]=uint16_t(attr);
}
int main(){
    std::array<uint16_t,40> a{};
    // Actual XMVSF 46816 mirrored pairs, including a wrapped Y.
    Put(a,0,272,140,0x1f241,0x0828);Put(a,1,224,92,0x1f241,0x0848);
    Put(a,2,208,172,0x1f24a,0x1328);Put(a,3,368,44,0x1f24a,0x1348);
    Put(a,4,192,236,0x1f28c,0x0128);Put(a,5,416,-4,0x1f28c,0x0148);
    // unrelated tile with same palette/priority is not a charge piece
    Put(a,6,42,81,0x1ed60,0x0028);
    Center p;assert(Find(a.data(),24,64,16,p));
    assert(p.x==256&&p.y==108&&p.votes==3&&p.opening);
    // Object offsets follow the native raster's screen transform.
    assert(Find(a.data(),24,80,24,p));assert(p.x==240&&p.y==100);
    assert(!Find(a.data(),4,64,16,p)); // only one pair: insufficient evidence
}
