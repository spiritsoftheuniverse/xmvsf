// Shared FBNeo observer: F9 starts/stops unlimited native CPS2 evidence.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "zlib.h"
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
static bool eligible(){
    const char* root=std::getenv("CPS2_CAPTURE_DIR");
    const char* driver=BurnDrvGetTextA(DRV_NAME);
    return root&&*root&&Cps==2&&driver&&
        (!std::strcmp(driver,"mshvsf")||!std::strcmp(driver,"xmvsf"));
}
struct Capture {
    FILE *frames=nullptr,*sprites=nullptr,*tiles=nullptr,*palettes=nullptr;
    gzFile raw=nullptr;
    std::string dir;
    unsigned long long sample=0;
    int lastFrame=-1;
    bool active=false;
    // Compress one independent stream of XOR-delta snapshots. No images,
    // PNG encoding, extra rendering passes or repeated graphics-ROM dump.
    static constexpr unsigned StateBytes=0x10000+0x10000+0x30000+0x100+0x10+0x100+0x10+0x2000+19;
    std::vector<unsigned char> prev,delta;
    void status(const char* msg){
        if(dir.empty())return;
        if(FILE* f=std::fopen((dir+"/STATUS.txt").c_str(),"wb")){
            std::fprintf(f,"%s samples=%llu\n",msg,sample);std::fclose(f);
        }
    }
    void close(const char* msg){
        bool ok=true;
        if(raw&&gzclose(raw)!=Z_OK)ok=false;
        raw=nullptr;
        for(FILE* f:{frames,sprites,tiles,palettes})
            if(f&&std::fclose(f)!=0)ok=false;
        frames=sprites=tiles=palettes=nullptr;
        active=false;
        status(ok?msg:"WRITE_FAILED");
        std::fprintf(stderr,"CPS2 FX: %s samples=%llu %s\n",ok?msg:"WRITE_FAILED",sample,dir.c_str());
        prev.clear();delta.clear();
    }
    bool start(){
        const std::string root(std::getenv("CPS2_CAPTURE_DIR"));
        dir.clear();
        for(unsigned i=1;i<=9999;++i){
            char leaf[24];std::snprintf(leaf,sizeof(leaf),"/shot_%04u",i);
            if(mkdir((root+leaf).c_str())){dir=root+leaf;break;}
        }
        if(dir.empty()){std::fprintf(stderr,"CPS2 FX: cannot allocate capture directory\n");return false;}
        sample=0;lastFrame=-1;
        frames=std::fopen((dir+"/frames.tsv").c_str(),"wb");
        sprites=std::fopen((dir+"/sprites.tsv").c_str(),"wb");
        tiles=std::fopen((dir+"/tiles.bin").c_str(),"wb");
        palettes=std::fopen((dir+"/palettes.bin").c_str(),"wb");
        raw=gzopen((dir+"/native_state.gz").c_str(),"wb1");
        if(!frames||!sprites||!tiles||!palettes||!raw){close("OPEN_FAILED");return false;}
        prev.assign(StateBytes,0);delta.resize(StateBytes);
        std::fprintf(frames,"sample\temulated_frame\tdriver\tdrawn\tbytes_per_pixel\tobject_bank\n");
        std::fprintf(sprites,"sample\tobject_index\tx\ty\ttile\tattributes\tpriority\tpalette\twidth_tiles\theight_tiles\n");
        XM47ResetCapturedTiles();
        active=true;status("RECORDING");
        std::fprintf(stderr,"CPS2 FX: RECORDING (F9 to stop) %s\n",dir.c_str());
        return true;
    }
    bool snapshot(){
        unsigned offset=0;
        const auto append=[&](const void* p,unsigned len){
            const auto* bytes=static_cast<const unsigned char*>(p);
            for(unsigned i=0;i<len;++i){const auto v=bytes[i];delta[offset+i]=v^prev[offset+i];prev[offset+i]=v;}
            offset+=len;
        };
        append(CpsRamFF,0x10000);
        append(CpsRam708,0x10000);
        append(CpsRam90,0x30000);
        append(CpsReg,0x100);append(CpsFrg,0x10);
        append(CpsSaveReg[0],0x100);append(CpsSaveFrg[0],0x10);
        append(CpsSavePal,0x2000);
        const unsigned char inputs[]={
#define INP(nnn) Inp##nnn,
            CPSINPSET
#undef INP
        };
        static_assert(sizeof(inputs)==19,"CPS input layout changed");
        append(inputs,sizeof(inputs));
        return offset==StateBytes&&gzwrite(raw,delta.data(),StateBytes)==int(StateBytes);
    }
};
static Capture state;
static bool toggle(){
    if(!eligible())return false;
    if(state.active)state.close("COMPLETE");else state.start();
    return true;
}
static void stop(){if(state.active)state.close("COMPLETE");}
static void capture(bool drawn){
    if(!state.active||!eligible()||bBurnRunAheadFrame)return;
    if(!CpsRamFF||!CpsRam708||!CpsRam90||!CpsReg||!CpsFrg||
       !CpsSaveReg[0]||!CpsSaveFrg[0]||!CpsSavePal||!CpsPal||!CpsGfx){
        state.close("SOURCE_UNAVAILABLE");return;
    }
    const int frame=GetCurrentFrame();
    if(frame==state.lastFrame)return;
    if(state.lastFrame>=0&&frame<state.lastFrame){state.close("FRAME_RESET");return;}
    state.lastFrame=frame;
    // Legacy palette stream has uint32 sample IDs. Explicitly stop at
    // its representational limit rather than overflow (over two years).
    if(state.sample>=0x7fffffffull){state.close("SAMPLE_ID_LIMIT");return;}
    const UINT32 id=UINT32(state.sample);
    if(!state.snapshot()||std::fwrite(&id,sizeof(id),1,state.palettes)!=1||
       std::fwrite(CpsPal,sizeof(UINT32),512,state.palettes)!=512){
        state.close("WRITE_FAILED");return;
    }
    XM44WriteBufferedSprites(state.sprites,int(id));
    XM47WriteSpriteTiles(state.tiles);
    std::fprintf(state.frames,"%u\t%d\t%s\t%d\t%d\t%d\n",id,frame,BurnDrvGetTextA(DRV_NAME),
        drawn?1:0,nBurnBpp,nCpsObjectBank);
    ++state.sample;
    for(FILE* f:{state.frames,state.sprites,state.tiles,state.palettes})
        if(std::ferror(f)){state.close("WRITE_FAILED");return;}
    // Periodic flush, not disk synchronization on every frame.
    if(state.sample%120u==0){
        for(FILE* f:{state.frames,state.sprites,state.tiles,state.palettes})
            if(std::fflush(f)!=0){state.close("WRITE_FAILED");return;}
        if(gzflush(state.raw,Z_SYNC_FLUSH)!=Z_OK){state.close("WRITE_FAILED");return;}
        state.status("RECORDING");
    }
}
}
