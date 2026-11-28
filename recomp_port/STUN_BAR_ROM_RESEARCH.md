# Stun bar migration — ROM research first

Base: main at 5fab3a7 (native indexed Palette Studio). No Stable or SDL2
changes. This phase deliberately does not alter guest RAM or the SDL3 HUD.

Run from the Windows checkout:

```powershell
git fetch origin
git switch --track origin/stun-bar
.\CATALOG_XMVSF_ROM.bat
```

If already on stun-bar, pull instead of creating a tracking branch. Use the
existing compiled recomp EXE; run RECOMP_BUILD.bat only if it is missing.
The catalog reads recomp/rom/xmvsf by default, including extensionless ZIPs.
It hashes actual files and members and compares expected game.cfg CRCs.
The existing native --dump-program path uses the actual CPS2 key/decryptor,
then checks the data view against all seven original word-swapped program
files. Raw dumps are temporary and never included in the ZIP or Git.

The handoff ZIP under test/rom_catalog contains catalog.json (inventory,
revision verification, table candidates), entry-points.tsv, stun-xrefs.tsv,
stun-context.tsv and loader.log. The complete decoded instruction, control-flow
and absolute RAM cross-reference indexes stay locally in the same directory
as *-local.tsv. All static candidates are labeled; actual execution evidence
is still needed for ambiguous references. A partial/failure ZIP is also
created and contains the reason.

## Old implementation and migration contract

- Legacy read-only drawing source:
  dev/stable/buildtree/src/burn/drv/capcom/xmvsf_stage87_33_dizzy_hud.h
- Native 384x224, original _art/stunbar_base.png (61x6), 54px active face,
  mirrored P1/P2, bases y=45 and fill y=43. Reuse the exact DrawOne geometry,
  warm horizontal colors, cyan total, pink per-hit number, rainbow full flash.
- Original old data table: USA 961023 0x8BC9A, eighteen words, 50/60 capacity.
  Search the real Europe 961004 DATA view for the complete sequence; do not
  infer an address from the old revision or read table bytes as opcodes.
- Active fighter records FF4000 and FF4400. Legacy FBNeo raw byte +B8
  corresponds to guest +B9; raw +134 corresponds to guest +135. Character
  is a native big-endian word at +52 (raw low byte +52, guest +53).
  The catalog cross-references these operands, including all four records,
  health/partner pointers and phase. Confirm the reset, decrement, recovery
  and dizzy transition from local evidence before connecting the HUD.
- Recomp's native frame is authoritative. Next phase is to bind the old
  read-only tracker to the exact native fields, handle tag/round transitions,
  and draw in the SDL3 classic presentation at native pixel scale with the
  existing HUD shock lifecycle and no gameplay modifications.
- This is ROM catalog phase, not a claim of a rebuilt or restored bar.
  Local Windows execution is required. No CI or new build gates.
