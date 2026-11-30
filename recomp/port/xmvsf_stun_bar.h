// XMVSF II: read-only SDL3 bridge to the original SDL2 stun artwork and painter.
// Evidence: Europe 961004 catalog 2026-11-28, table 08BC6C, init 010070/010232.
// The old FBNeo byte offsets were word-swapped; recomp RAM is in guest order.
#pragma once
#include "../../dev/stable/buildtree/src/burn/drv/capcom/xmvsf_stage87_33_dizzy_hud.h"
#include "../../dev/stable/buildtree/src/burn/drv/capcom/xmvsf_stage87_392_hud_shock.h"
#include "../video/xmvsf_stun_depth.h"
#include <array>
#include <cstdint>
#include <vector>

namespace port::xmvsf_stun {
constexpr std::size_t kTable = 0x08BC6C;
constexpr unsigned kWidth = 384, kHeight = 224;
constexpr std::size_t kPixels = kWidth * kHeight;
constexpr unsigned kBase = 0x4000, kStride = 0x400;
constexpr unsigned kCharacter = 0x52, kResistance = 0xB9, kDizzy = 0x135;
constexpr unsigned kFirstRow = 43, kLastRow = 50;

struct Capacity {
    std::array<unsigned,19> values{};
    bool Load(const std::vector<uint8_t>& program) {
        values = {};
        if (program.size() < kTable + values.size()*2) return false;
        std::array<unsigned,19> verified{};
        for (std::size_t i=0;i<verified.size();++i) {
            const unsigned word = unsigned(program[kTable+i*2])*256u + program[kTable+i*2+1];
            const unsigned expected = i<18 ? XM8733::capacity[i] : 60u;
            if (word != expected) return false;
            verified[i] = word;
        }
        values = verified;
        return true;
    }
    unsigned Get(unsigned id) const {
        return (id&1u) || id>0x24u ? 0u : values[id/2u];
    }
};

struct Tracker {
    bool valid=false, hit=false, flash=false;
    unsigned id=0, resistance=0, dizzy=0, hitAmount=0;
    std::uint64_t frame=0, hitFrame=0, flashFrame=0;
    XM8733::Reading reading{};
    void Reset() { *this = {}; }
    XM8733::Reading Sample(unsigned newId, unsigned remaining, unsigned state,
                           unsigned max, std::uint64_t now) {
        if (!max || remaining>max) { Reset(); return {}; }
        if (valid && now==frame && newId==id) return reading;
        const bool consecutive = valid && newId==id && now>frame && now-frame==1;
        if (!consecutive) {
            hit=false; flash=false; hitAmount=0;
        } else {
            if (remaining<resistance) {
                hitAmount=resistance-remaining;
                hitFrame=now; hit=true;
            }
            // The actual native dizzy flag is set by 012B7A. Do not invent
            // overkill on a hit whose resistance has already been reset.
            if (state==0xFFu && dizzy!=0xFFu) {
                flash=true; flashFrame=now; hit=false;
            }
        }
        if (hit && now-hitFrame>=45u) hit=false;
        if (flash && now-flashFrame>=60u) flash=false;
        valid=true; id=newId; resistance=remaining; dizzy=state; frame=now;
        reading.total=int(max);
        reading.used=int(max-remaining);
        reading.hitStun=hit && !flash ? int(hitAmount) : 0;
        reading.flash=flash;
        return reading;
    }
};

class Meter {
    Capacity capacity_;
    std::array<Tracker,2> tracks_{};
    std::array<XM8733::Reading,2> readings_{};
    XM8733::BarArt art_{};
    std::vector<uint32_t> overlay_;
    bool ready_=false, active_=false, intro_=false, trace_=false;
    std::uint64_t frame_=0;
public:
    bool Configure(const std::vector<uint8_t>& program, const XM8733::BarArt& art,
                   bool enabled, bool trace=false) {
        Reset(); art_=art; trace_=trace;
        ready_=enabled && art_.valid() && capacity_.Load(program);
        if (ready_) overlay_.assign(kPixels,0u);
        else overlay_.clear();
        if (enabled) std::fprintf(stderr,
            "XMVSF STUN_BAR %s Europe961004 table=08BC6C art=%dx%d\n",
            ready_?"READY":"DISABLED (ROM signature or artwork mismatch)",art.width,art.height);
        return ready_;
    }
    void Reset() {
        for (auto& t:tracks_) t.Reset();
        readings_={}; active_=false; intro_=false; frame_=0;
    }
    bool Active() const { return active_; }
    const XM8733::Reading& Reading(unsigned side) const { return readings_[side]; }
    void Observe(const std::vector<uint8_t>& ram, std::uint64_t frame, bool allow) {
        if (!ready_ || !allow || ram.size()<=0x5105u ||
            ram[0x5104]!=0 || ram[0x5105]!=8 ||
            (ram[0x5000]!=6 && ram[0x5000]!=8)) { Reset(); return; }
        if (active_ && frame<frame_) Reset();
        active_=true; frame_=frame; intro_=ram[0x5000]==6;
        for (unsigned side=0;side<2;++side) {
            auto& t=tracks_[side];
            if (intro_) {
                t.Reset(); readings_[side]={}; readings_[side].total=1;
                continue;
            }
            const unsigned base=kBase+side*kStride;
            const unsigned id=unsigned(ram[base+kCharacter])*256u+ram[base+kCharacter+1];
            const unsigned remaining=ram[base+kResistance], dizzy=ram[base+kDizzy];
            const bool changed=!t.valid || t.id!=id || t.resistance!=remaining || t.dizzy!=dizzy;
            readings_[side]=t.Sample(id,remaining,dizzy,capacity_.Get(id),frame);
            if (trace_ && changed) std::fprintf(stderr,
                "XMVSF STUN_SAMPLE f=%llu P%u id=%02X resistance=%u capacity=%d dizzy=%02X hit=%d flash=%d\n",
                static_cast<unsigned long long>(frame),side+1,id,remaining,
                readings_[side].total,dizzy,readings_[side].hitStun,int(readings_[side].flash));
        }
    }
    // Draw on the presentation copy only. Do not change machine.Picture(),
    // guest RAM, replay hashes, or the renderer's native pixel ownership.
    bool Paint(uint32_t* dst, std::size_t count, unsigned width, unsigned height,
               unsigned shockStep, const uint8_t* occlusion=nullptr) {
        if (!active_ || !dst || width!=kWidth || height!=kHeight ||
            count<kPixels || shockStep==0) return false;
        std::fill(overlay_.begin()+kFirstRow*kWidth,
                  overlay_.begin()+(kLastRow+1)*kWidth,0u);
        for (unsigned side=0;side<2;++side) {
            auto display=readings_[side];
            display.hitStun=0; // keep diagnostic readings, never paint hit-stun damage
            XM8733::DrawOne(reinterpret_cast<unsigned char*>(overlay_.data()),
                kWidth*4,side,display,false,static_cast<unsigned>(frame_),&art_,intro_);
        }
        for (unsigned y=kFirstRow;y<=kLastRow;++y) for (unsigned x=0;x<kWidth;++x) {
            const auto n=y*kWidth+x;
            uint32_t pixel=overlay_[n];
            const unsigned alpha=pixel>>24;
            if (!alpha || !XM87392::visible(x,y,shockStep)) continue;
            if (occlusion && occlusion[(y-kFirstRow)*kWidth+x]) continue;
            if (shockStep<XM87392::RevealFrames) {
                // Legacy shock takes RRGGBB, while recomp stores BBGGRR.
                const uint32_t rgb=((pixel&255u)<<16)|(pixel&0xFF00u)|((pixel>>16)&255u);
                const uint32_t tint=XM87392::shineRGB(rgb,x,y,shockStep);
                pixel=(pixel&0xFF000000u)|((tint&255u)<<16)|(tint&0xFF00u)|((tint>>16)&255u);
            }
            if (alpha==255) dst[n]=pixel;
            else {
                uint32_t blended=0xFF000000u;
                for (unsigned shift=0;shift<24;shift+=8) {
                    const unsigned s=(pixel>>shift)&255u, d=(dst[n]>>shift)&255u;
                    blended|=((s*alpha+d*(255u-alpha)+127u)/255u)<<shift;
                }
                dst[n]=blended;
            }
        }
        return true;
    }
};
} // namespace port::xmvsf_stun
