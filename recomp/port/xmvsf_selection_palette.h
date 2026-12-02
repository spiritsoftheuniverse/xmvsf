// Native character-select palette data, keyed by player and actual ROM ID.
// No dependency on SDL, no modification to the original ROM.
#pragma once
#include <array>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cctype>
#include <algorithm>
#include <utility>
namespace port::xmvsf_select_palette {
struct Slot {
    bool valid=false;
    uint32_t swatch=0xff808080u;
    std::array<uint16_t,48> pens{};
};
struct Catalog {
    std::array<std::array<Slot,9>,19> rows{};
    std::array<std::array<unsigned,19>,2> choices{};
    std::array<unsigned,19> gridOwner{}; // legacy owner and last player to cycle
    std::array<unsigned,19> gridChoices{}; // actual shared display slot, persisted independently
    std::string choicePath;
    bool loaded=false;
    static int Hex(char c) {
        if(c>='0'&&c<='9')return c-'0';
        if(c>='A'&&c<='F')return c-'A'+10;
        if(c>='a'&&c<='f')return c-'a'+10;
        return -1;
    }
    static bool RGB(const std::string& s,unsigned& out) {
        if(s.size()!=7||s[0]!='#')return false;
        out=0;
        for(unsigned i=1;i<7;++i){int v=Hex(s[i]);if(v<0)return false;out=out*16u+unsigned(v);}
        return true;
    }
    // Tokenize the editor's JSON catalog, including quoted strings and
    // escaped names. Consume slot objects without relying on line layout.
    static std::vector<std::string> Tokens(const std::string& data) {
        std::vector<std::string> t;
        for(size_t i=0;i<data.size();){
            const char c=data[i++];
            if(std::isspace(static_cast<unsigned char>(c)))continue;
            if(c=='"'){
                std::string v;
                while(i<data.size()){
                    const char q=data[i++];
                    if(q=='"')break;
                    if(q=='\\'&&i<data.size())v+=data[i++];else v+=q;
                }
                t.push_back(std::move(v));
            }else if(std::string("{}[]:,").find(c)!=std::string::npos)t.emplace_back(1,c);
            else{
                size_t b=i-1;
                while(i<data.size()&&!std::isspace(static_cast<unsigned char>(data[i]))&&
                    std::string("{}[]:,").find(data[i])==std::string::npos)++i;
                t.push_back(data.substr(b,i-b));
            }
        }
        return t;
    }
    static size_t End(const std::vector<std::string>& t,size_t i) {
        if(i>=t.size())return t.size();
        if(t[i]!="{"&&t[i]!="[")return i+1;
        unsigned depth=0;
        do{
            if(t[i]=="{"||t[i]=="[")++depth;
            if(t[i]=="}"||t[i]=="]")--depth;
            ++i;
        }while(i<t.size()&&depth);
        return i;
    }
    static size_t Field(const std::vector<std::string>& t,size_t start,const char* name) {
        size_t e=End(t,start);
        for(size_t i=start+1;i+2<e;){
            if(t[i]==","){++i;continue;}
            if(t[i+1]!=":")break;
            if(t[i]==name)return i+2;
            i=End(t,i+2);
        }
        return t.size();
    }
    static unsigned Number(const std::vector<std::string>& t,size_t i,unsigned max) {
        if(i>=t.size()||t[i].empty())return max;
        unsigned n=0;
        for(char c:t[i]){if(c<'0'||c>'9'||n>max)return max;n=n*10+unsigned(c-'0');}
        return n<max?n:max;
    }
    bool Parse(const std::string& text) {
        const auto t=Tokens(text);
        if(t.empty()||t[0]!="{")return false;
        const auto format=Field(t,0,"format"), roster=Field(t,0,"characters");
        if(format>=t.size()||t[format]!="xmvsf-palette-slots"||roster>=t.size()||t[roster]!="[")return false;
        decltype(rows) next{};
        unsigned nativeCount=0;
        for(size_t i=roster+1,e=End(t,roster);i<e&&t[i]!="]";){
            if(t[i]==","){++i;continue;}
            if(t[i]!="{")return false;
            unsigned id=Number(t,Field(t,i,"character"),19);
            const size_t slots=Field(t,i,"slots");
            if(id>=19||slots>=t.size()||t[slots]!="[")return false;
            unsigned index=0;
            for(size_t j=slots+1,se=End(t,slots);j<se&&t[j]!="]";){
                if(t[j]==","){++j;continue;}
                if(index>=9)return false;
                if(t[j]=="null"){++index;++j;continue;}
                if(t[j]!="{")return false;
                const auto mark=Field(t,j,"swatch"),colors=Field(t,j,"colours");
                if(Number(t,Field(t,j,"slot"),9)!=index||mark>=t.size()||colors>=t.size())return false;
                unsigned rgb=0;
                if(!RGB(t[mark],rgb)||t[colors]!="[")return false;
                Slot s;
                s.swatch=0xff000000u|((rgb&255u)<<16)|(rgb&0xff00u)|((rgb>>16)&255u);
                unsigned n=0;
                for(size_t k=colors+1,ce=End(t,colors);k<ce;++k){
                    if(t[k]=="["||t[k]=="]"||t[k]==",")continue;
                    if(n>=48||!RGB(t[k],rgb))return false;
                    const unsigned r=(rgb>>16)&255u,g=(rgb>>8)&255u,b=rgb&255u;
                    if(r%17||g%17||b%17)return false;
                    s.pens[n++]=uint16_t((r/17)*256+(g/17)*16+b/17);
                }
                if(n!=48)return false;
                s.valid=true;
                next[id][index]=s;
                if(index<2)++nativeCount;
                ++index;j=End(t,j);
            }
            i=End(t,i);
        }
        if(nativeCount!=38)return false;
        rows=next;loaded=true;return true;
    }
    bool Load(const std::string& settings) {
        const auto slash=settings.find_last_of("/\\");
        const std::string folder=slash==std::string::npos?"work/xmvsf":settings.substr(0,slash);
        choicePath=folder+"/palette_choices.txt";
        for(const std::string& path:{folder+"/palettes/selection_slots.json",
                std::string("work/xmvsf/palettes/selection_slots.json"),
                std::string("recomp/work/xmvsf/palettes/selection_slots.json")}){
            std::ifstream f(path);
            if(!f)continue;
            std::ostringstream data;data<<f.rdbuf();
            if(Parse(data.str()))break;
        }
        if(loaded){
            std::ifstream f(choicePath);
            ReadChoices(f);
        }
        return loaded;
    }
    // Load the entire remembered roster before the first selector frame.
    // Old files store the grid owner only; migrate them without resetting
    // either player's individual palette selection.
    void ReadChoices(std::istream& f){
        choices={};gridOwner={};gridChoices={};
        std::array<bool,19> ownerSeen{};
        // A malformed or interrupted line must not erase the remaining roster.
        std::string line;
        while(std::getline(f,line)){
            std::istringstream record(line);
            unsigned side=0,id=0,slot=0;
            if(!(record>>side>>id>>slot))continue;
            if(id>=19)continue;
            if(side<2&&slot<9&&rows[id][slot].valid)choices[side][id]=slot;
            if(side==2&&slot<2){gridOwner[id]=slot;ownerSeen[id]=true;}
            // Legacy side 3 was a redundant grid cache. Never restore it
            // over the actual remembered palette of the last owner.
        }
        for(unsigned id=0;id<19;++id){
            if(!ownerSeen[id]&&choices[0][id]==0&&choices[1][id]!=0)gridOwner[id]=1;
            // Reconstruct every grid slot before the first visible frame.
            // This also repairs stale nonzero colors (e.g. Akuma purple).
            gridChoices[id]=choices[gridOwner[id]][id];
        }
    }
    unsigned GridSelected(unsigned rom)const {
        if(!ValidId(rom))return 0;
        const unsigned slot=gridChoices[rom/2];
        return Get(rom,slot)?slot:0;
    }
    // Training alone restores the entire active player's roster.
    // Arcade/Versus use original P art for every unhovered cell, even
    // when only one player has joined. Hover previews are read-only.
    unsigned DisplayChoice(unsigned rom,unsigned p1,unsigned p2,bool active1,bool active2,
                           unsigned first1,unsigned first2,bool show1,bool show2,bool trainingRoster)const{
        if(!ValidId(rom))return 0;
        const bool a=show1&&active1,b=show2&&active2;
        if(!trainingRoster){
            const bool h1=a&&p1==rom,h2=b&&p2==rom;
            if(h1&&h2)return GridSelected(rom);
            return h1?Selected(0u,rom):h2?Selected(1u,rom):0u;
        }
        if(a!=b)return Selected(b?1u:0u,rom);
        if(a&&b){
            const bool h1=p1==rom,h2=p2==rom;
            if(h1!=h2)return Selected(h2?1u:0u,rom);
            if(h1&&h2)return GridSelected(rom);
        }
        // A frozen pick is not an active hover and must not overwrite
        // the other side's roster. The arguments remain for callers that
        // render separate fixed-selection outlines.
        (void)first1;(void)first2;
        return GridSelected(rom);
    }
    void Save()const {
        if(choicePath.empty())return;
        std::ofstream f(choicePath,std::ios::trunc);
        if(!f)return;
        for(unsigned side=0;side<2;++side)for(unsigned id=0;id<19;++id)
            f<<side<<' '<<id<<' '<<choices[side][id]<<'\n';
        for(unsigned id=0;id<19;++id){
            f<<2<<' '<<id<<' '<<gridOwner[id]<<'\n';
            f<<3<<' '<<id<<' '<<gridChoices[id]<<'\n';
        }
    }
    static bool ValidId(unsigned rom){return rom<=36u&&!(rom&1u);}
    // Ryu's Original K must use the board's own portrait palette,
    // including its separately indexed facial ink and costume.
    static constexpr bool NativeRyuK(unsigned rom,unsigned slot){return rom==0x12u&&slot==1u;}
    unsigned Selected(unsigned side,unsigned rom)const {
        return side<2&&ValidId(rom)?choices[side][rom/2]:0;
    }
    const Slot* Get(unsigned rom,unsigned slot)const {
        if(!ValidId(rom)||slot>=9||!rows[rom/2][slot].valid)return nullptr;
        return &rows[rom/2][slot];
    }
    bool Cycle(unsigned side,unsigned rom,int direction) {
        if(!loaded||side>=2||!ValidId(rom)||!direction)return false;
        auto& v=choices[side][rom/2];
        for(unsigned i=1;i<=9;++i){
            const unsigned next=(v+9u+(direction>0?i:9u-i))%9u;
            if(Get(rom,next)){if(v==next)return false;v=next;gridOwner[rom/2]=side;gridChoices[rom/2]=next;Save();return true;}
        }
        return false;
    }
};
// Authored portraits are not fighter-indexed. Apply the Palette Studio's
// nearest native body-pen RGB delta, preserving the portrait's own shading.
// Original P is the unmodified source. All channels below use 0xRRGGBB.
inline unsigned ProjectRGB(unsigned rgb,const Slot& original,const Slot& wanted){
    const int r=int((rgb>>16)&255),g=int((rgb>>8)&255),b=int(rgb&255);
    int best=0x7fffffff;unsigned match=1;
    for(unsigned pen=1;pen<15;++pen){
        const unsigned v=original.pens[pen];
        const int dr=r-int((v>>8)&15)*17,dg=g-int((v>>4)&15)*17,db=b-int(v&15)*17;
        const int distance=26*dr*dr+61*dg*dg+13*db*db;
        if(distance<best){best=distance;match=pen;}
    }
    const unsigned p=original.pens[match],q=wanted.pens[match];
    const auto delta=[p,q](unsigned shift){return (int((q>>shift)&15)-int((p>>shift)&15))*17;};
    return (unsigned(std::clamp(r+delta(8),0,255))<<16)|
        (unsigned(std::clamp(g+delta(4),0,255))<<8)|unsigned(std::clamp(b+delta(0),0,255));
}
inline uint32_t ProjectPixel(uint32_t pixel,const Slot& original,const Slot& wanted){
    if(!(pixel>>24))return pixel;
    const unsigned rgb=((pixel&255u)<<16)|(pixel&0xff00u)|((pixel>>16)&255u);
    const unsigned out=ProjectRGB(rgb,original,wanted);
    return (pixel&0xff000000u)|((out&255u)<<16)|(out&0xff00u)|((out>>16)&255u);
}
inline uint16_t ProjectPortraitWord(uint16_t word,const Slot& original,const Slot& wanted){
    const unsigned rgb=(((word>>8)&15u)*17u<<16)|(((word>>4)&15u)*17u<<8)|((word&15u)*17u);
    const unsigned c=ProjectRGB(rgb,original,wanted);
    return uint16_t((word&0xf000u)|((((c>>16)&255u)+8u)/17u<<8)|
        ((((c>>8)&255u)+8u)/17u<<4)|((c&255u)+8u)/17u);
}
// Character-specific native body material ramps, keyed by ROM ID / 2.
// Group 0 = isolated ink. A ramp never crosses a costume/skin/trim boundary.
// These groups are derived from Original P palette rows, not from a
// nearest-color guess against whichever custom profile happens to be active.
inline constexpr unsigned PortraitRamps[19][15]={
    {0,0,1,1,1,1,0,2,2,2,2,3,3,3,3}, // Wolverine
    {1,1,1,1,1,2,2,2,2,2,3,3,3,0,0}, // Cyclops
    {0,1,1,1,1,1,1,1,0,2,2,2,2,2,2}, // Storm
    {0,1,1,1,1,1,2,2,2,1,1,3,3,3,4}, // Rogue
    {1,1,2,2,2,2,2,3,3,4,4,4,4,4,0}, // Gambit
    {1,1,1,2,2,3,3,3,3,3,3,4,4,4,0}, // Sabretooth
    {0,0,1,1,1,1,2,2,2,2,2,3,3,3,3}, // Juggernaut
    {0,0,1,1,1,1,2,2,2,2,3,3,3,3,3}, // Magneto
    {1,1,1,1,1,1,1,1,1,1,2,2,2,2,2}, // Apocalypse
    {0,1,1,1,1,1,0,0,2,2,2,2,2,3,3}, // Ryu
    {0,1,1,1,1,1,0,0,2,2,2,2,2,3,3}, // Ken
    {0,1,1,1,1,1,1,2,2,2,2,2,2,0,0}, // Chun-Li
    {0,1,1,1,1,1,0,2,2,2,2,2,3,3,3}, // Dhalsim
    {0,1,1,1,1,1,1,2,2,2,2,0,0,3,3}, // Zangief
    {0,1,1,1,1,1,2,2,2,2,2,3,3,3,3}, // Bison
    {0,1,1,1,1,1,2,2,3,3,3,3,3,1,1}, // Akuma
    {0,1,1,1,1,1,2,2,2,2,3,3,3,3,3}, // Charlie
    {0,1,1,1,1,1,1,2,2,2,2,2,0,3,3}, // Cammy
    {0,1,1,1,1,1,2,2,2,2,2,2,2,3,3}  // Alpha Chun-Li
};
struct PortraitMatch {
    unsigned a=0,b=0,weight=0; // interpolation, 0..256
    bool valid=false;
};
inline int PortraitChannel(unsigned word,unsigned shift){
    return int((word>>shift)&15u)*17;
}
inline unsigned PortraitDistance(int r,int g,int b){
    return unsigned(3*r*r+4*g*g+3*b*b);
}
// Derive a source-color -> native-pen map using only the ORIGINAL palette.
// A shade between two adjacent material pens receives their interpolated
// delta, not a discontinuous jump to the nearest unrelated material.
inline PortraitMatch MapPortraitColor(unsigned rom,unsigned rgb,const Slot& original){
    if(!Catalog::ValidId(rom))return {};
    const auto& ramps=PortraitRamps[rom/2];
    const int c[3]={int((rgb>>16)&255u),int((rgb>>8)&255u),int(rgb&255u)};
    const unsigned shifts[3]={8,4,0};
    // Near-black authored line ink is not a costume shadow.
    if(std::max({c[0],c[1],c[2]})<=24)return {};
    unsigned best=0xffffffffu,other=0xffffffffu;
    PortraitMatch result{};
    unsigned bestGroup=0,otherGroup=0;
    bool duplicate=false;
    const auto consider=[&](unsigned a,unsigned b,unsigned weight,unsigned distance){
        const unsigned group=ramps[a]?ramps[a]:16u+a;
        if(distance<best){
            if(result.valid&&bestGroup!=group){other=best;otherGroup=bestGroup;}
            best=distance;bestGroup=group;result={a,b,weight,true};duplicate=false;
            if(otherGroup==group)other=0xffffffffu;
        }else if(group!=bestGroup){
            if(distance<other){other=distance;otherGroup=group;}
        }
    };
    for(unsigned a=0;a<15;++a){
        int d[3];
        for(unsigned k=0;k<3;++k)d[k]=c[k]-PortraitChannel(original.pens[a],shifts[k]);
        consider(a,a,0,PortraitDistance(d[0],d[1],d[2]));
        if(!ramps[a])continue;
        // Only adjacent pens within a contiguous material ramp.
        const unsigned b=a+1;
        if(b>=15||ramps[b]!=ramps[a])continue;
        int v[3];
        for(unsigned k=0;k<3;++k)
            v[k]=PortraitChannel(original.pens[b],shifts[k])-PortraitChannel(original.pens[a],shifts[k]);
        const int denominator=3*v[0]*v[0]+4*v[1]*v[1]+3*v[2]*v[2];
        if(!denominator)continue;
        const int dot=3*d[0]*v[0]+4*d[1]*v[1]+3*d[2]*v[2];
        if(dot<=0||dot>=denominator)continue;
        const unsigned t=unsigned((dot*256+denominator/2)/denominator);
        int e[3];
        for(unsigned k=0;k<3;++k)e[k]=d[k]-(v[k]*int(t)/256);
        consider(a,b,t,PortraitDistance(e[0],e[1],e[2]));
    }
    if(!result.valid)return {};
    // Exact duplicate original colors can belong to different materials
    // (Ryu's eye whites and gi, for example). Never invent ownership.
    if(best==0){
        for(unsigned a=0;a<15;++a)
            if(a!=result.a&&original.pens[a]==original.pens[result.a])duplicate=true;
        if(duplicate&&result.a==result.b)return {};
    }
    // Reject unrelated art colors, and ambiguous near-equal material
    // matches. A stable unmodified detail is preferable to a wrong tint.
    if(best>10000u||(best!=0&&other!=0xffffffffu&&other<best+1600u))return {};
    return result;
}
// Calibrated authored art colors. These keys come from the actual 160x120
// source portraits, whose 4-bit channels are expanded by 16 rather than 17.
// Each key owns a specific native material pen; shadows within a material
// retain a relative value. -1 explicitly protects a fixed/ambiguous detail.
// -2 means no calibrated shade: use the conservative general ramp matcher.
struct AuthoredPortraitPen { int pen=-2; unsigned value=100; };
inline AuthoredPortraitPen CalibratedPortraitPen(unsigned rom,unsigned rgb){
    const unsigned r=(rgb>>16)&255u,g=(rgb>>8)&255u,b=rgb&255u;
    const bool nibble16=((r|g|b)&15u)==0u;
    const bool nibble17=(r%17u==0u&&g%17u==0u&&b%17u==0u);
    if(!nibble16&&!nibble17)return {};
    const unsigned key=((r>>4)<<8)|((g>>4)<<4)|(b>>4);
    switch(rom){
    case 8u: {
        switch(key){
        case 0x135u: return {12,100u};
        case 0x222u: return {-1,100u};
        case 0x530u: return {6,100u};
        case 0x731u: return {8,75u};
        case 0x841u: return {5,100u};
        case 0x933u: return {8,100u};
        case 0xfd5u: return {2,100u};
        case 0xdb4u: return {3,100u};
        case 0xc84u: return {3,100u};
        case 0xa72u: return {4,100u};
        case 0xa62u: return {4,100u};
        case 0xc45u: return {7,100u};
        case 0xa34u: return {7,80u};
        case 0x049u: return {11,80u};
        case 0x05du: return {11,100u};
        case 0x6aeu: return {10,100u};
        case 0x37eu: return {10,78u};
        case 0x9eeu: return {9,100u};
        case 0xfe9u: return {0,100u};
        case 0xeb8u: return {1,100u};
        default: break;
        }
        break;
    }
    case 10u: {
        switch(key){
        case 0x400u: return {13,60u};
        case 0x520u: return {10,100u};
        case 0x600u: return {13,100u};
        case 0x740u: return {9,80u};
        case 0x766u: return {-1,100u};
        case 0x800u: return {12,100u};
        case 0x822u: return {13,85u};
        case 0x851u: return {9,100u};
        case 0x988u: return {-1,100u};
        case 0xfffu: return {0,100u};
        case 0xeddu: return {1,100u};
        case 0xdcbu: return {2,100u};
        case 0xba9u: return {2,80u};
        case 0xfd0u: return {5,100u};
        case 0xea0u: return {6,100u};
        case 0xb70u: return {7,100u};
        case 0xa60u: return {8,100u};
        case 0xe95u: return {3,100u};
        case 0xb73u: return {4,100u};
        case 0xb30u: return {11,100u};
        case 0xa20u: return {11,85u};
        case 0xa99u: return {-1,100u};
        case 0xc99u: return {-1,100u};
        case 0xb55u: return {-1,100u};
        default: break;
        }
        break;
    }
    case 12u: {
        switch(key){
        case 0x324u: return {-1,100u};
        case 0x346u: return {-1,100u};
        case 0x410u: return {10,55u};
        case 0x444u: return {-1,100u};
        case 0x469u: return {-1,100u};
        case 0x510u: return {10,75u};
        case 0x566u: return {-1,100u};
        case 0x621u: return {10,100u};
        case 0x689u: return {-1,100u};
        case 0x730u: return {5,70u};
        case 0x788u: return {-1,100u};
        case 0x831u: return {9,100u};
        case 0x840u: return {5,85u};
        case 0x944u: return {-1,100u};
        case 0xb52u: return {7,100u};
        case 0xa42u: return {8,100u};
        case 0xc63u: return {6,90u};
        case 0xfeau: return {2,100u};
        case 0xfc8u: return {3,100u};
        case 0xfa6u: return {3,90u};
        case 0xea6u: return {3,85u};
        case 0xd84u: return {4,100u};
        case 0xc83u: return {4,85u};
        case 0xc82u: return {4,100u};
        case 0xa61u: return {5,100u};
        case 0xb66u: return {-1,100u};
        case 0x9aau: return {-1,100u};
        case 0x89au: return {-1,100u};
        default: break;
        }
        break;
    }
    case 14u: {
        switch(key){
        case 0x204u: return {14,65u};
        case 0x222u: return {0,100u};
        case 0x306u: return {14,100u};
        case 0x444u: return {-1,100u};
        case 0x500u: return {5,60u};
        case 0x529u: return {13,100u};
        case 0x742u: return {9,65u};
        case 0x777u: return {-1,100u};
        case 0x800u: return {5,100u};
        case 0x840u: return {9,75u};
        case 0x999u: return {-1,100u};
        case 0x96fu: return {12,100u};
        case 0x74cu: return {12,82u};
        case 0xb8fu: return {11,100u};
        case 0xdafu: return {10,100u};
        case 0xfcfu: return {10,110u};
        case 0xd11u: return {4,100u};
        case 0xa11u: return {5,90u};
        case 0xf43u: return {3,100u};
        case 0xf87u: return {2,100u};
        case 0xf51u: return {3,90u};
        case 0xf11u: return {3,100u};
        case 0xfc9u: return {6,100u};
        case 0xfa8u: return {7,100u};
        case 0xd87u: return {8,100u};
        case 0xa54u: return {9,100u};
        case 0xb75u: return {8,85u};
        case 0xfffu: return {-1,100u};
        case 0xcccu: return {-1,100u};
        case 0xbbbu: return {-1,100u};
        case 0xaaau: return {-1,100u};
        default: break;
        }
        break;
    }
    case 20u: {
        switch(key){
        case 0x500u: return {12,70u};
        case 0x600u: return {12,85u};
        case 0x700u: return {12,100u};
        case 0x730u: return {14,45u};
        case 0x830u: return {14,50u};
        case 0x900u: return {11,100u};
        case 0x952u: return {5,100u};
        case 0xffcu: return {1,100u};
        case 0xfd9u: return {2,100u};
        case 0xeb7u: return {3,100u};
        case 0xd95u: return {3,85u};
        case 0xb74u: return {4,100u};
        case 0xf30u: return {8,100u};
        case 0xf40u: return {8,100u};
        case 0xd00u: return {9,100u};
        case 0xb00u: return {10,100u};
        case 0xfe2u: return {13,100u};
        case 0xeb1u: return {13,85u};
        case 0xe90u: return {14,100u};
        case 0xc70u: return {14,85u};
        case 0xa50u: return {14,65u};
        case 0xccbu: return {-1,100u};
        case 0xeedu: return {-1,100u};
        default: break;
        }
        break;
    }
    case 28u: {
        switch(key){
        case 0x232u: return {10,100u};
        case 0x343u: return {9,75u};
        case 0x465u: return {9,100u};
        case 0x500u: return {5,70u};
        case 0x520u: return {14,70u};
        case 0x687u: return {8,80u};
        case 0x700u: return {5,100u};
        case 0x730u: return {14,90u};
        case 0x740u: return {14,100u};
        case 0x742u: return {14,100u};
        case 0x798u: return {8,85u};
        case 0x900u: return {4,100u};
        case 0x961u: return {13,100u};
        case 0xf00u: return {2,100u};
        case 0xd00u: return {3,100u};
        case 0xb00u: return {3,85u};
        case 0xdfeu: return {6,100u};
        case 0xacbu: return {7,100u};
        case 0x8a9u: return {8,100u};
        case 0xeb7u: return {11,100u};
        case 0xea6u: return {11,90u};
        case 0xd95u: return {12,110u};
        case 0xb84u: return {12,100u};
        case 0xa71u: return {13,110u};
        case 0xfb4u: return {-1,100u};
        case 0xc92u: return {-1,100u};
        default: break;
        }
        break;
    }
    case 30u: {
        switch(key){
        case 0x300u: return {5,55u};
        case 0x400u: return {5,75u};
        case 0x500u: return {5,100u};
        case 0x600u: return {7,55u};
        case 0x610u: return {4,100u};
        case 0x800u: return {7,70u};
        case 0x820u: return {3,100u};
        case 0x822u: return {-1,100u};
        case 0xc64u: return {1,100u};
        case 0xb53u: return {1,85u};
        case 0xa42u: return {2,100u};
        case 0xf06u: return {-1,100u};
        case 0xf00u: return {6,100u};
        case 0xe00u: return {6,90u};
        case 0xc00u: return {7,100u};
        case 0xa00u: return {7,85u};
        case 0xc54u: return {1,90u};
        case 0xc45u: return {-1,100u};
        case 0xebau: return {-1,100u};
        case 0xc13u: return {-1,100u};
        case 0xb44u: return {-1,100u};
        case 0xd98u: return {-1,100u};
        default: break;
        }
        break;
    }
    case 32u: {
        switch(key){
        case 0x501u: return {5,60u};
        case 0x710u: return {5,75u};
        case 0x820u: return {9,60u};
        case 0x821u: return {5,100u};
        case 0x920u: return {9,65u};
        case 0x930u: return {9,70u};
        case 0xfcbu: return {1,100u};
        case 0xe98u: return {2,100u};
        case 0xc65u: return {3,100u};
        case 0xa43u: return {4,100u};
        case 0xffau: return {6,100u};
        case 0xfd4u: return {7,100u};
        case 0xfc6u: return {7,90u};
        case 0xfb3u: return {8,95u};
        case 0xfa3u: return {8,100u};
        case 0xfa2u: return {8,100u};
        case 0xe81u: return {8,85u};
        case 0xd70u: return {9,110u};
        case 0xd60u: return {9,105u};
        case 0xc50u: return {9,100u};
        case 0xb40u: return {9,90u};
        case 0xa40u: return {9,80u};
        case 0x085u: return {10,100u};
        case 0x063u: return {11,100u};
        case 0x042u: return {12,100u};
        case 0x031u: return {13,100u};
        case 0x020u: return {14,100u};
        case 0xeeeu: return {-1,100u};
        case 0xbbbu: return {-1,100u};
        default: break;
        }
        break;
    }
    default: break;
    }
    return {};
}
inline unsigned ApplyAuthoredPortraitPen(unsigned rgb,const Slot& original,const Slot& wanted,
                                        AuthoredPortraitPen p){
    if(p.pen<0)return rgb;
    const unsigned i=unsigned(p.pen);
    if(original.pens[i]==wanted.pens[i])return rgb;
    unsigned result=0;
    for(unsigned shift:{8u,4u,0u}){
        const unsigned channel=unsigned(PortraitChannel(wanted.pens[i],shift));
        result|=std::min(255u,(channel*p.value+50u)/100u)<<(shift*2u);
    }
    return result;
}
inline unsigned ProjectProfileRGB(unsigned rom,unsigned rgb,const Slot& original,const Slot& wanted){
    const auto authored=CalibratedPortraitPen(rom,rgb);
    if(authored.pen!=-2)return ApplyAuthoredPortraitPen(rgb,original,wanted,authored);
    const auto m=MapPortraitColor(rom,rgb,original);
    if(!m.valid)return rgb;
    unsigned result=0;
    for(unsigned shift:{8u,4u,0u}){
        const int deltaA=PortraitChannel(wanted.pens[m.a],shift)-PortraitChannel(original.pens[m.a],shift);
        const int deltaB=PortraitChannel(wanted.pens[m.b],shift)-PortraitChannel(original.pens[m.b],shift);
        const int delta=(deltaA*int(256-m.weight)+deltaB*int(m.weight))/256;
        const int source=int((rgb>>(shift*2u))&255u);
        result|=unsigned(std::clamp(source+delta,0,255))<<(shift*2u);
    }
    return result;
}
inline uint32_t ProjectProfilePixel(unsigned rom,uint32_t pixel,const Slot& original,const Slot& wanted){
    if(!(pixel>>24))return pixel;
    const unsigned rgb=((pixel&255u)<<16)|(pixel&0xff00u)|((pixel>>16)&255u);
    const unsigned out=ProjectProfileRGB(rom,rgb,original,wanted);
    return (pixel&0xff000000u)|((out&255u)<<16)|(out&0xff00u)|((out>>16)&255u);
}
inline uint16_t ProjectProfileWord(unsigned rom,uint16_t word,const Slot& original,const Slot& wanted){
    const unsigned rgb=(((word>>8)&15u)*17u<<16)|(((word>>4)&15u)*17u<<8)|((word&15u)*17u);
    const unsigned c=ProjectProfileRGB(rom,rgb,original,wanted);
    return uint16_t((word&0xf000u)|((((c>>16)&255u)+8u)/17u<<8)|
        ((((c>>8)&255u)+8u)/17u<<4)|((c&255u)+8u)/17u);
}
// The 384x224 Characters.png contains 18 small independently authored
// cells. Their exact source colors differ from the 160x120 portraits
// (including mixed 4-bit expansion rules). Never use large portrait
// shade calibration to guess a small cell's material ownership.
inline int GridSourcePen(unsigned rom,unsigned rgb){
    switch(rom){
    case 0u:
        switch(rgb){
        case 0x000000u:return 0;
        case 0xeeee00u:return 3;
        case 0x0044bbu:return 8;
        case 0x0088ddu:return 9;
        case 0x773311u:return 14;
        case 0xcc8800u:return 5;
        case 0x000066u:return 7;
        case 0xeebb00u:return 4;
        case 0xaa6600u:return 13;
        case 0xeeaa66u:return 12;
        case 0xffff88u:return 2;
        case 0x00bbffu:return 10;
        case 0xffffffu:return 6;
        case 0xffcc88u:return 11;
        default:return -1;
        }
    case 2u:
        switch(rgb){
        case 0x2222ffu:return 1;
        case 0x2222ddu:return 2;
        case 0x0077ffu:return 0;
        case 0x995500u:return 9;
        case 0x222299u:return 3;
        case 0x222222u:return 14;
        case 0xffee22u:return 6;
        case 0xffff22u:return 5;
        case 0xffbb22u:return 7;
        case 0xbb7711u:return 8;
        case 0xff2222u:return 13;
        case 0xeecc99u:return 11;
        case 0xffeebbu:return 10;
        case 0x222266u:return 4;
        case 0xccaa77u:return 12;
        default:return -1;
        }
    case 4u:
        switch(rgb){
        case 0xccccddu:return 3;
        case 0xeeeeffu:return 2;
        case 0xffffffu:return 1;
        case 0xbb7744u:return 11;
        case 0xaaaabbu:return 4;
        case 0x777788u:return 5;
        case 0x000000u:return 0;
        case 0x555566u:return 6;
        case 0xffcc00u:return 9;
        case 0x995522u:return 12;
        case 0xff0000u:return 8;
        case 0xdd9900u:return 10;
        case 0x333344u:return 7;
        case 0x773300u:return 13;
        case 0x551100u:return 14;
        default:return -1;
        }
    case 6u:
        switch(rgb){
        case 0x442200u:return 5;
        case 0x116622u:return 13;
        case 0xffeeaau:return 1;
        case 0x995500u:return 4;
        case 0xffff22u:return 6;
        case 0xffffffu:return 0;
        case 0x11aa44u:return 11;
        case 0xeeaa77u:return 2;
        case 0xffbb00u:return 8;
        case 0x224411u:return 13;
        case 0xffdd00u:return 7;
        case 0xcc8822u:return 3;
        case 0xcc8800u:return 8;
        case 0x882211u:return 5;
        case 0xee0000u:return 14;
        default:return -1;
        }
    case 8u:
        switch(rgb){
        case 0x805030u:return 5;
        case 0xc09040u:return 3;
        case 0xc04050u:return 7;
        case 0x801030u:return 8;
        case 0xf0d032u:return 2;
        case 0x311020u:return 8;
        case 0x503000u:return 6;
        case 0x000090u:return 12;
        case 0x0050d0u:return 11;
        case 0x7093f0u:return 10;
        case 0x000070u:return 13;
        case 0xb07040u:return 4;
        case 0xe0a070u:return 1;
        case 0xf0e090u:return 0;
        case 0x90e0e0u:return 9;
        case 0xf0f0f0u:return -1;
        default:return -1;
        }
    case 10u:
        switch(rgb){
        case 0xf0d000u:return 5;
        case 0xb03000u:return 11;
        case 0x101000u:return 14;
        case 0xe0d0c0u:return 1;
        case 0xf0f0f0u:return 0;
        case 0x800000u:return 12;
        case 0xe0a000u:return 6;
        case 0x600000u:return 13;
        case 0xe09050u:return 3;
        case 0xd0c0b0u:return 2;
        case 0xc07030u:return 4;
        case 0x805000u:return 9;
        case 0xb07000u:return 7;
        case 0x503000u:return 10;
        case 0xa06000u:return 8;
        case 0x000000u:return 14;
        default:return -1;
        }
    case 12u:
        switch(rgb){
        case 0xaa4422u:return 8;
        case 0xdd6622u:return 7;
        case 0xffaa77u:return 6;
        case 0x883322u:return 9;
        case 0x111111u:return 0;
        case 0x551100u:return 10;
        case 0xdd9933u:return 4;
        case 0xaa6611u:return 5;
        case 0xffeeaau:return 2;
        case 0xffbb77u:return 3;
        case 0xffffffu:return 1;
        default:return -1;
        }
    case 14u:
        switch(rgb){
        case 0xff1111u:return 3;
        case 0x111111u:return 0;
        case 0xdd1111u:return 4;
        case 0xaa66eeu:return 12;
        case 0x7733aau:return 13;
        case 0xaa1111u:return 5;
        case 0xbb88ffu:return 11;
        case 0xddaaffu:return 10;
        case 0x661188u:return 14;
        case 0xff8877u:return 2;
        case 0xaa5511u:return 9;
        case 0xdd8877u:return 8;
        case 0xffaa88u:return 7;
        case 0xffffffu:return 1;
        case 0xffdd99u:return 6;
        default:return -1;
        }
    case 18u:
        switch(rgb){
        case 0xc8e8d8u:return 9;
        case 0xf8a870u:return 2;
        case 0xe88850u:return 3;
        case 0xf8c898u:return 1;
        case 0xf8f8f8u:return 8;
        case 0xb86040u:return 4;
        case 0x883000u:return 5;
        case 0xb80000u:return 14;
        case 0xa80000u:return 7;
        case 0xb8c8b8u:return 10;
        case 0xf80000u:return 13;
        case 0x98a898u:return 11;
        case 0x101010u:return 0;
        default:return -1;
        }
    case 20u:
        switch(rgb){
        case 0xf0d020u:return 13;
        case 0xd00000u:return 9;
        case 0xf0f0c0u:return 1;
        case 0xf04000u:return 8;
        case 0xe09000u:return 14;
        case 0xf0d090u:return 2;
        case 0xe0a060u:return 3;
        case 0xb07040u:return 4;
        case 0xb00000u:return 10;
        case 0x900000u:return 11;
        case 0x905020u:return 5;
        case 0x101010u:return 0;
        case 0xf0f0a0u:return 7;
        case 0x700000u:return 12;
        case 0xf0f0f0u:return 6;
        default:return -1;
        }
    case 22u:
        switch(rgb){
        case 0xf0a070u:return 2;
        case 0x4090f0u:return 9;
        case 0xf0e0a0u:return 1;
        case 0x0030a0u:return 11;
        case 0x0060d0u:return 10;
        case 0xe08060u:return 3;
        case 0xb05030u:return 4;
        case 0x803010u:return 5;
        case 0x502000u:return 6;
        case 0xf0f0f0u:return 0;
        case 0xf0f020u:return 13;
        case 0x70c0f0u:return 8;
        case 0xa0f0f0u:return 7;
        case 0x001070u:return 12;
        case 0x904020u:return 14;
        default:return -1;
        }
    case 24u:
        switch(rgb){
        case 0x802010u:return 4;
        case 0xa05020u:return 3;
        case 0xe0d0d0u:return 12;
        case 0x906070u:return 14;
        case 0xc0a0b0u:return 13;
        case 0xd09060u:return 1;
        case 0xc07050u:return 2;
        case 0x101010u:return 0;
        case 0xf00000u:return 6;
        case 0xd0a000u:return 8;
        case 0x601000u:return 5;
        case 0xb08000u:return 9;
        case 0x705000u:return 11;
        case 0x907000u:return 10;
        case 0xf0d000u:return 7;
        default:return -1;
        }
    case 26u:
        switch(rgb){
        case 0xf6d594u:return 2;
        case 0xe6a462u:return 3;
        case 0x733100u:return 6;
        case 0xb47341u:return 4;
        case 0x412000u:return 0;
        case 0x945220u:return 5;
        case 0xf6f6c5u:return 1;
        case 0xa4b4a4u:return 12;
        case 0xf6f6f6u:return 11;
        default:return -1;
        }
    case 28u:
        switch(rgb){
        case 0xee0000u:return 2;
        case 0xcc0000u:return 3;
        case 0x446655u:return 9;
        case 0xff4400u:return 1;
        case 0x002222u:return 0;
        case 0x990000u:return 4;
        case 0xeebb77u:return 11;
        case 0x223322u:return 10;
        case 0xbb8844u:return 12;
        case 0x774422u:return 14;
        case 0x996611u:return 13;
        case 0xaaccbbu:return 7;
        case 0x660000u:return 5;
        case 0x779988u:return 8;
        case 0xddffeeu:return 6;
        default:return -1;
        }
    case 30u:
        switch(rgb){
        case 0x111111u:return 0;
        case 0xff0000u:return 6;
        case 0x882200u:return 3;
        case 0x661100u:return 4;
        case 0x440000u:return 5;
        case 0xbb0000u:return 7;
        case 0x330066u:return 9;
        case 0x440077u:return 8;
        case 0xaa4422u:return 2;
        case 0x220055u:return 10;
        case 0x551199u:return 8;
        default:return -1;
        }
    case 32u:
        switch(rgb){
        case 0xf0c0a0u:return 1;
        case 0xe0a070u:return 2;
        case 0xc07050u:return 3;
        case 0xf09020u:return 8;
        case 0xf0f0a0u:return 6;
        case 0xf0c040u:return 7;
        case 0xc06010u:return 9;
        case 0x603000u:return 5;
        case 0x905020u:return 4;
        case 0x006040u:return 11;
        case 0x004020u:return 13;
        case 0x008050u:return 10;
        case 0x005030u:return 12;
        case 0x002010u:return 14;
        case 0xf0f0f0u:return 0;
        default:return -1;
        }
    case 34u:
        switch(rgb){
        case 0x60a0c0u:return 8;
        case 0x408090u:return 9;
        case 0xf05000u:return 12;
        case 0x60c0f0u:return 7;
        case 0x804020u:return 5;
        case 0xf0b080u:return 2;
        case 0xf0d0a0u:return 1;
        case 0x502000u:return 6;
        case 0xc06040u:return 4;
        case 0xe09060u:return 3;
        case 0xf0f000u:return 14;
        case 0x206060u:return 10;
        case 0xf0f0b0u:return 13;
        case 0x004040u:return 11;
        case 0x101010u:return 0;
        default:return -1;
        }
    case 36u:
        switch(rgb){
        case 0xf0e0a0u:return 1;
        case 0xf0b880u:return 2;
        case 0xe08058u:return 3;
        case 0x0058f0u:return 7;
        case 0x0098f0u:return 6;
        case 0xb84828u:return 4;
        case 0x681808u:return 5;
        case 0xe0a000u:return 14;
        case 0xf0f018u:return 13;
        case 0x0028d0u:return 8;
        case 0x000038u:return 12;
        case 0x001880u:return 10;
        case 0x000858u:return 11;
        case 0x0018a0u:return 9;
        case 0xf0f0f0u:return 0;
        default:return -1;
        }
    default:return -1;
    }
}
inline unsigned PixelRGB(uint32_t pixel){
    return ((pixel&255u)<<16)|(pixel&0xff00u)|((pixel>>16)&255u);
}
inline uint32_t WithPixelRGB(uint32_t pixel,unsigned rgb){
    return (pixel&0xff000000u)|((rgb&255u)<<16)|(rgb&0xff00u)|((rgb>>16)&255u);
}
inline uint32_t ProjectGridPixel(unsigned rom,uint32_t pixel,unsigned x,unsigned y,
                                 const Slot& base,const Slot& wanted){
    if(!(pixel>>24))return pixel;
    const unsigned rgb=PixelRGB(pixel);
    int pen=GridSourcePen(rom,rgb);
    // Source cell Ryu: the single white eye pixel is (18,11).
    // The other 79 pixels of the same RGB are cloth highlights.
    if(rom==0x12u&&rgb==0xf8f8f8u&&x==18u&&y==11u)pen=6;
    if(pen<0)return pixel; // preserve authored ink and unknown colors
    return WithPixelRGB(pixel,ApplyAuthoredPortraitPen(rgb,base,wanted,{pen,100}));
}
// Ryu's source large portrait shares the gi ramp with eye whites and
// the two trailing headband ribbons. Their ownership is spatial, not RGB.
inline int RyuGiPen(unsigned rgb){
    const unsigned k=(((rgb>>20)&15u)<<8)|(((rgb>>12)&15u)<<4)|((rgb>>4)&15u);
    switch(k){
    case 0xfffu:return 8;
    case 0xdedu:case 0xcedu:return 9;
    case 0xbcbu:return 10;
    case 0x9a9u:return 11;
    case 0x787u:case 0x565u:return 12;
    default:return -1;
    }
}
// Original K's native VS art confirms that the headband shares the
// costume ramp. Only the actual eye whites must remain independent.
inline constexpr bool RyuPortraitEye(unsigned x,unsigned y){
    return y==20u&&(x==73u||x==74u);
}
inline uint32_t ProjectSelectorPortraitPixel(unsigned rom,uint32_t pixel,unsigned x,unsigned y,
                                             const Slot& base,const Slot& wanted){
    if(!(pixel>>24))return pixel;
    if(rom==0x12u){
        const unsigned rgb=PixelRGB(pixel);
        int pen=RyuGiPen(rgb);
        // The headband and both ribbons darken with the gi for Original K.
        // Preserve facial white via the separate body pen 6.
        if(pen==8&&RyuPortraitEye(x,y))pen=6;
        if(pen>=0)return WithPixelRGB(pixel,ApplyAuthoredPortraitPen(rgb,base,wanted,
            {pen, rgb==0x506050u?70u:100u}));
    }
    return ProjectProfilePixel(rom,pixel,base,wanted);
}
// Ryu's original P body uses two white pens: face 6, gi 8. Native VS
// art has separate palette banks and may mix both materials in one bank.
// A cloth shade elsewhere in a bank is NOT evidence that every white is gi.
inline bool RyuVersusSkin(unsigned w,const Slot& base){
    for(unsigned i=1;i<=5;++i)if(w==base.pens[i])return true;
    const unsigned r=(w>>8)&15u,g=(w>>4)&15u,b=w&15u;
    return r>=8u&&r>=g+2u&&g>=b+1u&&g>=3u;
}
inline int RyuVersusGi(unsigned w){
    return RyuGiPen(((w>>8)&15u)*17u*65536u+((w>>4)&15u)*17u*256u+(w&15u)*17u);
}
inline void ProjectVersusBank(unsigned rom,uint16_t* row,const Slot& base,const Slot& wanted){
    bool face=false;unsigned whites=0,clothMask=0;
    int clothWhite=-1;
    if(rom==0x12u){
        for(unsigned pen=0;pen<15;++pen){
            const unsigned w=row[pen]&0xfffu;
            const int gi=RyuVersusGi(w);
            if(gi>=9)clothMask|=1u<<unsigned(gi-9);
            if(w==0xfffu)++whites;
            if(RyuVersusSkin(w,base))face=true;
        }
        // A mixed bank with two white pens can identify the cloth white
        // only by a unique ordered run into the next two gi ramp shades.
        if(face&&whites>=2u){
            for(unsigned pen=0;pen+2<15;++pen){
                if((row[pen]&0xfffu)!=0xfffu||RyuVersusGi(row[pen+1]&0xfffu)!=9||
                    RyuVersusGi(row[pen+2]&0xfffu)!=10)continue;
                if(clothWhite>=0){clothWhite=-1;break;}
                clothWhite=int(pen);
            }
        }
    }
    const bool cloth=(clothMask&(clothMask-1u))!=0u;
    for(unsigned pen=0;pen<15;++pen){
        const uint16_t original=row[pen];const unsigned w=original&0xfffu;
        if(rom==0x12u){
            if(w==0xfffu){
                if(cloth&&(!face||int(pen)==clothWhite))
                    row[pen]=uint16_t((original&0xf000u)|wanted.pens[8]);
                else if(face&&base.pens[6]!=wanted.pens[6])
                    row[pen]=uint16_t((original&0xf000u)|wanted.pens[6]);
                continue;
            }
            // Preserve near-white facial highlights rather than feeding
            // them to the generic RGB projection's cloth interpolation.
            const unsigned r=(w>>8)&15u,g=(w>>4)&15u,b=w&15u;
            if(face&&std::min({r,g,b})>=14u)continue;
            const int gi=RyuVersusGi(w);
            if(gi>=9){
                if(cloth&&base.pens[unsigned(gi)]!=wanted.pens[unsigned(gi)])
                    row[pen]=uint16_t((original&0xf000u)|wanted.pens[unsigned(gi)]);
                continue;
            }
        }
        row[pen]=ProjectProfileWord(rom,original,base,wanted);
    }
}
inline bool MatchesRow(const uint16_t* row,const Slot& palette,unsigned line){
    for(unsigned pen=0;pen<15;++pen)if((row[pen]&0xfffu)!=palette.pens[line*16+pen])return false;
    return true;
}
inline void ReplaceRow(uint16_t* row,const Slot& palette,unsigned line){
    for(unsigned pen=0;pen<15;++pen)row[pen]=uint16_t((row[pen]&0xf000u)|palette.pens[line*16+pen]);
}
// An animation can upload a different body/effect line into the same
// fighter bank, or change only selected pens. Match all six original
// lines by actual contents, not the destination bank's line number.
struct AnimationRowMatch {
    const Slot* original=nullptr;
    unsigned line=0, matches=0, distinct=0;
};
inline AnimationRowMatch MatchAnimationRow(const uint16_t* row,const Slot& p,
                                           const Slot& k,unsigned expected){
    AnimationRowMatch best;
    for(unsigned line=0;line<3;++line)for(const Slot* src:{&p,&k}){
        unsigned matches=0,distinct=0;
        std::array<uint16_t,15> seen{};
        for(unsigned pen=0;pen<15;++pen){
            const uint16_t value=row[pen]&0xfffu;
            if(value!=src->pens[line*16+pen])continue;
            ++matches;
            bool unique=true;
            for(unsigned j=0;j<distinct;++j)if(seen[j]==value)unique=false;
            if(unique)seen[distinct++]=value;
        }
        if(matches>best.matches||(matches==best.matches&&
           (distinct>best.distinct||(distinct==best.distinct&&line==expected&&best.line!=expected))))
            best={src,line,matches,distinct};
    }
    return best;
}
inline bool AnimationRowRecognized(const AnimationRowMatch& m,bool exactOnly=false){
    return m.original&&(m.matches==15u||( !exactOnly&&m.matches>=8u&&m.distinct>=4u));
}
inline void ApplyAnimationRow(uint16_t* row,const AnimationRowMatch& m,const Slot& wanted){
    if(!AnimationRowRecognized(m))return;
    // Full match: exact pen-for-pen replacement, including shared colors.
    // A modified animation row: retain the animation's changed pens and
    // replace the surviving native costume colors by their original index.
    for(unsigned pen=0;pen<15;++pen){
        const unsigned at=m.line*16+pen;
        if((row[pen]&0xfffu)==m.original->pens[at])
            row[pen]=uint16_t((row[pen]&0xf000u)|wanted.pens[at]);
    }
}
// Cyclops's jacket/optic intro uploads darkened BODY palette rows.
// Replay 1048..1118: both native P and K rows use these eight exact
// per-channel nibble transforms. Recognize every visible pen before
// applying the same lighting to the accepted costume. Never touch
// the jacket's separate ink, other palette banks or CPU ownership.
struct CyclopsIntroShade {unsigned subtract,extraAt;};
inline constexpr std::array<CyclopsIntroShade,8> CyclopsIntroShades{{
    {1,16},{1,9},{2,16},{2,10},{3,16},{4,16},{4,12},{3,11}
}};
inline constexpr uint16_t ShadeCyclopsIntro(uint16_t rgb,CyclopsIntroShade shade){
    unsigned result=0;
    for(unsigned shift=0;shift<12;shift+=4){
        const unsigned v=(rgb>>shift)&15u;
        const unsigned delta=shade.subtract+unsigned(v>=shade.extraAt);
        result|=(v>delta?v-delta:0u)<<shift;
    }
    return uint16_t(result);
}
inline bool ApplyCyclopsIntroShade(uint16_t* row,const Slot& p,const Slot& k,const Slot& wanted){
    for(const auto shade:CyclopsIntroShades)for(const Slot* original:{&p,&k}){
        bool exact=true;
        for(unsigned pen=0;pen<15;++pen)
            if((row[pen]&0xfffu)!=ShadeCyclopsIntro(original->pens[pen],shade)){
                exact=false;break;
            }
        if(!exact)continue;
        for(unsigned pen=0;pen<15;++pen)
            row[pen]=uint16_t((row[pen]&0xf000u)|ShadeCyclopsIntro(wanted.pens[pen],shade));
        return true;
    }
    return false;
}
// A scripted intro can use a differently ordered costume palette. Unlike
// the normal combat rows, matching pen positions is not sufficient.
// Require a recognizable ORIGINAL body ramp, then substitute its colors
// wherever they occur. Preserve other animation-specific colors verbatim.
inline unsigned CostumeRampMatches(const uint16_t* row,const Slot& original){
    unsigned matches=0;
    // Cyclops's first five native body pens are the blue/red costume ramp.
    for(unsigned i=0;i<5;++i){
        bool duplicate=false;
        for(unsigned j=0;j<i;++j)if(original.pens[j]==original.pens[i])duplicate=true;
        if(duplicate)continue;
        for(unsigned pen=0;pen<15;++pen)
            if((row[pen]&0xfffu)==original.pens[i]){++matches;break;}
    }
    return matches;
}
inline bool RecolorCostumeRamp(uint16_t* row,const Slot& p,const Slot& k,const Slot& wanted){
    const unsigned pm=CostumeRampMatches(row,p),km=CostumeRampMatches(row,k);
    if(std::max(pm,km)<3u||pm==km)return false;
    const Slot& original=pm>km?p:k;
    for(unsigned pen=0;pen<15;++pen){
        const unsigned rgb=row[pen]&0xfffu;
        int found=-1;
        for(unsigned i=0;i<15;++i)if(original.pens[i]==rgb){
            if(found>=0&&wanted.pens[unsigned(found)]!=wanted.pens[i]){found=-1;break;}
            found=int(i);
        }
        if(found>=0)row[pen]=uint16_t((row[pen]&0xf000u)|wanted.pens[unsigned(found)]);
    }
    return true;
}
inline Catalog& Current(){static Catalog value;return value;}
}
