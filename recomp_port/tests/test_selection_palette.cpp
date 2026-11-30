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
    uint16_t row[16];for(auto& v:row)v=0xe111;
    assert(MatchesRow(row,base,0));ReplaceRow(row,changed,0);
    assert(row[0]==0xe234&&row[14]==0xe234&&row[15]==0xe111);
    assert(!MatchesRow(row,base,0));
    return 0;
}
