// Original FBNeo XMFDBIN1/2 background and FX packs, adapted to CPU
// composition. Keep only the latest decoded frame per lane. No per-frame
// file IO on the emulation thread and no whole-clip RGBA preloading.
#pragma once
#include "xmvsf_home.h"
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace port::xmvsf_home {
class FdVideo {
    static constexpr unsigned W=384,H=224;
    struct Entry { uint64_t offset=0;unsigned bytes=0; };
    struct Pack {
        std::string path;unsigned width=0,height=0,count=0;bool compressed=false;
        std::vector<Entry> index;
    };
    struct Key {
        int clip=-1;unsigned frame=0;
        bool operator==(const Key& k)const{return clip==k.clip&&frame==k.frame;}
    };
    struct Lane { Key want,shown;std::shared_ptr<const Image> image; };
    std::array<Pack,7> packs_{};
    std::array<Lane,2> lanes_{};
    std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    bool stop_=false;
    static unsigned Le32(const uint8_t* p){
        return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);
    }
    static uint64_t Le64(const uint8_t* p){return uint64_t(Le32(p))|(uint64_t(Le32(p+4))<<32);}
    static Pack ReadPack(const char* name,unsigned expected=0){
        Pack p;const auto path=FindAsset((std::string("video/")+name+".fdb").c_str());
        if(path.empty())return {};
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        const auto end=in.tellg();if(end<32)return {};
        const uint64_t size=uint64_t(end);in.seekg(0);
        uint8_t h[32]{};if(!in.read(reinterpret_cast<char*>(h),32))return {};
        const bool v1=!std::memcmp(h,"XMFDBIN1",8)&&Le32(h+20)==1;
        const bool v2=!std::memcmp(h,"XMFDBIN2",8)&&Le32(h+20)==2;
        p.width=Le32(h+8);p.height=Le32(h+12);p.count=Le32(h+16);
        const uint64_t stride=uint64_t(p.width)*p.height*4u;
        if((!v1&&!v2)||!p.width||!p.height||!p.count||
            p.width>8192||p.height>8192||p.count>4096||stride>67108864u||
            Le32(h+24)!=p.width*4u||Le32(h+28)||(expected&&p.count!=expected))return {};
        p.compressed=v2;p.path=path;
        if(v1){if(size!=32+stride*p.count)return {};}
        else{
            uint64_t previous=32+uint64_t(p.count)*16u;if(previous>size)return {};
            p.index.reserve(p.count);
            for(unsigned i=0;i<p.count;++i){
                uint8_t e[16]{};if(!in.read(reinterpret_cast<char*>(e),16))return {};
                const uint64_t off=Le64(e);const unsigned bytes=Le32(e+8);
                if(off<previous||off>size||bytes<8||bytes>67108864u||
                   uint64_t(bytes)>size-off||Le32(e+12))return {};
                p.index.push_back({off,bytes});previous=off+bytes;
            }
        }
        return p;
    }
    static std::shared_ptr<const Image> Decode(const Pack& p,unsigned n,bool fx){
        if(n>=p.count)return {};
        const uint64_t stride=uint64_t(p.width)*p.height*4u;
        const Entry e=p.compressed?p.index[n]:Entry{32+stride*n,unsigned(stride)};
        std::ifstream in(p.path,std::ios::binary);in.seekg(std::streamoff(e.offset));
        std::vector<uint8_t> bytes(e.bytes);
        if(!in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))return {};
        Image src;
        if(p.compressed){
            int w=0,h=0,c=0;
            if(!stbi_info_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c)||
                w!=int(p.width)||h!=int(p.height))return {};
            auto* raw=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4);
            if(!raw)return {};
            if(w==int(p.width)&&h==int(p.height))src=FromRGBA(raw,w,h);
            stbi_image_free(raw);
        }else{
            // XMFDBIN1 is the old BGRA32 frame stream.
            src.width=int(p.width);src.height=int(p.height);src.pixels.resize(size_t(p.width)*p.height);
            for(size_t i=0;i<src.pixels.size();++i){
                const auto* b=bytes.data()+4*i;
                src.pixels[i]=unsigned(b[2])|(unsigned(b[1])<<8)|(unsigned(b[0])<<16)|(unsigned(b[3])<<24);
            }
        }
        if(!src.Valid())return {};
        auto out=std::make_shared<Image>();out->width=W;out->height=H;out->pixels.resize(W*H);
        Rect crop{0,0,src.width,src.height};
        if(fx){
            if(int64_t(src.width)*H>int64_t(src.height)*W){crop.w=std::max(1,int(int64_t(src.height)*W/H));crop.x=(src.width-crop.w)/2;}
            else{crop.h=std::max(1,int(int64_t(src.width)*H/W));crop.y=(src.height-crop.h)/2;}
        }
        // Preserve alpha for the FX path, and downsample once in the worker.
        for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
            uint32_t c=src.pixels[size_t(crop.y+int(y*uint64_t(crop.h)/H))*src.width+crop.x+int(x*uint64_t(crop.w)/W)];
            if(fx){
                const unsigned peak=std::max({c&255u,(c>>8)&255u,(c>>16)&255u});
                const unsigned alpha=peak<=12?0:std::min(255u,(peak-12)*255u/28u)*(c>>24)/255u;
                c=(c&0xffffffu)|(alpha<<24);
            }
            out->pixels[size_t(y)*W+x]=c;
        }
        return out;
    }
    void Worker(){
        std::array<Key,2> attempted{};
        for(;;){
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock,[&]{
                return stop_||!(lanes_[0].want==attempted[0])||!(lanes_[1].want==attempted[1]);
            });
            if(stop_)return;
            // Alternate priority when both video lanes need a frame.
            static thread_local unsigned next=0;
            unsigned lane=next;
            if(lanes_[lane].want==attempted[lane])lane^=1;
            next=lane^1;
            const Key key=lanes_[lane].want;attempted[lane]=key;lock.unlock();
            if(key.clip<0)continue;
            std::shared_ptr<const Image> decoded;
            try{decoded=Decode(packs_[size_t(key.clip)],key.frame,lane==1);}catch(...){}
            lock.lock();
            if(stop_)return;
            if(decoded&&lanes_[lane].want.clip==key.clip){
                lanes_[lane].image=std::move(decoded);lanes_[lane].shown=key;
            }
        }
    }
    struct Sample { Key key;unsigned alpha=0; };
    Sample Main(uint64_t t)const{
        if(t<600)return {{0,0},0};t-=600;
        constexpr unsigned counts[]{193,200,396};
        const uint64_t cycle=4u*(193u+200u+396u)+3u*300u;t%=cycle;
        for(unsigned i=0;i<3;++i){
            const unsigned duration=counts[i]*4u;
            if(t<duration)return {{int(i),unsigned(t/4)},unsigned(std::min<uint64_t>({60,t,duration-t})*255/60)};
            t-=duration;
            if(t<300)return {{int((i+1)%3),0},0};
            t-=300;
        }
        return {};
    }
    Sample Fx(uint64_t t)const{
        if(t<900)return {{3,0},0};t-=900;
        uint64_t cycle=0;for(unsigned i=3;i<7;++i)cycle+=uint64_t(packs_[i].count)*4+24;
        if(!cycle)return {};t%=cycle;
        for(unsigned i=3;i<7;++i){
            const uint64_t duration=uint64_t(packs_[i].count)*4;
            if(t<duration)return {{int(i),unsigned(t/4)},unsigned(std::min<uint64_t>({30,t,duration-t})*255/30)};
            t-=duration;
            if(t<24)return {{int(i==6?3:i+1),0},0};
            t-=24;
        }
        return {};
    }
    void Composite(unsigned lane,const Sample& sample,std::vector<uint32_t>& dst){
        if(!worker_.joinable())return;
        std::shared_ptr<const Image> frame;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto& l=lanes_[lane];
            if(!(l.want==sample.key)){l.want=sample.key;wake_.notify_one();}
            if(l.shown.clip==sample.key.clip&&l.shown.frame<=sample.key.frame)frame=l.image;
        }
        if(!frame||!sample.alpha)return;
        for(size_t i=0;i<W*H;++i){
            const unsigned c=frame->pixels[i];
            if(!lane){Blend(dst[i],c,int(sample.alpha));continue;}
            // Original black-keyed additive FX cannot darken the backdrop.
            const unsigned a=(c>>24)*sample.alpha/255u;
            uint32_t out=0xff000000u;
            for(unsigned shift:{0u,8u,16u})
                out|=std::min(255u,((dst[i]>>shift)&255u)+((c>>shift)&255u)*a/255u)<<shift;
            dst[i]=out;
        }
    }
public:
    ~FdVideo(){Clear();}
    void Clear(){
        {std::lock_guard<std::mutex> lock(mutex_);stop_=true;wake_.notify_all();}
        if(worker_.joinable())worker_.join();
        lanes_={};packs_={};stop_=false;
    }
    void Start(){
        Clear();constexpr const char* names[]{"fd01","fd02","fd03","fdfx01","fdfx02","fdfx03","fdfx04"};
        constexpr unsigned counts[]{193,200,396,0,0,0,0};
        bool any=false;
        for(unsigned i=0;i<7;++i){packs_[i]=ReadPack(names[i],counts[i]);any|=packs_[i].count!=0;}
        if(any){
            try{worker_=std::thread([this]{Worker();});}
            catch(...){std::fprintf(stderr,"XMVSF FD video worker unavailable; static background retained\n");}
        }
    }
    void Paint(uint64_t elapsed,std::vector<uint32_t>& dst){
        Composite(0,Main(elapsed),dst);
        Composite(1,Fx(elapsed),dst);
    }
};
}
