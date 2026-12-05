# Bison standing HK second-hit pop / SJ magic series candidate

V4, either point actor. Replay analysis-20261205-181808.zip:
899 CRC-verified frames 1150–2048. Magneto first standing HK
(1204, C8A74, hitbox 28) contacts 1199/1307/1392; victim
1C04/0230 at hitstop onset, then 1C20 with VX=0, VY=FFF96000
after two movement ticks (first native velocity FFF8B000).
Bison first hit E55DC/48 (1735/1895) remains untouched.
Bison second hit E55EC/18 (1745/1905): ordinary contact 1905
1C04/0030, no pop. 1745 was dizzy reaction 1C38/0630,
already launches and must not be replaced. Exact source, HP
decrease, hitstop, victim substate and floor gates prevent
whiff/block/other hit rewrites. Only native pending reaction
fields transplanted; damage/stun/hitstop/position not copied.
Native ROM still owns actual victim launch. Confirm next F9
shows 0230 and native 1C20/VX=0/negative VY after hitstop.

Earlier Bison/Magneto captures show a stable character-dependent
+AB byte, 04 vs 05; +AA separately holds the superjump flag.
This is a candidate magic-series selector, not disassembly-
verified. Borrow 05 only while Bison is in SJ locomotion,
SJ normals or SJ-origin dash, restore after CPU step. Never
change normal jump or grounded/other-character chains. This
experiment may be insufficient if the actual limit is elsewhere.
Verify a full connected SJ normal chain; if no improvement,
trace the native chain recognizer instead of widening arbitrary
RAM writes. No Windows execution or ROM validation performed.
