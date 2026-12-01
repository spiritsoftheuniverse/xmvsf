#include "../../recomp/port/xmvsf_selection_palette.h"
#include <cassert>
#include <fstream>
#include <sstream>
int main(int argc,char** argv){
    using namespace port::xmvsf_select_palette;
    assert(argc==2);
    std::ifstream input(argv[1]);
    assert(input);
    std::ostringstream json;json<<input.rdbuf();
    Catalog c;assert(c.Parse(json.str()));
    for(unsigned id=0;id<38;id+=2){
        assert(c.Get(id,0)&&c.Get(id,1));
        assert(c.Selected(0,id)==0&&c.Selected(1,id)==0);
    }
    assert(c.Cycle(0,0,1));assert(c.Selected(0,0)==1);
    assert(c.Cycle(1,2,1));assert(c.Selected(1,2)==1);
    assert(c.Selected(0,2)==0&&c.Selected(1,0)==0);
    assert(c.Cycle(0,0,-1));assert(c.Selected(0,0)==0);
    assert(c.Cycle(0,0,-1));assert(c.Get(0,c.Selected(0,0)));
    assert(!c.Cycle(0,39,1));
    assert(c.gridOwner[0]==0&&c.gridOwner[1]==1);
    Slot base{},changed{};
    base.pens.fill(0x111);changed.pens.fill(0x234);
    assert(ProjectRGB(0x111111,base,base)==0x111111);
    assert(ProjectRGB(0x111111,base,changed)==0x223344);
    assert(ProjectPixel(0xff111111,base,changed)==0xff443322);
    assert(ProjectPixel(0x00111111,base,changed)==0x00111111);
    assert(ProjectPortraitWord(0xb111,base,changed)==0xb234);
    // Exact profile colors, ambiguous duplicate ink and transparent pixels.
    const auto& cyclops=*c.Get(2,0);const auto& alternate=*c.Get(2,1);
    assert(ProjectProfileRGB(2,0x2222dd,cyclops,alternate)==0x552200);
    assert(ProjectProfileRGB(2,0x111111,cyclops,alternate)==0x111111);
    assert(ProjectProfilePixel(2,0x00112233,cyclops,alternate)==0x00112233);
    assert(ProjectProfileRGB(2,0x334455,cyclops,cyclops)==0x334455);
    const auto& ryu=*c.Get(0x12,0);const auto& ryuK=*c.Get(0x12,1);
    assert(ProjectProfileRGB(0x12,0xffffff,ryu,ryuK)==0xffffff);
    assert((ProjectProfileWord(2,0xa22d,cyclops,alternate)&0xf000u)==0xa000u);
    // Source-exact authored shade -> material ownership. In particular,
    // Juggernaut helmet colors must never land in the skin ramp.
    assert(CalibratedPortraitPen(0x0c,0xb05020).pen==7);
    assert(CalibratedPortraitPen(0x0c,0x803010).pen==9);
    assert(CalibratedPortraitPen(0x1c,0xf00000).pen==2);
    assert(CalibratedPortraitPen(0x1c,0xe0a060).pen==11);
    assert(CalibratedPortraitPen(0x14,0xf0e020).pen==13);
    assert(CalibratedPortraitPen(0x14,0xf03000).pen==8);
    const auto& jug=*c.Get(0x0c,0);const auto& jugBlue=*c.Get(0x0c,6);
    assert(ProjectProfileRGB(0x0c,0xb05020,jug,jugBlue)==0x99ddff);
    assert(ProjectProfileRGB(0x0c,0x90a0a0,jug,jugBlue)==0x90a0a0);
    assert(ProjectProfileRGB(0x0c,0xb05020,jug,jug)==0xb05020);
    const auto& bison=*c.Get(0x1c,0);const auto& bisonTeal=*c.Get(0x1c,8);
    assert(ProjectProfileRGB(0x1c,0xf00000,bison,bisonTeal)==0x11bbbb);
    assert(ProjectProfileRGB(0x1c,0xe0a060,bison,bisonTeal)==0xe0a060);
    uint16_t row[16];for(auto& v:row)v=0xe111;
    assert(MatchesRow(row,base,0));ReplaceRow(row,changed,0);
    assert(row[0]==0xe234&&row[14]==0xe234&&row[15]==0xe111);
    assert(!MatchesRow(row,base,0));
    // Verify moved animation rows, partial costume changes and bright
    // flashes against the real Cyclops catalog, not synthetic colors.
    const auto& p=*c.Get(2,0);const auto& k=*c.Get(2,1);
    const auto& custom=*c.Get(2,2);
    for(unsigned line=0;line<3;++line){
        for(unsigned pen=0;pen<16;++pen)row[pen]=uint16_t(0xa000|p.pens[line*16+pen]);
        const auto moved=MatchAnimationRow(row,p,k,(line+1)%3);
        assert(moved.matches==15&&moved.line==line);
        ApplyAnimationRow(row,moved,custom);
        for(unsigned pen=0;pen<15;++pen)
            assert(row[pen]==(0xa000|custom.pens[line*16+pen]));
    }
    for(unsigned pen=0;pen<16;++pen)row[pen]=uint16_t(0xe000|p.pens[pen]);
    row[10]=0xe123;row[11]=0xe456;row[12]=0xe789;
    const auto partial=MatchAnimationRow(row,p,k,0);
    assert(partial.matches==12&&partial.line==0);
    assert(AnimationRowRecognized(partial)&&!AnimationRowRecognized(partial,true));
    ApplyAnimationRow(row,partial,custom);
    assert(row[0]==(0xe000|custom.pens[0]));
    assert(row[10]==0xe123&&row[11]==0xe456&&row[12]==0xe789);
    // Jacket-style reordered costume colors, with unrelated pens intact.
    for(auto& v:row)v=0xeabc;
    for(unsigned pen=0;pen<5;++pen)row[6+pen]=uint16_t(0xe000|p.pens[pen]);
    assert(RecolorCostumeRamp(row,p,k,custom));
    for(unsigned pen=0;pen<5;++pen)assert(row[6+pen]==(0xe000|custom.pens[pen]));
    assert(row[0]==0xeabc&&row[15]==0xeabc);
    for(auto& v:row)v=0xffff;
    assert(!AnimationRowRecognized(MatchAnimationRow(row,p,k,0)));
    return 0;
}
