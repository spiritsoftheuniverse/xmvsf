# CPS2 hit-effect extractor

Shares the existing FBNeo source and build objects at `../cps1_extractor/FBNeo`. Do not clone, copy, or maintain another FBNeo source tree. CPS1 offline stage exports and the existing SF2HF capture remain independent. The CPS2 observer is inert unless CPS2_CAPTURE_DIR is set and the driver is mshvsf or xmvsf.

## Windows workflow

Use the existing MSYS2 UCRT64 setup. From the repository root:

```powershell
.\cps2_extractor\BUILD.bat
.\cps2_extractor\RUN.bat mshvsf
```

BUILD calls the existing shared FBNeo build and copies only the resulting executable into the ignored runtime folder (isolated ROMs/config/saves). Put your matching FBNeo parent ROM archive in `cps2_extractor/rom/mshvsf.zip` or `rom/mshvsf.zip`. The same applies to xmvsf.zip. An explicit archive path can be passed as the second RUN argument. ROMs, runtime binaries, raw captures and derived exports stay local.

Enter a match. From a second PowerShell window:

```powershell
.\cps2_extractor\CAPTURE.bat mshvsf
```

Perform one isolated attack or guard. A numbered shot folder is created under captures/mshvsf. Repeat for each context and for xmvsf. Default 180 frames; set CPS2_CAPTURE_FRAMES in the RUN terminal before launching for another duration (1–1800). Capture completes automatically. STATUS.txt reports success or I/O failure.

## Captured evidence

- frames.tsv: sample, emulated frame, driver, offset into work_ram.bin and native video bytes per pixel.
- work_ram.bin: 64 KiB per sample, exact FBNeo working-RAM byte order (not normalized). No inferred effect-object layout.
- sprites.tsv: actual buffered OAM entry, coordinates, logical tile ID, attributes, priority, palette and block size.
- tiles.bin: deduplicated original decoded 16x16 4bpp sprite tiles; little-endian uint32 tile ID plus 128 bytes.
- palettes.bin: uint32 sample followed by 512 uint32 native BurnHighCol colors per sample. Use the recorded FBNeo pixel format when converting.
- STATUS.txt: completion marker.

The sprite list is the buffered list actually used by the renderer (one-frame sprite delay in FBNeo); working RAM is sampled at CpsDraw. Correlate by native frame, not assumed zero-delay spawn timing. This is a discovery capture, not yet an effect classifier or PNG exporter. It does not change gameplay or draw state.

## Next steps

Capture isolated light/medium/heavy hits, guard, special/projectile hits and multihit impacts in both games. Diff newly appearing OAM blocks against working-RAM object changes. Trace the actual effect selector, controller, palette and animation scripts. Export transparent frames, native offsets/durations and verified contexts; do not guess classification from graphics alone. Replace only the visual effect in XMVSF recomp once the mapping is verified. No imported program code or physics changes.

Build and validate on Windows locally; no GitHub Actions. The initial capture hook has not yet been exercised with a real ROM.
