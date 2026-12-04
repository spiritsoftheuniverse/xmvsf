// Shared FBNeo CpsDraw observer. Only explicitly armed CPS2 donor runs.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
namespace cps2_extract {
static bool mkdir(const char* path){
#ifdef _WIN32
    return _mkdir(path)==0;
#else
    return ::mkdir(path,0755)==0;
#endif
}
struct Capture {
    FILE *frames=nullptr,*sprites=nullptr,*tiles=nullptr,*palettes=nullptr,*ram=nullptr;
    std::string dir;
    unsigned sample=0,limit=180;
    int lastFrame=-1;
    bool active=false;
    void close(const char* status){
        for(FILE* f:{frames,sprites,tiles,palettes,ram})if(f)std::fclose(f);
        frames=sprites=tiles=palettes=ram=nullptr;
        active=false;
        if(!dir.empty()){
            if(FILE* f=std::fopen((dir+"/STATUS.txt").c_str(),"wb")){
                std::fprintf(f,"%s samples=%u\n",status,sample);
                std::fclose(f);
            }
        }
    }
    bool start(const std::string& root,const char* driver){
        const std::string flag=root+"/START.flag";
        FILE* trigger=std::fopen(flag.c_str(),"rb");
        if(!trigger)return false;
        std::fclose(trigger);
        dir.clear();
        for(unsigned i=1;i<=9999;++i){
            char leaf[24];std::snprintf(leaf,sizeof(leaf),"/shot_%04u",i);
            if(mkdir((root+leaf).c_str())){dir=root+leaf;break;}
        }
        if(dir.empty()||std::remove(flag.c_str())!=0)return false;
        sample=0;lastFrame=-1;limit=180;
        if(const char* s=std::getenv("CPS2_CAPTURE_FRAMES")){
            const int n=std::atoi(s);if(n>=1&&n<=1800)limit=unsigned(n);
        }
        frames=std::fopen((dir+"/frames.tsv").c_str(),"wb");
        sprites=std::fopen((dir+"/sprites.tsv").c_str(),"wb");
        tiles=std::fopen((dir+"/tiles.bin").c_str(),"wb");
        palettes=std::fopen((dir+"/palettes.bin").c_str(),"wb");
        ram=std::fopen((dir+"/work_ram.bin").c_str(),"wb");
        if(!frames||!sprites||!tiles||!palettes||!ram){close("OPEN_FAILED");return false;}
        std::fprintf(frames,"sample\temulated_frame\tdriver\traw_ram_offset\tbytes_per_pixel\n");
        std::fprintf(sprites,"sample\tobject_index\tx\ty\ttile\tattributes\tpriority\tpalette\twidth_tiles\theight_tiles\n");
        XM47ResetCapturedTiles();
        active=true;
        std::fprintf(stderr,"CPS2 FX: capturing %s in %s (%u frames)\n",driver,dir.c_str(),limit);
        return true;
    }
};
static Capture state;
static void capture(){
    const char* root=std::getenv("CPS2_CAPTURE_DIR");
    if(!root||!*root||Cps!=2||!CpsRamFF||!CpsPal||!CpsGfx)return;
    const char* driver=BurnDrvGetTextA(DRV_NAME);
    if(!driver||(std::strcmp(driver,"mshvsf")&&std::strcmp(driver,"xmvsf")))return;
    if(!state.active&&!state.start(root,driver))return;
    const int frame=GetCurrentFrame();
    if(frame==state.lastFrame)return;
    if(state.lastFrame>=0&&frame<state.lastFrame){state.close("FRAME_RESET");return;}
    state.lastFrame=frame;
    const UINT32 id=state.sample;
    // Raw FBNeo working RAM, retain donor byte order. Pair with the
    // actual buffered sprite list, whose display is delayed one frame.
    const bool ok=std::fwrite(CpsRamFF,1,0x10000,state.ram)==0x10000&&
        std::fwrite(&id,sizeof(id),1,state.palettes)==1&&
        std::fwrite(CpsPal,sizeof(UINT32),512,state.palettes)==512;
    if(!ok){state.close("WRITE_FAILED");return;}
    XM44WriteBufferedSprites(state.sprites,int(id));
    XM47WriteSpriteTiles(state.tiles);
    std::fprintf(state.frames,"%u\t%d\t%s\t%u\t%d\n",state.sample,frame,driver,state.sample*0x10000u,nBurnBpp);
    ++state.sample;
    for(FILE* f:{state.frames,state.sprites,state.tiles,state.palettes,state.ram})
        if(std::fflush(f)!=0||std::ferror(f)){state.close("WRITE_FAILED");return;}
    if(state.sample>=state.limit)state.close("COMPLETE");
}
}
