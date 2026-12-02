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
    // Replay 1048..1118: the two Cyclops body banks (0C/0F)
    // use different original colors but the same intro lighting curve.
    const auto* cyclopsP=c.Get(2,0);const auto* cyclopsK=c.Get(2,1);
    assert(cyclopsP&&cyclopsK);
    const auto* purple=c.Get(2,6);const auto* green=c.Get(2,8);
    assert(purple&&green);
    for(const auto shade:CyclopsIntroShades){
        for(const Slot* native:{cyclopsP,cyclopsK}){
            for(const Slot* costume:{purple,green}){
                uint16_t row[16]{};
                for(unsigned pen=0;pen<15;++pen)
                    row[pen]=uint16_t(0xa000u|ShadeCyclopsIntro(native->pens[pen],shade));
                row[15]=0xdead;
                assert(ApplyCyclopsIntroShade(row,*cyclopsP,*cyclopsK,*costume));
                for(unsigned pen=0;pen<15;++pen)
                    assert(row[pen]==(0xa000u|ShadeCyclopsIntro(costume->pens[pen],shade)));
                assert(row[15]==0xdead);
            }
        }
    }
    uint16_t actualP[16]={0x03a,0x00a,0x008,0x005,0x002,0xaa0,0xa90,0xa70,
                         0x740,0x620,0xa97,0x975,0x763,0xa00,0x000,0x080};
    uint16_t actualK[16]={0xa00,0x600,0x100,0x000,0x000,0xaa7,0xaa7,0xa91,
                         0x750,0x510,0xaa7,0xa84,0x852,0xa00,0x000,0x908};
    assert(ApplyCyclopsIntroShade(actualP,*cyclopsP,*cyclopsK,*purple));
    assert(ApplyCyclopsIntroShade(actualK,*cyclopsP,*cyclopsK,*green));
    for(unsigned pen=0;pen<15;++pen){
        assert(actualP[pen]==ShadeCyclopsIntro(purple->pens[pen],{4,12}));
        assert(actualK[pen]==ShadeCyclopsIntro(green->pens[pen],{4,12}));
    }
    uint16_t unrelated[16]{};
    assert(!ApplyCyclopsIntroShade(unrelated,*cyclopsP,*cyclopsK,*purple));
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
    assert(c.GridSelected(0)==c.Selected(0,0)&&c.GridSelected(2)==1);
    // Old owner-only preferences and new explicit shared-grid slot
    // restore ALL cells independently of the cursor's first visit.
    Catalog restored;assert(restored.Parse(json.str()));
    std::istringstream oldChoices("0 0 1\n1 1 1\n2 1 1\n1 9 1\n");
    restored.ReadChoices(oldChoices);
    assert(restored.GridSelected(0)==1&&restored.GridSelected(2)==1&&restored.GridSelected(18)==1);
    std::istringstream newChoices("0 9 0\n1 9 1\n2 9 1\n3 9 2\n");
    restored.ReadChoices(newChoices);
    assert(restored.Selected(0,18)==0&&restored.Selected(1,18)==1&&restored.GridSelected(18)==1);
    // Two active cursors: each hovered cell previews its own choice,
    // while non-hovered cells retain explicit shared-grid edit memory.
    assert(restored.DisplayChoice(18,18,2,true,true,0xffff,0xffff,true,true,true)==0);
    assert(restored.DisplayChoice(18,2,18,true,true,0xffff,0xffff,true,true,true)==1);
    assert(restored.DisplayChoice(18,2,4,true,true,0xffff,0xffff,true,true,true)==1);
    assert(restored.DisplayChoice(18,2,4,true,true,18,0xffff,true,true,true)==1);
    std::istringstream damaged("0 9 1\ninvalid row\n1 9 1\n3 9 2\n");
    restored.ReadChoices(damaged);
    assert(restored.Selected(0,18)==1&&restored.Selected(1,18)==1&&restored.GridSelected(18)==1);
    // Replay regression: every cell must show the sole active player's
    // stored slot BEFORE visiting it, WHILE hovering, and AFTER leaving.
    // Deliberately conflict P1/P2 choices and legacy grid ownership for
    // every ROM identity, including both Chun-Li variants.
    std::ostringstream conflicting;
    for(unsigned id=0;id<19;++id){
        conflicting<<0<<' '<<id<<" 1\n"<<1<<' '<<id<<" 0\n"
                   <<2<<' '<<id<<" 1\n"<<3<<' '<<id<<" 0\n";
    }
    std::istringstream preferences(conflicting.str());
    restored.ReadChoices(preferences);
    const auto saved=restored.choices;
    const auto savedOwners=restored.gridOwner;
    const auto savedGrid=restored.gridChoices;
    for(unsigned hover=0;hover<=36;hover+=2)for(unsigned rom=0;rom<=36;rom+=2){
        assert(restored.DisplayChoice(rom,hover,30,true,true,0xffff,0xffff,true,false,true)==1);
        // P2 handoff, P1's frozen first/second picks cannot override it.
        assert(restored.DisplayChoice(rom,18,hover,false,true,18,0xffff,true,true,true)==0);
        assert(restored.DisplayChoice(rom,hover,hover,true,true,0xffff,0xffff,true,true,true)==0);
    }
    // Arcade/Versus: original art until hovered, even with one joined
    // player. Sweep the entire roster, including both Chun-Li variants.
    for(unsigned hover=0;hover<=36;hover+=2)for(unsigned rom=0;rom<=36;rom+=2){
        assert(restored.DisplayChoice(rom,hover,30,true,true,0xffff,0xffff,true,false,false)==unsigned(rom==hover));
        assert(restored.DisplayChoice(rom,hover,30,false,true,hover,0xffff,true,true,false)==0u);
        const unsigned other=(hover+2u)%38u;
        assert(restored.DisplayChoice(rom,hover,other,true,true,0xffff,0xffff,true,true,false)==unsigned(rom==hover));
        assert(restored.DisplayChoice(rom,hover,other,false,false,hover,other,true,true,false)==0u);
    }
    // P2 can independently preview a remembered non-default color.
    assert(restored.Cycle(1,30,1));
    assert(restored.DisplayChoice(30,18,30,true,true,0xffff,0xffff,true,true,false)==1u);
    assert(restored.DisplayChoice(30,18,28,true,true,0xffff,0xffff,true,true,false)==0u);
    assert(restored.Cycle(1,30,-1));
    assert(restored.choices==saved&&restored.gridOwner==savedOwners&&restored.gridChoices==savedGrid);
    // Explicit X/Y remains the only operation that updates saved colors.
    assert(restored.Cycle(1,18,1));
    assert(restored.Selected(1,18)==1&&restored.GridSelected(18)==1);
    static_assert(Catalog::NativeRyuK(18,1));
    static_assert(!Catalog::NativeRyuK(18,0)&&!Catalog::NativeRyuK(18,2)&&!Catalog::NativeRyuK(20,1));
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
    // Ryu's actual large and grid source colors share white between
    // cloth and eye. The authored pixel locations resolve that collision.
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,60,65,ryu,ryuK)==0xff555544);
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,73,20,ryu,ryuK)==0xfff0f0f0);
    // The K headband follows the dark gi ramp, not the eye whites.
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,92,9,ryu,ryuK)==0xff555544);
    assert(ProjectSelectorPortraitPixel(18,0xffb0c0b0,91,9,ryu,ryuK)==0xff222222);
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,51,38,ryu,ryuK)==0xff555544);
    static_assert(RyuPortraitEye(73,20)&&RyuPortraitEye(74,20));
    static_assert(!RyuPortraitEye(92,9)&&!RyuPortraitEye(0,68));
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,35,50,ryu,ryuK)==0xff555544);
    assert(ProjectSelectorPortraitPixel(18,0xff506050,0,66,ryu,ryuK)==0xff000000);
    assert(ProjectSelectorPortraitPixel(18,0xfff0f0f0,35,61,ryu,ryuK)==0xff555544);
    assert(ProjectGridPixel(18,0xfff8f8f8,8,19,ryu,ryuK)==0xff555544);
    assert(ProjectGridPixel(18,0xfff8f8f8,18,11,ryu,ryuK)==0xfff8f8f8);
    uint16_t clothBank[16]={0xa111,0xafff,0xaced,0xabcb,0xa9a9,0xa787};
    uint16_t eyeBank[16]={0xa111,0xafff,0xafc9,0xafa7};
    ProjectVersusBank(18,clothBank,ryu,ryuK);
    ProjectVersusBank(18,eyeBank,ryu,ryuK);
    assert(clothBank[1]==0xa455&&clothBank[2]==0xa334&&eyeBank[1]==0xafff);
    // A face bank can contain cloth-like grays; its only white is not gi.
    uint16_t faceMixed[16]={0xa111,0xafff,0xafc9,0xafa7,0xaeee,0xa787,0xa9a9};
    ProjectVersusBank(18,faceMixed,ryu,ryuK);
    assert(faceMixed[1]==0xafff&&faceMixed[4]==0xaeee);
    // Distinct white pens in the same bank must remain distinct.
    uint16_t mixed[16]={0xa111,0xafc9,0xafa7,0xae85,0xab64,0xa830,0xafff,0xaa00,0xafff,0xaced,0xabcb,0xa9a9,0xa787,0xaf00,0xab00,0xa100};
    ProjectVersusBank(18,mixed,ryu,ryuK);
    assert(mixed[6]==0xafff&&mixed[8]==0xa455&&mixed[9]==0xa334&&mixed[15]==0xa100);
    uint16_t singleShade[16]={0xa111,0xafff,0xa565};
    ProjectVersusBank(18,singleShade,ryu,ryuK);
    assert(singleShade[1]==0xafff&&singleShade[2]==0xa565);
    // Check representative actual source colors for every grid cell.
    const unsigned sample[][3]={{0,0xeeee00,3},{2,0x2222ff,1},{4,0xccccdd,3},
        {6,0x116622,13},{8,0xc09040,3},{10,0xf0d000,5},{12,0xaa4422,8},
        {14,0xff1111,3},{18,0xc8e8d8,9},{20,0xd00000,9},{22,0x4090f0,9},
        {24,0x802010,4},{26,0xf6d594,2},{28,0xee0000,2},{30,0x440077,8},
        {32,0xf09020,8},{34,0x60a0c0,8},{36,0x0058f0,7}};
    for(auto& item:sample){
        assert(GridSourcePen(item[0],item[1])==int(item[2]));
        const auto& a=*c.Get(item[0],0);const auto& b=*c.Get(item[0],1);
        const uint32_t pixel=WithPixelRGB(0xff000000,item[1]);
        assert(ProjectGridPixel(item[0],pixel,0,0,a,a)==pixel);
        assert(ProjectGridPixel(item[0],pixel,0,0,a,b)==WithPixelRGB(pixel,
            ApplyAuthoredPortraitPen(item[1],a,b,{int(item[2]),100})));
    }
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
