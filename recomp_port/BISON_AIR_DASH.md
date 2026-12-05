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

Implementation boundary: bison_air_dash.h exposes the verified mapping
and observed animation records; it is deliberately not wired to
gameplay yet. Do not force mode 38, assign a raw frame pointer as an
action entry, or assume the observed flight velocity is the donor
dash velocity. Next identify the actual Magneto (ID 0E) command,
dispatch and exit from an archived capture and native ROM, extend
eligibility to Bison only in V4, preserve native directional dash
movement/cancel/landing/hit/tag behavior and select Bison's native
pose family without entering flight. Native flight and V3 must remain
unchanged. The mapping unit test covers every low-nibble value on
both facings; it was compiled and run independently, not in-game.
