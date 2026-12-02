// Read-only CPS2 HUD occlusion. Legacy 87.46 draws the stun meter before
// priority 5/6/7 objects. Source: xmvsf_stage87_46_hud_layers.h.
// Not serialized; no new game pixels or OAM are written.
#pragma once
#include <cstdint>
#include "../../dev/stable/buildtree/src/burn/drv/capcom/xmvsf_stage86_54_object_filter.h"
namespace cps2recomp::stun_depth {
inline constexpr unsigned Width=384, First=43, Last=50, Threshold=5;
inline constexpr unsigned Size=Width*(Last-First+1);
// Full authored HUD depth capture. Keep the standalone meter's strip API.
inline constexpr unsigned CaptureFirst=0, CaptureTopLast=59, CaptureBottomFirst=180, CaptureLast=223;
inline constexpr unsigned CaptureSize=Width*(CaptureLast-CaptureFirst+1);
// Original stage ownership: recomp/games/xmvsf/src/xmvsf.h documents
// sets 0C..17 as fighter palettes and 1A..1E as stage-owned palettes.
// Reuse the recorded scenery families and explicit wall identity as
// well: scenery can occupy the highest CPS2 priority.
inline bool Scenery(unsigned priority,unsigned tile,unsigned palette,bool wall) {
    return wall || (palette>=0x1au && palette<=0x1eu) ||
        xm8654KnownNativeScenery(priority,tile,palette);
}
inline constexpr bool Object(unsigned priority) {return priority>=Threshold;}
inline constexpr bool ActorObject(unsigned priority,unsigned palette,bool scenery) {
    if(scenery)return false;
    // The authored HUD is behind visible combat/effect objects, regardless
    // of their priority against scroll. Stage-owned objects were excluded
    // above. Palette 09..0B and 18..19 may contain low-priority effects.
    (void)priority;(void)palette;
    return true;
}
static_assert(!Object(0) && !Object(4) && Object(5) && Object(7));
static_assert(ActorObject(0,0x0c,false) && ActorObject(7,0x18,false));
static_assert(!ActorObject(7,0x1a,true) && !ActorObject(7,0x18,true));
// Scroll coverage alone never occludes the HUD.
}
