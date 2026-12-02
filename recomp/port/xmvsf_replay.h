// F9 diagnostic replay: independent compressed records, bounded disk use,
// no GPU readbacks, no ROM writes and no dependency on a live emulator.
#pragma once
#include "../machine/machine.h"
#include "../runtime/game.h"
#include <zlib.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>
namespace cps2recomp::xmvsf_replay {
enum Kind : unsigned { NativeState=1, ShownPicture=2, NativePicture=3, Sound=4, ChipWrites=5, SubmittedPCM=6, VoiceState=7 };
class Recorder {
    FILE* file_=nullptr;
    std::filesystem::path path_;
    std::vector<uint8_t> raw_,compressed_,chip_,delta_;
    struct History {std::vector<uint8_t> bytes;unsigned sinceKey=0,w=0,h=0;};
    History history_[4];
    uint64_t chipFrame_=0;
    void FlushChip(){if(!chip_.empty()){Write(ChipWrites,chipFrame_,0,0,chip_.data(),chip_.size());chip_.clear();}}
    uint64_t bytes_=0,frames_=0;
    uint64_t lastState_=~uint64_t(0),lastShown_=~uint64_t(0),lastNative_=~uint64_t(0);
    bool manualStop_=false;
    static constexpr uint64_t MaxBytes=128ull*1024*1024,MaxFrames=3600;
    static void Put(uint8_t* out,uint32_t n){for(unsigned i=0;i<4;++i)out[i]=uint8_t(n>>(8*i));}
    static void Push(std::vector<uint8_t>& out,uint32_t n){
        uint8_t b[4];Put(b,n);out.insert(out.end(),b,b+4);
    }
    bool Write(unsigned kind,uint64_t frame,unsigned w,unsigned h,const void* ptr,size_t size){
        if(!file_||!ptr||!size||size>4u*1024u*1024u)return false;
        const auto* original=static_cast<const uint8_t*>(ptr);
        const uint8_t* payload=original;
        History* hist=kind>=NativeState&&kind<=NativePicture?&history_[kind]:nullptr;
        const bool delta=hist&&hist->bytes.size()==size&&hist->w==w&&hist->h==h&&hist->sinceKey<59u;
        if(delta){delta_.resize(size);for(size_t i=0;i<size;++i)delta_[i]=original[i]^hist->bytes[i];payload=delta_.data();}
        uLongf count=compressBound(static_cast<uLong>(size));
        compressed_.resize(count);
        if(compress2(compressed_.data(),&count,static_cast<const Bytef*>(payload),
                     static_cast<uLong>(size),Z_BEST_SPEED)!=Z_OK){Stop("compression failure");return false;}
        if(!manualStop_&&bytes_+32+count>MaxBytes){Stop("disk limit");return false;}
        uint8_t header[32]{};
        Put(header,kind|(delta?0x80000000u:0u));Put(header+4,uint32_t(frame));Put(header+8,uint32_t(frame>>32));
        Put(header+12,w);Put(header+16,h);Put(header+20,uint32_t(size));Put(header+24,uint32_t(count));
        Put(header+28,uint32_t(crc32(0,static_cast<const Bytef*>(ptr),static_cast<uInt>(size))));
        if(std::fwrite(header,1,sizeof(header),file_)!=sizeof(header)||
           std::fwrite(compressed_.data(),1,count,file_)!=count){Stop("write failure");return false;}
        bytes_+=32+count;
        if(hist){hist->bytes.assign(original,original+size);hist->w=w;hist->h=h;hist->sinceKey=delta?hist->sinceKey+1:0;}
        return true;
    }
public:
    ~Recorder(){Stop("shutdown");}
    bool Active()const{return file_!=nullptr;}
    uint64_t Frames()const{return frames_;}
    bool Start(const std::string& root,bool manualStop=false){
        Stop("restart");
        manualStop_=manualStop;
        std::error_code ec;
        path_=std::filesystem::path(root)/"replay"/"latest.xmr";
        std::filesystem::create_directories(path_.parent_path(),ec);
        if(ec)return false;
        file_=std::fopen(path_.string().c_str(),"wb");
        if(!file_)return false;
        if(std::fwrite("XMREPLAY",1,8,file_)!=8){Stop("header failure");return false;}
        chip_.clear();chipFrame_=0;
        for(auto& hist:history_){hist.bytes.clear();hist.sinceKey=0;hist.w=hist.h=0;}
        bytes_=8;frames_=0;lastState_=lastShown_=lastNative_=~uint64_t(0);
        std::fprintf(stderr,"XMVSF F9 REPLAY START %s\n",path_.string().c_str());
        return true;
    }
    void Stop(const char* reason){
        if(!file_)return;
        // Normal frame flushes happen in State(); avoid recursive Stop on an I/O failure.
        chip_.clear();
        std::fclose(file_);file_=nullptr;
        std::fprintf(stderr,"XMVSF F9 REPLAY STOP %s frames=%llu bytes=%llu path=%s\n",reason,
            static_cast<unsigned long long>(frames_),static_cast<unsigned long long>(bytes_),path_.string().c_str());
    }
    // Frame ID is Machine::frame AFTER RunFrame, matching the frontend.
    // The full CPU working RAM and both object banks are recorded verbatim.
    void State(const Machine& m){
        if(!Active()||RunningAhead()||m.frame==lastState_)return;
        if(!manualStop_&&frames_>=MaxFrames){Stop("frame limit");return;}
        if(lastState_!=~uint64_t(0)&&m.frame<lastState_){Stop("native clock reset");return;}
        if(m.ram.size()<0x10000u||m.objectRam.size()<0x4000u)return;
        FlushChip();
        if(!Active())return;
        uint16_t voices[16][9]{};m.qsound.VoiceSnapshot(voices);
        Write(VoiceState,m.frame,16,9,voices,sizeof(voices));
        raw_.clear();raw_.reserve(0x48080u);
        for(unsigned i=0;i<8;++i)Push(raw_,m.cpu.d[i]);
        for(unsigned i=0;i<8;++i)Push(raw_,m.cpu.a[i]);
        Push(raw_,m.cpu.pc);Push(raw_,uint32_t(m.cpu.cycles));Push(raw_,uint32_t(m.cpu.cycles>>32));
        Push(raw_,m.players[0]);Push(raw_,m.players[1]);
        raw_.insert(raw_.end(),m.ram.begin(),m.ram.begin()+0x10000);
        raw_.insert(raw_.end(),m.objectRam.begin(),m.objectRam.begin()+0x4000);
        raw_.insert(raw_.end(),m.soundRam,m.soundRam+0x1000);
        for(auto n:m.cpsA)Push(raw_,n);
        for(auto n:m.cpsB)Push(raw_,n);
        for(auto n:m.objectRegs)Push(raw_,n);
        Push(raw_,unsigned(m.cpu.flagC)|(unsigned(m.cpu.flagV)<<1)|(unsigned(m.cpu.flagZ)<<2)|(unsigned(m.cpu.flagN)<<3)|(unsigned(m.cpu.flagX)<<4));
        raw_.insert(raw_.end(),m.soundRam2,m.soundRam2+0x1000);
        Push(raw_,static_cast<uint32_t>(m.videoRam.size()));
        raw_.insert(raw_.end(),m.videoRam.begin(),m.videoRam.end());
        Push(raw_,static_cast<uint32_t>(m.extraRam.size()));
        raw_.insert(raw_.end(),m.extraRam.begin(),m.extraRam.end());
        if(Write(NativeState,m.frame,0,0,raw_.data(),raw_.size())){
            lastState_=m.frame;++frames_;
            if(frames_%60u==0)std::fflush(file_);
        }
    }
    void Picture(uint64_t frame,unsigned kind,const uint32_t* pixels,int w,int h){
        if(!Active()||!pixels||w<=0||h<=0||w>1920||h>1080||
           (kind!=ShownPicture&&kind!=NativePicture))return;
        auto& last=kind==ShownPicture?lastShown_:lastNative_;
        if(last==frame)return;
        if(Write(kind,frame,unsigned(w),unsigned(h),pixels,size_t(w)*h*4u))last=frame;
    }
    void Chip(uint64_t frame,uint64_t cycle,uint8_t reg,uint16_t original,uint16_t effective){
        if(!Active()||RunningAhead())return;
        if(!chip_.empty()&&chipFrame_!=frame)FlushChip();
        if(!Active())return;
        chipFrame_=frame;
        if(chip_.size()>=65536u)FlushChip();
        if(!Active())return;
        Push(chip_,uint32_t(cycle));Push(chip_,uint32_t(cycle>>32));
        Push(chip_,reg);Push(chip_,unsigned(original)|(unsigned(effective)<<16));
    }
    void PCM(uint64_t frame,const int16_t* samples,size_t count,unsigned rate,unsigned flags){
        if(!Active()||!samples||!count)return;
        Write(SubmittedPCM,frame,rate,flags,samples,count*sizeof(int16_t));
    }
    void Audio(uint64_t frame,const char* tag,const uint8_t* bytes,unsigned offset,bool allowed){
        if(!Active()||!bytes||RunningAhead())return;
        uint8_t data[64]{};
        Put(data,offset);Put(data+4,unsigned(allowed));
        std::memcpy(data+8,bytes,16);
        std::snprintf(reinterpret_cast<char*>(data+24),40,"%s",tag);
        // Callers supply the completed-frame ID explicitly.
        Write(Sound,frame,0,0,data,sizeof(data));
    }
};
inline Recorder& Current(){static Recorder recorder;return recorder;}
}
