# Mr. Bison eight-way air dash — native pose foundation

Source: analysis-20261205-175435.zip / latest.xmr.
SHA-256 of XMR: b5176ecfc20803928091f2d5fd3b10f28ac78fa748be9bea1a7999aa5c7e1d7f.
All 1,030 kind-1 states decoded with CRC validation, native frames 2325–3354.
P1 ID 001C throughout, P2 ID 0002. This capture is not a Magneto donor.

| Direction, facing right | input low nibble | action (+60) | observed ROM frame records (+34) | sample frame count |
| --- | --- | --- | --- | --- |
| Up | 8 | 3604 | E72E8 E72F8 | 65 |
| Up/back | A | 3606 | E730C E731C | 80 |
| Back | 2 | 3608 | E7248 E7258 E7268 | 173 |
| Down/back | 6 | 360A | E7378 E7388 | 51 |
| Down | 4 | 360C | E7354 E7364 | 67 |
| Down/forward | 5 | 360E | E7330 E7340 | 68 |
| Forward | 1 | 3610 | E7214 E7224 E7234 | 128 |
| Up/forward | 9 | 3612 | E72C4 E72D4 | 54 |

The facing bit at +4B bit 0 is set for facing right. Directional poses
remain relative to facing, not to the screen. Transition frames can
retain a previous action after an input change. Native flight mode is
+A0 byte 38 (word 382A in the sustained flight samples); native dash
startup controller already identifies air dash as mode 3C.
+52 character, +06 ownership, +0C/+10 position, +14/+1C velocity,
+20 vertical acceleration, +3E dash timer, +34 displayed frame.
Flight movement is not equivalent to dash velocity: sustained flight
moves X/Y while those generic velocity fields can remain zero.

## Magneto donor (2026-12-05 18:01:15)

Decoded 1,170 CRC-valid native states, frames 1377–2546. All eight
directions were captured in both regular jumps and superjumps. The
native dash action IDs are identical to Bison's flight poses.
Routed input 0x70 (all three punches) plus directional low nibble.
This recording does not establish two-punch or neutral-command behavior.

| Direction | Normal entry | SJ entry | Post-entry vx / vy (hex 16.16) | ax / ay |
| --- | ---: | ---: | --- | --- |
| forward | 1999 | 1879 | 000C2000 / 0 | FFFFD000 / 0 |
| back | 1943 | 1819 | FFF3E000 / 0* | 00003000 / 0 |
| up | 2322 | 1743 | 0 / FFF45800 | 0 / 00002C00 |
| down | 2205 | 1429 | 0 / 000BA800 | 0 / FFFFD400 |
| up-forward | 2397 | 1668 | 00094800 / FFF73000 | FFFFE400 / 00001800 |
| up-back | 2254 | 1594 | FFF6B800 / FFF73000 | 00001C00 / 00001800 |
| down-forward | 2155 | 1539 | 00094800 / 0008D000 | FFFFE400 / FFFFE800 |
| down-back | 2054 | 1489 | FFF6B800 / 0008D000 | 00001C00 / FFFFE800 |

*Regular back entry had an additional movement tick (FFF41000).
Native mode 3C06 regular, 3C1C SJ; fall 063C/1C3C action 0214.
+4E countdown is 22 on typical first captured dash frame, 0 on
last, FFFF on natural exit. +4C relative direction, +A2 0001
facing right, +131 becomes 1. +18 is horizontal acceleration.
Uncancelled host-frame duration typically 19–20, because some frames
advance two native movement ticks. Two captured early HP cancels.

First gameplay attempt: V4-only directional PPP edge, both point
actors, native free jump only, once per airborne sequence, guarded
ROM action-table lookup and native Bison animation/box data. Start
native mode 3C with inferred pre-movement speeds 12.5 horizontal,
12 vertical, 9.5/9 diagonal and native initial countdown 24.
Do not write position or replace native flight. Native controller
owns subsequent movement, cancellation, fall and landing. Host
edge/used history is rollback-serialized. This is an experimental
entry transplant, not a verified rewrite of the ROM recognizer.
Local Windows build/playback remains required; no CI.

## Second gameplay attempt — dash input priority

User Bison capture analysis-20261205-180856.zip: 1,236 CRC-valid
states (frames 4434–5669). At 4692 mode 283C / action 1804
appears on the same frame as the dash command, despite correct
entry velocities. At 4693 VX has been overwritten from 12.5 to
4.5 by the normal attack. Timer +4E remains 24 instead of
decrementing. At 4557 and 5143 one/two punch bits appear a frame
before the full 3P chord, causing a normal before dash eligibility.
Magneto, by contrast, remains 3C06/3C1C, counts down from 22
and decelerates at the donor rates. Donor downward dash naturally
hovers around Y=456.x vs floor Y=472, retaining positive VY;
1438/1496 show fresh attack cancellation with descent continuing.

Fix: neutral 3P uses facing-relative forward, consume initiating
attack buttons at the routed host input before the CPU executes,
suppress held initiating buttons until individually released,
give fresh staggered punch chords one frame to assemble (only in
a dash-eligible Bison jump). Fresh attacks after entry pass to the
native dash cancel path. The original input word is restored for
F9 after the CPU and gameplay observers. Keep donor velocities and
24-tick countdown unchanged. A mode-3C-only downward position
bound at Y=456.999 is a fallback to native hover and never runs
after an attack/exit, or changes velocity. Native flight and V3
remain untouched. The one-frame buffer affects fresh standalone
air punches only when Bison is eligible to dash; this tradeoff
prevents the observed staggered-button normal leak. Tests added
for neutral, both facings/jump types, input masking, staggered
chord, held/repressed buttons, and hover/cancel. Real ROM dispatch
and rendering require Windows replay validation.
