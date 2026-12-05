# CPS2 hit-effect extractor

The default donor is the already compiled F:/dev/FBNeo checkout, which was the source of the CPS1 import. The incomplete cps1_extractor/FBNeo/obj directory is never used for linking. BUILD.bat checks donor ABI headers, native sprite-export symbols, driver aggregate and compiler architecture; it then checks every required object and compiles only the three CPS2 hook units into runtime/patchobj-external. The donor source and compiled cache are read-only. An alternate compatible donor may be supplied as the first argument to BUILD.bat. Missing or incompatible caches stop; never fall back to a full build.

```powershell
.\cps2_extractor\BUILD.bat
.\cps2_extractor\RUN.bat mshvsf
```

Use matching FBNeo parent ROM in cps2_extractor/rom/mshvsf.zip or rom/mshvsf.zip. RUN also accepts xmvsf and an optional explicit ZIP path.

Enter combat and press F9 to start. Play naturally, then press F9 again to stop. Each session gets a numbered shot folder under captures/<driver>. No fixed duration, no PNGs, screenshots, layer redraws, or terminal triggers. F9 remains QuickState outside explicitly enabled donor runs. Normal driver exit closes the session. Capture ignores speculative run-ahead frames and includes real skipped-video frames. STATUS.txt and console report recording/completion. Stop before copying the files.

## Practice aids

Both teams refill health before each real combat frame; native damage, hit reactions and hit effects still occur. The round clock is held by default for uninterrupted versus capture. This only applies to the explicitly launched CPS2 extractor and supported parent drivers; menus and other FBNeo sessions are unaffected. Extremely large single-frame lethal hits may still KO; no native damage code is patched. To disable either aid, set `$env:CPS2_INFINITE_HEALTH = "0"` or `$env:CPS2_INFINITE_TIME = "0"` before RUN. Captures from this setup are for effect discovery, not unmodified damage/timer measurements.

## Evidence format

- frames.tsv: sample ID, emulated frame, driver, whether drawn, bytes per pixel, active object bank.
- sprites.tsv: actual buffered OAM coordinates, attributes, tile ID, palette, priority, block dimensions. Buffered list lags the game by one frame.
- tiles.bin: deduplicated original decoded 16x16 4bpp sprite tiles; little-endian uint32 tile ID + 128 bytes.
- palettes.bin: uint32 sample + 512 native uint32 BurnHighCol colors. On skipped draws the effective palette cache may be stale; raw video/palette data is available independently.
- native_state.gz: gzip level 1, fixed-sized sequential XOR-delta snapshots against previous frame (first against zeros). FBNeo native RAM byte order, not normalized. Concatenated fields in order:
  - 0x10000 work RAM
  - 0x10000 both physical object RAM banks
  - 0x30000 video RAM (includes palette source)
  - 0x100 live CPS registers
  - 0x10 live F registers
  - 0x100 latched initial raster registers
  - 0x10 latched F registers
  - 0x2000 saved palette backing
  - 19 native input-port bytes (000,001,006,007,008,010,011,012,018,019,01B,020,021,029,176,177,179,186,1fd).
- STATUS.txt: capture status and sample count.

This is raw discovery evidence, not a complete CPU instruction trace or an already-identified hit-effect manifest. To decode native_state.gz, use read_native.py. No ROM archives or full graphics ROM dumps need to be shared. Use the local donor ROM for subsequent script tracing. Keep raw captures and generated assets local; zip a completed shot for analysis if desired. Long captures still consume disk, particularly sprite metadata. No automatic frame/disk limit except the legacy sample ID representational limit and I/O failure.

Next: correlate actual attacks, guard, projectile effects and multihit contexts with object lifetimes, then identify effect selectors and native scripts. Export transparent graphics only after identification; preserve XMVSF gameplay. Local build and capture testing pending.
