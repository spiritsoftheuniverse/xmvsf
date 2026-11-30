// Read-only CPS2 HUD occlusion. Legacy 87.46 draws the stun meter before
// priority 5/6/7 objects. Source: xmvsf_stage87_46_hud_layers.h.
// Not serialized; no new game pixels or OAM are written.
#pragma once
#include <cstdint>
namespace cps2recomp::stun_depth {
inline constexpr unsigned Width=384, First=43, Last=50, Threshold=5;
inline constexpr unsigned Size=Width*(Last-First+1);
// Full authored HUD depth capture. Keep the standalone meter's strip API.
inline constexpr unsigned CaptureFirst=0, CaptureLast=59;
inline constexpr unsigned CaptureSize=Width*(CaptureLast-CaptureFirst+1);
// Legacy standalone meter: original priority-5..7 rule.
// Authored replacement HUD: preserve every visible native OBJ pixel.
// CPS2 priority describes scroll interaction, not fighter identity.
inline constexpr bool Object(unsigned priority,bool authoredHud=false) {
    return authoredHud || priority>=Threshold;
}
static_assert(!Object(0) && !Object(4) && Object(5) && Object(7));
static_assert(Object(0,true) && Object(4,true) && Object(7,true));
// Scroll coverage alone never occludes the HUD.
}
