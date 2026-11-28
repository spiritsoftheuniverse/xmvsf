# Stun bar — Europe 961004 evidence and SDL3 bridge (87.526)

Catalog XMVSF-20261128-155535-290534600 completed, parent_data_exact_match=true.
24,754 decoded instructions, 973 reference candidates, 22 focused references.
The legacy USA table 08BC9A is not valid here. At 08BC6C the first 18 words
match the old signature exactly; the following word is 60. Native initializers
010070..01007E and 010232..010240 load table 08BC6C, index by character word
+52, and write byte +B9. Thus the 19th value applies to Alpha Chun-Li (ID 24).
012B7A sets +135; 016E7A clears it. Aligned-decode-only 015692 subtracts D1
from +B9 and 015698 clears it; these are candidates, not execution traces.

The SDL3 presentation now uses the original DrawOne and stunbar_base.png,
not a new design. Runtime capacity signature is checked on the actual loaded
program. No write to the original game. Sampling is on the native frame,
with duplicate-frame, character-change, skipped-frame and phase guards.
The display uses the native HUD shock clock and same dither/tint. The
classic 384x224 view and fixed-panel zoom are supported; other zoom and
widescreen layouts are not silently guessed. GPU presentation uses the CPU
picture when the bar is active; no software emulation of combat is added.
F6 captures the host overlay except in the F9 graphics inspector, which keeps
native pixel ownership untouched. Default enabled for the custom local front
end; XM8733_DIZZY_BAR=0 disables, XMVSF_STUN_TRACE=1 logs changed native fields.

Local smoke: g++ -std=c++17 -O2 recomp_port/tests/test_stun_bar_bridge.cpp -o /tmp/stun-bar-test.exe && /tmp/stun-bar-test.exe
Then RECOMP_BUILD.bat (incremental) and RECOMP_RUN.bat. Confirm zero at start,
native LP/HP accumulation, tag reset, dizzy flash, cooldown, and no overlay
during character select or home. No Windows build/gameplay is claimed yet.
