# TEST 87.528 — version selection and Storm voice

Game options now share a single row-availability rule: version, tournament,
stun, free play, difficulty, speed selectable; Double Feature skipped.
Version 2 is the default (preserves current sound); Version 4 enables only
the first restored V4-specific patch, the old Storm voice filter. Tournament
and stun remain independent. This is not yet full FBNeo V4 parity.

The old 87.127/129/223 filter targeted sample 6508, channel 12 register
61/66 and confirmed Storm attacks. This port applies it at the common
QSound DSP register commit for both Z80 and native driver, not at a
post-mix audio buffer. No team-size, mode, stage or partner-pointer gate.
Match qualification permits native game step 8 or active fight status 8
with playing set, including a possible alternate final round step.
Other-channel suppression requires the same sample bank learned from the
proven channel-12 stream; unknown alternate banks are traced but not muted.

Local synthetic test: g++ -std=c++20 -O2 recomp_port/tests/test_storm_voice.cpp -o /tmp/storm-voice-test.exe && /tmp/storm-voice-test.exe
For actual arcade play set Version 4 and XMVSF_STORM_VOICE_TRACE=1 before
launch. Play Storm in the normal ladder and the post-Apocalypse partner
fight. Check STORM_VOICE lines for step, stage, fight, side, channel, bank
and mute decision. The upstream ladder movie reaches the partner fight
but is not a verified Storm attack replay. No actual final-fight execution
or local Windows build is claimed. The new serialized filter history may
invalidate older saves. No ROM modifications or Stable changes.

87.529: Correct the baseline label to Version 2 and use an exact integer 2x
small-font source scale for Game rows, retaining original atlas colors and
nearest-neighbor sampling. Window-level noninteger scaling remains possible.
