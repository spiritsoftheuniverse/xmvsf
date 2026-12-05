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

## 2026-12-05 replay latest(8).xmr — correction

972 CRC-verified frames 3017–3988. Training dummy HP remains 1.
Second HK contacts 3344/3444/3580 (E55EC, hitbox 18, 1C04/0030,
native reaction substate zero, new hitstop, source FF4000) did
not satisfy the former HP-decrease gate. Replace that gate with
fresh hitstop onset and keep all exact action/reaction/source checks.
Magneto donor initial -8; Bison HP native -16 (3085 Y=456,
VY=-15.3125, gravity +.6875). HK initializer now -12, timer
0E, no HP/stun/position writes. Native gravity owns the rest.

The +AB=05 experiment failed; remove it entirely. LP hit at
3100, LK pressed at 3104 during hitstop and lost by 3109, MP
accepted at 3116. Track real contact via victim hitstop/source
and buffer a new distinct normal during hitstop. Permit six
different normals per SJ sequence; reset sequence on new air dash.
No whiff chains, repeat same move, or ground/regular-jump
magic-series changes. A connected SJ normal can cancel to the
once-per-jump dash when fresh PPP is processed after hitstop.
Fresh normal cancels from either kind of air dash use donor
283C (1438/1496), keeping current motion and removing hover.
New air normal startup copies the validated Bison ROM frame,
native attack mode/step/strength fields; actual hit resolution
is still original ROM. No direct hit synthesis. The HK air
normal root is table-resolved with bank check, not replay-verified.
Air-dash eligibility now includes 0212 and uses native +D2
locomotion/phase and +132 marker. This is a first direct normal
entry experiment; Windows tests required for all six buttons.

## latest(9).xmr — fresh attack entry and immediate launcher SJ

562 CRC-valid native states, 6396–6957. Bison second HK pop now
works at 6462/6622/6784. At 6507 and 6664, dash-cancel LK enters
283C and hitbox 001F becomes active, but +84 remains 8000 from
the preceding MK contact. Native fresh LK at 6830 has +84=0000;
Magneto donor 1438/1496 also has 0000 at new normal entry.
Explicit normal initialization now clears +84 and sets +F8 to
the new normal's button mask (native LK 0100, MK 0200, LP 0010).
Do not clear victim state or fabricate collision. Spacing and
air recovery can also cause misses; the replay alone cannot
prove the stale latch is the only cause.

Second HK confirmed pop arms a single SJ cancel. Up during
hitstop is buffered, including a tap; after hitstop, launch
immediately using Bison's ROM-validated native 020C / 1A28
entry (E5174, animation 1276, initial VY -16, gravity 5F00).
No need for a down-up sequence or remaining HK animation timer.
No automatic jump without Up. Arm expires on leaving the exact
second-HK active record or loss of player control. Native
superjump startup/airborne stepping remains in charge.
No Windows build/playtest performed.
