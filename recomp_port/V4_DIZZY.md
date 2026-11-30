# Version 4 dizzy restoration

The old FBNeo 87.95/96/99/125 patches were designed for USA 961023.
The recomp's Europe 961004 catalog verified the resistance byte B9,
dizzy byte 135, character word 52 and capacity table 08BC6C. The new
translator resolver matches the old full initializer, air handler and
stand handoff signatures, the four-call landing chain, and actual
native control-transfer references to recovery and combo finalization.
The addresses are generated locally, never assumed to be equal to USA.
Ambiguous or absent evidence produces DIZZY MAP REFUSED and disables
the entire group rather than patching a guessed PC. Runtime verifies
the matching original opcode windows and full native capacity table.

Build with RECOMP_BUILD.bat refresh once: the new hook boundaries need
regeneration, not just a warm C++ relink. Inspect RECOMP_BUILD.log for
XMVSF DIZZY MAP READY, then startup for XMVSF V4 DIZZY READY.
A ROM-map refusal is a blocker, not a successful gameplay port.

V4-only hooks preserve the native dizzy pop action, velocity and HP.
The 87.95 collision gate stays open; the 87.96 standing initializer
clears the marker and jumps to stock recovery; 87.99 runs the four
original landing helpers, stock combo finalizer and recovery selector.
The 87.125 frame-level lock holds the reset resistance through a
confirmed later landing. It is the original frame-level mechanism,
not proof against a theoretical whole-capacity depletion within one
CPU frame. Version 2 and Tournament selection are independent.

Local test:
g++ -std=c++20 -O2 recomp_port/tests/test_dizzy_recomp.cpp -o /tmp/dizzy-recomp.exe && /tmp/dizzy-recomp.exe

Set XMVSF_DIZZY_TRACE=1 for lock/landing decisions. Test both versions
in training, normal dizzy pop, followup hit, no stun rebuild before
landing, guard immediately after landing, then stun builds normally.
New serialized state may make older save states incompatible.
Actual Europe ROM address resolution and Windows build/live verification
are pending. No original ROM bytes or Stable files are changed.
