# MSHVSF effects — SDL3 overlay, first integration
Source: cps2_extractor/data/mshvsf_kept_fx.json (user-approved export).
The Windows launcher prepares original PNG frames locally with standard Python.
The renderer loads these into nearest-neighbor alpha SDL3 textures once, at
startup. No graphics ROM replacement, native effect suppression, palette
replacement, collision or clock modification. Native visuals remain underneath.
Set XMVSF_MSHVSF_FX=0 to turn off the extra presentation layer.

Mapping: light/medium/heavy; special_punch = non-kick specials (including
projectiles); special_kick = kick specials; hyper_melee = generic hyper hit.
HC charge is a single event with two overlapping layers: blue at tick 0 and
oval at tick 17, preserving their 22 and 19 original frames. The ninth kept
clip, Shin-Shoryuken, is loaded and retained but has no automatic XMVSF
move mapping. No unrelated move will be assigned that bubble.

Native damage hook samples original damage prior to cheat clamping. It uses
native attack families, physical move-entry button evidence and projectile
ownership, and draws only when native attack/hurt rectangles intersect.
Guard stays native. Unknown actions and unlocated impacts fail closed.
The first-pass anchor is the overlap midpoint, not a verified ROM spark
task position. The charge anchor is caster X and Y minus 56 pixels; both
anchors need visual calibration. The effect timeline uses committed machine
frames, not SDL redraws, wall time, or the game's countdown. Camera projection
uses the existing XMVSF camera words, plus custom-stage object Y offset.
The first pass is restricted to classic SDL3 384x224 fight pictures; GPU,
shader, framed/turned, and other paths retain native visuals. Online and
headless modes do not enable the observer. No GitHub Actions.

Build and run normally (RECOMP_BUILD.bat then RECOMP_RUN.bat). F6 final
renderer readback includes overlays; the existing raw replay picture remains
the native/composited CPU image without the new SDL texture layer.
The Windows build and live placement require local validation.

Validation: all 98 kept PNG headers match the recorded sizes. `XMVSF_MSHVSF_FX_TRACE=1` before launch logs emitted events (kind, committed frame, world anchor) and skipped contacts (unknown classification or missing box overlap). The classic SDL3-only gate avoids texture lifetime issues on renderer recreation. Native game effects are the fallback for unsupported events. This is deliberately the first integration, not a claim of exact placement or full move coverage.
