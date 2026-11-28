# Stun bar priority correction

The original SDL2 rule in xmvsf_stage87_46_hud_layers.h placed the meter
before priority 5/6/7 sprites. 87.122 kept it above scenery. The first
SDL3 depth patch mistakenly initialized the stencil from scroll masks[5],
which could cover the entire HUD (reported in the mall). It also only
captured the board rasterizer, leaving native-record rendering fully
occluded. Both are corrected: scroll-only pixels start clear; only actual
winning opaque object pens at levels 5..7 can block the bar. The exact
same capture is wired to both primary CPU rasterizers; the panel-free
zoom pass cannot overwrite it. No changes to OAM, guest RAM or shock.
Local Windows build and visual confirmation remain pending.
