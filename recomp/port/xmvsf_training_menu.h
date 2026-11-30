// Original Stage23 training options: exact row order, native small glyph
// sheet, blue outline and bright selected text; no recomp Menu dependency.
#pragma once
#include "xmvsf_home.h"
#include "../runtime/game.h"
#include <cstdio>
#include <string>
namespace port::xmvsf_home {
class TrainingMenu {
    bool open_=false;
    unsigned row_=0;
    Font font_;
    bool loaded_=false;
    static constexpr const char* labels_[11]={"HITBOXES","DISPLAY DATA","INFINITE METER","DIZZY",
        "DAMAGE MODE","DUMMY HP 1","DUMMY HP 2","PLAYER SELECT","RETURN","MAIN MENU","FRAME DATA"};
    static const char* on(bool value){return value?"ON":"OFF";}
    static void toggle(const char* name){cps2recomp::SetFeature(name,!cps2recomp::FeatureSetting(name));}
    static const char* hpName(unsigned i){return i==5?"xmvsf_dummy_hp1":"xmvsf_dummy_hp2";}
    std::string line(unsigned i)const{
        using namespace cps2recomp;
        const char* value="";
        switch(i){
        case 0:value=on(FeatureSetting("hit_boxes"));break;
        case 1:value=on(FeatureSetting("xmvsf_training_display"));break;
        case 2:value=on(FeatureSetting("gauge_refill"));break;
        case 3:value=on(!FeatureSetting("xmvsf_training_no_dizzy"));break;
        case 4:value=FeatureSetting("xmvsf_training_ko")?"KO ENABLED":"REGENERATE";break;
        case 5:case 6:{int v=FeatureSetting(hpName(i));return std::string(labels_[i])+" "+std::to_string(v>0&&v<10?v*10:100)+"%";}
        case 7:value=FeatureSetting("xmvsf_training_player2")?"P2":"P1";break;
        case 10:value=on(FeatureSetting("xmvsf_training_frame_data"));break;
        }
        return std::string(labels_[i])+(*value?" ":"")+value;
    }
public:
    enum class Action{None,Move,Select,Close,Main};
    bool Active()const{return open_;}
    void Open(){open_=true;row_=0;}
    void Close(){open_=false;}
    Action Press(unsigned buttons){
        using namespace cps2recomp;
        if(!open_)return Action::None;
        if(buttons&recomp::kMenuBack){Close();return Action::Close;}
        if(buttons&recomp::kMenuConfirm){
            switch(row_){
            case 0:toggle("hit_boxes");break;
            case 1:toggle("xmvsf_training_display");break;
            case 2:toggle("gauge_refill");break;
            case 3:toggle("xmvsf_training_no_dizzy");break;
            case 4:toggle("xmvsf_training_ko");break;
            case 5:case 6:SetFeatureValue(hpName(row_),(FeatureSetting(hpName(row_))+1)%10);break;
            case 7:toggle("xmvsf_training_player2");break;
            case 8:Close();return Action::Close;
            case 9:Close();return Action::Main;
            case 10:toggle("xmvsf_training_frame_data");SetFeature("frame_data",false);SetFeature("frame_meter",false);break;
            }
            return Action::Select;
        }
        if(buttons&recomp::kMenuUp){row_=(row_+10)%11;return Action::Move;}
        if(buttons&recomp::kMenuDown){row_=(row_+1)%11;return Action::Move;}
        return Action::None;
    }
    void DrawData(std::vector<uint32_t>& pixels,int width,int height,const uint8_t* ram){
        if(open_||!ram||!cps2recomp::FeatureOn("xmvsf_training_display")||width<224||height<160||
           pixels.size()<size_t(width)*height)return;
        if(!loaded_){font_.Load("sf2fontsmall.png",8);loaded_=true;}
        if(!font_.sheet.Valid())return;
        const int y=height-25;
        for(int yy=y;yy<height-4;++yy)for(int xx=3;xx<width-3;++xx){
            auto& px=pixels[size_t(yy)*width+xx];px=0xff000000u|((px&0x00fefefeu)>>1);
        }
        for(unsigned n=0;n<2;++n){
            const unsigned p=0x4000u+n*0x400u;
            char line[80];
            std::snprintf(line,sizeof(line),"P%u HP:%03u  METER:%u  COMBO:%u",n+1,
                unsigned(ram[p+0x210])*256u+ram[p+0x211],unsigned(ram[p+0x214]),unsigned(ram[p+0x110]));
            font_.Text(pixels,width,height,line,6,y+1+int(n)*10,1.f,235,0);
        }
    }
    // Composited directly over the native presentation copy. The original
    // stage continues behind the menu, but physical gameplay input is masked.
    void Draw(std::vector<uint32_t>& pixels,int width,int height){
        if(!open_||width<224||height<160||pixels.size()<size_t(width)*height)return;
        if(!loaded_){font_.Load("sf2fontsmall.png",8);loaded_=true;}
        const int x=width/8,y=height/12,w=width*3/4,h=height*5/6;
        const uint32_t border=0xffe16e41u; // RGB 65,110,225
        for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx){
            auto& px=pixels[size_t(yy)*width+xx];
            if(xx==x||yy==y||xx==x+w-1||yy==y+h-1)px=border;
            else px=0xff000000u|((px&0x00f0f0f0u)>>4);
        }
        const int margin=std::max(6,w/35),left=x+margin;
        const int step=std::max(10,(h-27)/11);
        auto text=[&](const char* str,int xx,int yy,int bright){
            if(font_.sheet.Valid())font_.Text(pixels,width,height,str,xx,yy,1.f,bright,0);
            else {
                const recomp::text::Canvas canvas{pixels.data(),width,height};
                const auto c=static_cast<uint8_t>(bright);
                canvas.Text(float(xx),float(yy),1,0,{c,c,c,255},str);
            }
        };
        text("TRAINING OPTIONS",left,y+5,235);
        for(unsigned i=0;i<11;++i){
            auto str=line(i);
            text(str.c_str(),left+3,y+16+int(i)*step,i==row_?255:82);
        }
        text("UP/DOWN  A SELECT  B/ESC BACK",left,y+h-10,235);
    }
};
}
