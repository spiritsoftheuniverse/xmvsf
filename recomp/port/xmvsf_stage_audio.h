// Stage-owned music: source Ogg files, native SFX left on QSound.
#pragma once
#include "decoders.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

namespace port::xmvsf_home {
class StageAudio {
    std::unique_ptr<Decoder> intro_,loop_;
    SDL_AudioStream* stream_=nullptr;
    bool introDone_=false,started_=false;
    unsigned id_=0;
    unsigned fdChoice_=0;
    int rate_=0;
    uint64_t loopAt_=0;
    static constexpr size_t Chunk=1024;
    static std::unique_ptr<Decoder> Open(const char* name){
        if(!name)return {};
        for(const char* root:{"../audio/music/","audio/music/","../../audio/music/"}){
            const auto path=std::string(root)+name;
            std::error_code ec;
            if(!std::filesystem::is_regular_file(path,ec))continue;
            auto decoder=OpenDecoder(path);
            if(decoder&&decoder->rate>0&&decoder->rate<=192000&&decoder->channels>=1&&decoder->channels<=8)
                return decoder;
        }
        return {};
    }
    bool Format(int rate){
        if(rate==rate_)return true;
        const SDL_AudioSpec spec{SDL_AUDIO_F32,2,rate};
        if(!SDL_SetAudioStreamFormat(stream_,&spec,nullptr))return false;
        rate_=rate;return true;
    }
public:
    ~StageAudio(){Clear();}
    StageAudio()=default;
    StageAudio(const StageAudio&)=delete;
    StageAudio& operator=(const StageAudio&)=delete;
    bool Ready()const{return stream_&&loop_;}
    void Clear(){
        if(stream_){SDL_ClearAudioStream(stream_);SDL_DestroyAudioStream(stream_);}
        stream_=nullptr;intro_.reset();loop_.reset();id_=0;rate_=0;loopAt_=0;introDone_=started_=false;
    }
    bool Configure(unsigned id){
        Clear();
        const char* start=nullptr;const char* loop=nullptr;
        switch(id){
        case 2:
            if(fdChoice_++%2u){start="fd2_start.ogg";loop="fd2_loop.ogg";}
            else{start="fd1_start.ogg";loop="fd1_loop.ogg";}
            break;
        case 3:loop="guilestage.ogg";break;
        case 4:loop="sigmastage.ogg";break;
        case 5:loop="sf3akumastage.ogg";break;
        case 6:loop="ryustage.ogg";break;
        case 7:start="boomer01.ogg";loop="boomer02.ogg";break;
        case 8:loop="mvc2cavestage.ogg";break;
        case 9:loop="ehondastage.ogg";break;
        case 10:loop="blankastage.ogg";break;
        case 11:loop="kenstage.ogg";break;
        case 12:loop="chunlistage.ogg";break;
        case 13:loop="zangiefstage.ogg";break;
        case 14:loop="dhalsimstage.ogg";break;
        case 15:loop="mbisonstage.ogg";break;
        case 16:loop="sagatstage.ogg";break;
        case 17:loop="balrogstage.ogg";break;
        case 18:loop="vegastage.ogg";break;
        default:return false; // Wily retains native donor music.
        }
        loop_=Open(loop);intro_=Open(start);
        if(!loop_){Clear();return false;}
        rate_=intro_?intro_->rate:loop_->rate;
        const SDL_AudioSpec spec{SDL_AUDIO_F32,2,rate_};
        stream_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
        if(!stream_){Clear();return false;}
        id_=id;introDone_=!intro_;
        std::fprintf(stderr,"XMVSF stage music ready: %s%s%s\n",start?start:"",start?" -> ":"",loop);
        return true;
    }
    void Hold(){if(stream_)SDL_PauseAudioStreamDevice(stream_);}
    void Step(bool combat,bool scene,bool heard,bool muted){
        if(!Ready())return;
        if(!scene){
            if(started_){
                SDL_ClearAudioStream(stream_);SDL_PauseAudioStreamDevice(stream_);
                started_=false;introDone_=!intro_;
                if(intro_)intro_->Seek(0);
                loop_->Seek(0);loopAt_=0;
            }
            return;
        }
        if(!started_&&!combat)return;
        if(!heard){Hold();return;}
        if(!started_){started_=true;}
        SDL_ResumeAudioStreamDevice(stream_);
        SDL_SetAudioStreamGain(stream_,muted?0.0f:1.0f);
        std::array<float,Chunk*8> samples{};
        std::array<float,Chunk*2> stereo{};
        // A bounded queue, no whole-track decoding or startup stalls.
        for(unsigned chunk=0;chunk<8;++chunk){
            const int queued=SDL_GetAudioStreamQueued(stream_);
            if(queued<0||queued>=rate_*8/10)break;
            Decoder& d=introDone_?*loop_:*intro_;
            if(!Format(d.rate)){Clear();return;}
            const uint64_t end=introDone_&&d.loopEnd>0?uint64_t(d.loopEnd):0;
            const uint64_t start=d.loopStart>=0&&(!end||uint64_t(d.loopStart)<end)?uint64_t(d.loopStart):0;
            if(end&&loopAt_>=end){
                if(!d.Seek(start)){Clear();return;}loopAt_=start;
            }
            const size_t ask=end?size_t(std::min<uint64_t>(Chunk,end-loopAt_)):Chunk;
            const size_t n=d.Read(samples.data(),ask);
            if(!n){
                if(!introDone_){introDone_=true;loopAt_=0;continue;}
                if(loopAt_==start||!d.Seek(start)){Clear();return;}
                loopAt_=start;continue;
            }
            if(introDone_)loopAt_+=n;
            for(size_t i=0;i<n;++i){
                stereo[2*i]=samples[i*size_t(d.channels)];
                stereo[2*i+1]=samples[i*size_t(d.channels)+(d.channels>1?1u:0u)];
            }
            if(!SDL_PutAudioStreamData(stream_,stereo.data(),int(n*2*sizeof(float)))){Clear();return;}
        }
    }
};
}
