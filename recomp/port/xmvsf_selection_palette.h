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
            unsigned side,id,slot;
            while(f>>side>>id>>slot)if(side<2&&id<19&&slot<9&&rows[id][slot].valid)choices[side][id]=slot;
        }
        return loaded;
    }
    void Save()const {
        if(choicePath.empty())return;
        std::ofstream f(choicePath,std::ios::trunc);
        if(!f)return;
        for(unsigned side=0;side<2;++side)for(unsigned id=0;id<19;++id)
            f<<side<<' '<<id<<' '<<choices[side][id]<<'\n';
    }
    static bool ValidId(unsigned rom){return rom<=36u&&!(rom&1u);}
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
            if(Get(rom,next)){if(v==next)return false;v=next;Save();return true;}
        }
        return false;
    }
};
inline Catalog& Current(){static Catalog value;return value;}
}
