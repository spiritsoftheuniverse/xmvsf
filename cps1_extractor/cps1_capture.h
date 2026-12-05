// Included immediately above CpsDraw() in the isolated FBNeo donor.
// Uses the actual CPS-1 renderer; never calls a CPS-2 layer function.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <cstdint>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
namespace cps1_extract {
static bool write(const std::string& path,const void* data,size_t bytes){
    FILE* f=std::fopen(path.c_str(),"wb");
    if(!f)return false;
    const bool ok=std::fwrite(data,1,bytes,f)==bytes;
    return std::fclose(f)==0&&ok;
}
static unsigned reg(unsigned offset){
    return BURN_ENDIAN_SWAP_INT16(*reinterpret_cast<UINT16*>(CpsSaveReg[0]+offset));
}
static bool mkdir(const char* name){
#ifdef _WIN32
    return _mkdir(name)==0;
#else
    return ::mkdir(name,0755)==0;
#endif
}
static bool render(int mask,std::vector<unsigned char>& rgba){
    const int w=nCpsScreenWidth,h=nCpsScreenHeight;
    const size_t bytes=size_t(w)*h*4;
    std::vector<unsigned char> first(bytes);
    rgba.resize(bytes);
    nBurnLayer=mask;
    for(int pass=0;pass<2;++pass){
        for(int y=0;y<h;++y)
            std::memset(pBurnDraw+size_t(y)*nBurnPitch,pass?0xe9:0x17,size_t(w)*4);
        nBgHi=0;
        Cps1Layers();
        for(int y=0;y<h;++y)
            std::memcpy((pass?rgba.data():first.data())+size_t(y)*w*4,
                        pBurnDraw+size_t(y)*nBurnPitch,size_t(w)*4);
    }
    for(size_t i=0;i<bytes;i+=4){
        const bool painted=first[i]==rgba[i]&&first[i+1]==rgba[i+1]&&first[i+2]==rgba[i+2];
        rgba[i]=painted?first[i+2]:0;
        rgba[i+1]=painted?first[i+1]:0;
        rgba[i+2]=painted?first[i]:0;
        rgba[i+3]=painted?255:0;
    }
    return true;
}
static void capture(){
    const char* root=std::getenv("CPS1_CAPTURE_DIR");
    if(!root||!*root||Cps!=1||!pBurnDraw||!CpsRam90||!CpsSaveReg[0]||
       !CpsPal||!CpsGfx||nBurnBpp!=4||nCpsScreenWidth<=0||
       nCpsScreenHeight<=0||nBurnPitch<nCpsScreenWidth*4)return;
    const char* driver=BurnDrvGetTextA(DRV_NAME);
    if(!driver||std::strcmp(driver,"sf2hf"))return;
    const std::string base(root),flag=base+"/START.flag";
    FILE* trigger=std::fopen(flag.c_str(),"rb");
    if(!trigger)return;
    std::fclose(trigger);
    std::string dir;
    for(unsigned n=1;n<=9999;++n){
        char leaf[24];std::snprintf(leaf,sizeof(leaf),"/shot_%04u",n);
        if(mkdir((base+leaf).c_str())){dir=base+leaf;break;}
    }
    if(dir.empty())return;
    if(std::remove(flag.c_str())!=0)return;
    const int w=nCpsScreenWidth,h=nCpsScreenHeight;
    const int oldMask=nBurnLayer,oldBg=nBgHi,oldStart=nStartline,oldEnd=nEndline;
    const int oldControl=LayerCont;
    std::vector<unsigned char> original(size_t(h)*nBurnPitch);
    std::memcpy(original.data(),pBurnDraw,original.size());
    std::vector<unsigned char> native(size_t(w)*h*4);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const unsigned char* p=original.data()+size_t(y)*nBurnPitch+x*4;
        unsigned char* d=native.data()+(size_t(y)*w+x)*4;
        d[0]=p[2];d[1]=p[1];d[2]=p[0];d[3]=255;
    }
    bool ok=write(dir+"/native.rgba",native.data(),native.size());
    nStartline=0;nEndline=h;
    const int masks[]={14,2,4,8,1};
    const char* names[]={"background","scroll1","scroll2","scroll3","objects"};
    for(unsigned i=0;i<5;++i){
        std::vector<unsigned char> rgba;
        render(masks[i],rgba);
        ok=write(dir+"/"+names[i]+".rgba",rgba.data(),rgba.size())&&ok;
    }
    nBurnLayer=oldMask;nBgHi=oldBg;nStartline=oldStart;nEndline=oldEnd;LayerCont=oldControl;
    std::memcpy(pBurnDraw,original.data(),original.size());
    // Raw source state for offscreen maps and row-scroll reconstruction.
    ok=write(dir+"/video_ram.bin",CpsRam90,0x30000)&&ok;
    ok=write(dir+"/palette_native.bin",CpsPal,0xc00*sizeof(UINT32))&&ok;
    // Decoded graphics shared by every frame; export once per capture root.
    const std::string gfx=base+"/graphics.bin";
    FILE* existing=std::fopen(gfx.c_str(),"rb");
    if(existing)std::fclose(existing);
    else ok=write(gfx,CpsGfx,nCpsGfxLen)&&ok;
    FILE* meta=std::fopen((dir+"/frame.json").c_str(),"wb");
    if(!meta)ok=false;
    else{
        std::fprintf(meta,"{\n  \"driver\":\"sf2hf\",\"frame\":%d,\"width\":%d,\"height\":%d,\n  \"layer_control\":%u,\"layer_mask\":%d,\"gfx_length\":%u,\n  \"row_scroll_start\":%u,\"video_control\":%u,\"row_scroll_base\":%u,\n  \"object_base\":%u,\"scroll\":[",
            GetCurrentFrame(),w,h,reg(nCpsLcReg),oldMask,unsigned(nCpsGfxLen),reg(0x20),reg(0x22),
            (reg(8)<<8)&0xfff800u,(reg(0)<<8)&0xfff800u);
        for(unsigned i=0;i<3;++i)
            std::fprintf(meta,"%s{\"layer\":%u,\"base\":%u,\"x\":%u,\"y\":%u}",i?",":"",i+1,
                (reg(2+i*2)<<8)&0xffc000u,reg(0xc + i*4),reg(0xe + i*4));
        std::fprintf(meta,"]\n}\n");
        ok=std::fclose(meta)==0&&ok;
    }
    const char* status=ok?"COMPLETE":"INCOMPLETE";
    write(dir+"/STATUS.txt",status,std::strlen(status));
    std::fprintf(stderr,"CPS1_EXTRACT %s %s\n",status,dir.c_str());
}
}
