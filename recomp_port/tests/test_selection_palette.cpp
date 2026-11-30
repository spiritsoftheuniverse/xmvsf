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
    return 0;
}
