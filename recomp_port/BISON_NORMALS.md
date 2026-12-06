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

## latest(10).xmr — donor air reaction tuning

1,168 CRC-valid states, 1497–2664; 480 Magneto / 688 Bison.
At contact, victim +E8/+EC are native pending initial velocity
(16.16); +14/+1C still contain the previous impulse until
hitstop ends. Relevant captured contacts and values:

| Fighter | Action | Frames | Attacker VY | Pending VX / VY |
| --- | --- | --- | --- | --- |
| Magneto | rising LK 1A00 | 1742,1817,1894 | -14.9 to -15.25 | 0 / FFF8CD00 |
| Magneto | MK 1A02 | 1718,1753,1793,1828,1869,1905,1943 | rising or descending | 0 / FFF8CD00 |
| Magneto | descending directional LK 1A06 | 1775,1851,1928 | about +9 | FFF84E00 / 0002AE00 |
| Bison | rising MK 1A02 | 2133,2293,2484 | -12.66 | 0 / FFFA6700 |
| Bison | descending LK 1A00 | 2153,2316,2505 | +9.44 to +10.69 | 0 / FFFA6700 |
| Bison | descending MP 1802 | 2519 | +11.84 | 0 / FFF8CD00 |

Donor initial Y = -7.1992 or +2.6797; descending LK
horizontal magnitude 7.6953, mirrored with attacker facing.
Native first movement tick adds +0.6875 gravity, e.g.
Magneto 1784 has VY +3.3672 and 1751 VY -6.5117.
Bison 2162 instead goes upward -4.9102 despite descending.

V4 Bison only: on confirmed native airborne-vs-airborne
contact, LK chooses the rising or descending donor vector from
the sign of attacker's actual VY at contact (not stick).
MK uses measured donor upward vector independent of descent.
Descending MP uses the donor descending LK Y as an explicit
tuning assumption, with no horizontal shove; rising MP retains
the measured -7.1992. No Magneto MP hit in this replay. LP/HP/HK
not compared and intentionally unchanged. Do not alter victim
actual velocity during hitstop, hitstop duration, reaction class,
gravity, position, damage, stun, or tournament heavy rules.
Only pending +E2/+E8/+EC are touched; native initializer owns
trajectory. No further per-frame writes or forced collisions.
Windows runtime verification pending.

## latest(20261205-235007).xmr — measured ROM-loop correction

1,143 CRC-valid states, 2670–3812; 390 Magneto / 753 Bison.
Actual donor air MP contact 2986 (1802, with 1808 directional
variant at 2913/3058): VX=0, VY=FFF8CD00, even while attacker
VY=+12.53125. Native first victim movement at 2995:
VX=0, VY=-6.51171875, gravity +0.6875.
The prior descending MP estimate +2.6797 was wrong; remove it.

Donor pending victim fields:

| ROM-loop attack | +AC | +E0 | +E2 | +E4 | +E6 | VX | VY |
| --- | --- | --- | --- | --- | --- | --- | --- |
| descending LK | 0E00 | 0210 | 021A | 020E | 0000 | +/-7.6953125 | +2.6796875 |
| MK | 1400 | 0220 | 0200 | 0514 | 0000 | 0 | -7.19921875 |
| MP | 1400 | 02A0 | 0200 | 0514 | 0600 | 0 | -7.19921875 |

Match these observed reaction parameters and the pending velocities
on real Bison airborne contacts. Rising LK already matches donor
velocity and retains its existing non-velocity parameters until
separately compared. MP uses the measured donor 02A0 reaction
family for both directions of vertical travel; descending contact
is verified, rising profile is an extrapolation. The preceding
descending LK generates horizontal separation before MK arrives:
3434–3454 Bison/victim horizontal gap grows 68 to 127 native px;
3454 MK itself has zero pending VX and at 3463 victim VX=0.
Do not invent a smaller MK VX or a pull-in force. The donor's
reaction timing now replaces Bison's differing descriptors;
spacing and hitbox reach still differ between characters.
Do not copy +126/+128/+12A position/facing-dependent fields,
current velocity, damage, stun, hitstop, or opponent coordinates.
No LP/HP/HK donor contacts; leave those unchanged.
Local build/playtest pending. Tests updated for donor profile,
descriptor, extension, both facing directions and HP-floor gates.

## latest(20261205-235652).xmr — hitstun and centered air box radii

1,206 CRC-verified consecutive frames 9129–10334, Bison vs Cyclops.
Compare with Magneto donor latest(20261205-235007).xmr frames
2935/3009 rising LK, 2896/2967/3040 directional LK,
2875/2946/3020 MK and 2913/2986/3058 MP.

| Air normal | donor +AC / +E4 | current Bison +AC / +E4 |
| --- | --- | --- |
| rising LK | 0E00 / 050E | 0A00 / 030A |
| descending LK | 0E00 / 020E | 0E00 / 020E |
| MK | 1400 / 0514 | 1400 / 0514 when patched; 1000 / 0310 if skipped |
| MP | 1400 / 0514 | 1400 / 0514 |

The low bytes of +E4 and high bytes of +AC agree on nominal
native reaction counts (14, 20). These are not necessarily
wall-clock hitstun durations; the ROM also owns hitstop,
movement ticks, landing and recovery. Many actual hitstun
intervals are interrupted by the next hit. Rising LK now uses
the exact donor parameters including 050E; previous revision
only copied velocity. At 9517 and 10100 MK contacts at Y479
and Y491 (floor472) with mode2828, AA=02. The old strict Y
gate skipped those real aerial contacts. Permit only this
airborne-flagged attack mode after crossing the floor, still
requiring an airborne victim and ordinary confirmed reaction.
No changes to LP/HP/HK, absent comparable donor contacts.

Bison box table +6C=35D000; 358 captured active LK samples
use +70=001F; 42 MK samples use +70=0020. Both IDs appear
only in their respective attack slot in this capture.
Data-ROM read filter doubles LK half-width at 35D0FA and MK
half-height at 35D106, centers remain identical. Read16 and
Read8 share the filter, so the collision engine and hitbox
overlay see the same extent, rather than modifying just
presentation. It is installed only during V4 gameplay and
checks the current actor, action, active attack slot, table,
and shared hurt/throw conflicts. No ROM mutation, no other
box dimension changes, no synthetic hits. Actual original
radii are read from local ROM, not contained in the XMR.
Runtime verification required, including interpreter/recomp
collision and hitbox display. No CI.

## latest(20261206-000518).xmr — command-selected LK

1,217 CRC-valid states 10096–11312 (602 Magneto, 615 Bison).
Donor 10535/10612 ordinary 1A00: input 80, pending X=0,
Y=FFF8CD00. Donor 10569/10645 directional 1A06: input F5,
pending X=0007B200, Y=0002A200 or 0002AE00. At 10655 the
victim actually moves with VX=7.6953125, VY=3.3671875.
Bison 10872/11080/11162 uses its normal 1A00 art for the
directional input F5. Its patched pending fields already
match the donor and native movement does consume them:
10882/11089 have VX=7.6953125 and VY=3.3671875. At 11172
the two movement ticks give VY=4.0546875. Do not confuse the
pre-impulse frozen velocity on the zero-hitstop frame with
the first movement tick. Bison is also substantially higher
than Magneto before directional LK in these examples
(Y266–286 versus Y344–346), so spacing/timing can still differ.

Change LK selection from sign of attacker VY to the routed
LK button edge with Down held (including down-forward and
down-back). Ordinary LK gets the measured ordinary Magneto
reaction regardless of vertical travel; directional LK gets
the measured directional reaction regardless of vertical
travel. Preserve the chosen command through hitstop and
stick release until that attack ends. Buffer an unused LK
edge up to eight unpaused frames, clear on ground, new
explicit other normal or loss of control. Keep Bison's
existing art, widened hitboxes, hitstun and MK/MP parameters.
New rollback state carries the command latch; older saved
layouts are read without it. Regression additions exercise
falling ordinary LK, rising directional LK, and buffered
direction release. Local Windows build/gameplay still required.

## latest(20261206-001219).xmr — ghost MK and horizontal LK

300 CRC-valid frames 5647–5946. At 5780 a native LK (input
0080) has F8=0100. Actual MK press at 5789/5791 is 0100.
The direct LK cancel at 5815 (input 00F6: dash chord + LK)
sets F8=0080 and mode 283C. LK connects at 5820. Inputs are
zero 5821–5830, yet at 5830 native MK (1A02/2828) starts.
D0 is zero by 5823. Earlier donor recordings confirm native
LK F8=0100 (10533/10567), native MK F8=0200 (10587/2873).
The former host bitFor(i)<<4 incorrectly uses SDL bit
layout as native F8 layout, so correct kick encoding to
0100/0200/0400 and keep punch encoding 0010/0020/0040.
Clear pending attack bits in D0 at explicit normal entry
while preserving direction. This removes the identified
mismatch and a possible leftover input path; live ROM
confirmation is needed to prove the ghost MK is eliminated.
No change to player input mapping or cancel timing.

Both LK variants now have zero pending horizontal velocity,
including down+LK. Keep its existing positive Y=0002AE00,
directional reaction flags/profile and hitstun. Ordinary LK
keeps upward Y=FFF8CD00. MK/MP, hitbox expansion and other
moves unchanged. Regression cases updated for the native
mask, explicit LK and MK, pending buffer, and zero X on
both facings. Local Windows gameplay verification pending.

## latest(20261206-001909).xmr — native queue ownership

Independently decoded all 295 kind-1 states, frames 7414–7708,
CRC validated, P1 Bison / P2 Cyclops throughout.
7507 native LK; 7509 hit; intentional MK edge at 7515 during
hitstop; 7518 MK begins. At 7542, down dash begins with the
old native CC=0300 / CE=0200 left by that MK. At 7543 LK
cancels the dash and correctly sets F8=0100, but CC/CE survive.
7544 LK connects; 7552 hitstop finishes with routed input=0,
D0=0000, F8=0100, CC=0304, CE=0200. At 7553 MK starts with
input=0, F8=0000, CC=CE=0. This strongly implicates the native
queued input, not F8 or a fresh host MK edge.

Clear native attack history/queue words CC, CE and D0 (preserve
low direction nibble) at Bison dash entry and explicit normal
entry. While the existing V4 host dash/SJ-normal handler owns
normal dispatch, clear these stale queue bits before CPU
execution; a genuine distinct normal edge is buffered by the
host, consumed only after contact and hitstop (or from a dash).
Capture the next normal even before the current hit connects;
the old code only captured it once the contact latch was set.
No automatic attack based solely on contact. No changes to
knockback, hitboxes, timers, V3 or other characters.

This replay contains one successful intentional LK->MK and one
ghost MK, but no separate confirmed failed MK attempt. The
early-input fix follows the existing code path, not a measured
failed press in this particular file. Native queue ownership is
still a behavioral change needing Windows validation, including
special cancel interactions. Tests added for the exact stale
queue and for early, released, hitstop-buffered MK on both sides.
