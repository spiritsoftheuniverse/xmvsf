# CPS-1 extractor — SF2 Hyper Fighting

## Current target: Vega — final fighter stage

Run `OFFLINE.bat --stage Vega` (also the default) against local SF2HF World 921209. Only stage 11 is regenerated. Original scroll maps, editable scenery, actor registry, and `assembled_preview.png` are written to `exports/sf2hf/stages/11_Vega/`. Preview uses native display order and the same full-width atlas crop as prior stages. Keep the fence/cage art in its original native planes; do not flatten it into the editable scenery or invent its interaction logic.

The ROM spawn table expects 17 records. Existing selector 0C fight and round-over chains at 0x2028A/0x202AA export native context-bearing RGBA replacements, with original durations, positions and tile writes. Unresolved pool-12 behavior, atlas boundary cases and other actors are reported in `vega_actor_audit.json`. Live cage priority/interaction and row scrolling are not simulated. All 12 fighter stage map targets are available; this does not assert that every dynamic actor is resolved. Earlier stage folders remain untouched. No new artwork, stretching or authored ceiling strip.


## Previous target: Balrog

Run `OFFLINE.bat --stage Balrog` against local SF2HF World 921209. Only stage 10 is regenerated. Native maps, editable scenery, actor registry and `assembled_preview.png` are written to `exports/sf2hf/stages/10_Balrog/`. Preview follows native display order and the same full-width atlas crop as prior stages; no scaling or invented ceiling.

The native spawn table has 25 records. Existing verified selector 06 fight and round-over chains use 0x1E0CC/0x1E12A. Export their context-bearing RGBA replacement patches with per-state anchors, original tile writes and ticks. Subselectors 1 and 5 change position at fight-over; subselector 4 can spawn ten selector 10 bird actors. Bird animation/trajectory, unresolved OBJ records, and pool-12 behavior are not simulated. See `balrog_actor_audit.json` for measured coverage and unresolved records. If a region crosses the atlas boundary, retain the raw generic export instead of inventing wrapped scenery. The resting preview is an orthographic native-pixel reference, not exact live row-scroll or palette emulation. Earlier stage folders are untouched.


## Previous target: Sagat (first pass)

Run `OFFLINE.bat --stage Sagat` against local SF2HF World 921209. Only stage 09 is regenerated. Three original atlases, editable scenery, native actor registry and `assembled_preview.png` are exported under `exports/sf2hf/stages/09_Sagat/`. Preview uses the ROM display-order word (including OBJ plane position) and the same world crop as prior stages; it is not live row-scroll emulation. Two native actor records are expected. `sagat_actor_audit.json` records actual HF handler bytes and unverified LEA leads for animation/OBJ tracing. Do not substitute World Warrior script addresses, invent scenery, or mark the actor extraction complete. Share the small audit JSON for the next pass; no ROM archive or graphics binary needed. Ceiling strip remains user-authored. Bison and earlier stage exports are untouched.


Dedicated local FBNeo workspace, independent of XMVSF recomp and its stable FBNeo tree.

## Previous target: M. Bison

`OFFLINE.bat --stage M_Bison` and `COMPOSE.bat --stage M_Bison` select Bison. The selected run writes only `08_M_Bison/`, including the 768×288 native-pixel `assembled_preview.png`. Earlier stage directories remain untouched.

Eight initial native actor records: six selector 0D Scroll 3 regions with 12 clips and 40 frame records, and two pool-6 selector 03 interactive statue records. The HF handler at 0x20984 selects fight clips from 0x209B8 and ordinary round-over clips from 0x209EC by **subselector**, not step (the World Warrior C rewrite differs). Subselector 3 instead reacts to the statue-specific flag at A5+0x802E+step and uses the table at 0x20B4E. Preserve the mixed background-bearing replacement regions exactly.

Both statues occupy Scroll 1 and stay interactive. Their native destruction child selector 18 writes an 8-column × 17-row patch (64×136 pixels) from 0x2407E at native anchors (0x144,0xE4) and (0x344,0xE4), gated by the camera X test at 0x24058. Export intact and broken patches and complete 96×200 native context images independently; do not remove them from the original scroll atlas or merge them as static OBJ. Five transparent debris images from selector 17 table 0x20F98 are exported separately, with original palette, anchor and spawn metadata. Native frame/descriptor bounds were verified from the supplied HF program data, and the resting scene and broken statue patch were rendered from original ROM-derived tiles. Debris physics and live camera gate still require implementation/verification; the full Windows pipeline has not been run here.

Native display order 0x0780: Scroll 2, Scroll 3, Scroll 1, OBJ back-to-front. Preview preserves original atlas pixels, no invented artwork, ceiling extension or row-scroll correction. Ceiling strip remains exclusively user-authored.

## Previous target: Zangief

`OFFLINE.bat --stage Zangief` and `COMPOSE.bat --stage Zangief` select Zangief. Only `06_Zangief/` is regenerated by default, including a 768×288 native-pixel `assembled_preview.png`. Reference: https://www.spriters-resource.com/arcade/streetfighter2/asset/624241/ (comparison only).

Three native stage records: selector 01/subselector 05 fixed chain image (20 nonzero OBJ tiles, including coordinate slots for blank tiles); selector 33/subselector 00 fixed fire extinguisher; selector 04/subselector 00 spectator scroll-2 region (three 128×160 frames, 12 ticks each, action loop at 0x1E1A0, double ticking after fight-over). Preserve mixed spectator/background pixels and independent native replacement regions. Native display order is Scroll 3, Scroll 2, OBJ, Scroll 1; the preview follows it, keeping the foreground fence separate. The fixed OBJ and three animation records were decoded and visually checked against the supplied HF program and graphics data. All three initial stage actor records are covered. Exact runtime parallax, priority effects and Windows end-to-end execution remain unverified. No invented ceiling artwork.

## Previous target: Chun-Li

`OFFLINE.bat --stage Chun_Li` and `COMPOSE.bat --stage Chun_Li` select Chun-Li. Extraction writes only `05_Chun_Li/`, including a 768×288 orthographic ROM-derived `assembled_preview.png`. Earlier stage folders are untouched. Reference comparison: https://www.spriters-resource.com/arcade/streetfighter2/asset/275150/ .

All eleven native stage spawn records are represented. Selector 15 (hex) has eight scroll-region actors, twelve clips, 62 native frame records; four actors change state after fight-over. Keep background-bearing tile replacements intact. Selector 02 is the cyclist controller: six eight-tick bicycle/body frames at 0x1D98A, eight head choices (seven distinct) via 0x1DC3A. Head is a separate OBJ attached 64 native Y units above the rider and +/-8 X units according to direction; this was confirmed by rendering the native OBJ images, despite the World Warrior C reference calling it a shadow. The controller selects original palette banks 29/30/31 and spawns in either direction. Preserve independent rider bodies, heads, palette variants, and spawn metadata. Selector 33 subselector 5 has two placements with randomized X offsets and common palette bank 11 from 0xADA80; export independently, never static-merge. All 62 patch rectangles and pixels were decoded locally from the supplied HF CPU/graphics data, and the cyclist, head and foreground OBJ images were visually inspected. Full Windows pipeline and live actor timing are not yet tested.

Preview includes the Scroll 1 trash can and street sign above the street as an orthographic authoring reference; exact live priority, camera parallax, moving cyclists and randomized props are not simulated. No generated artwork, scaling, or ceiling strip. Ceiling remains user-authored.

## Previous target: Ken

`OFFLINE.bat --stage Ken` automatically generates `04_Ken/assembled_preview.png` (768×288 native atlas crop). `COMPOSE.bat --stage Ken` selects Ken. Other stage directories remain untouched. The existing `--stage` override is retained.

Arcade comparison: https://www.spriters-resource.com/arcade/streetfighter2/asset/27200/ . Native source: SF2HF World 921209, not the ripped reference sheet. Ken has 14 spawn records: four fixed selector 01 OBJ placements (subselectors 10/11), eight selector 05 crowd/flag regions (16 clips, 68 frames), selector 03 boat effect (eight 24-byte action records, 0x1DDC6–0x1DE6E; native YOff flags 0/1/2/3/4/3/2/1; randomized action ticking), and one unresolved pool-6 breakable prop. The boat's scroll-layer motion and OBJ frames are separate, never merged into static geometry. All native frame rectangles and OBJ descriptors were checked against the supplied program/graphics data. Preserve all scroll-layer pixels; no masking, invented ceiling, or third-party artwork. Preview is resting orthographic registration, not live hardware row-scroll/boat motion. The interactive prop still needs extraction and local end-to-end verification.

## Previous target: Blanka

`OFFLINE.bat --stage Blanka` generates `02_Blanka/assembled_preview.png` automatically. `COMPOSE.bat --stage Blanka` selects Blanka; use `--stage E_Honda` or `--stage Dhalsim` for earlier stages, or `--stage all` for all supported previews. Other exports are untouched.

Reference: https://www.spriters-resource.com/arcade/streetfighter2/asset/246370/ (comparison only).
Native 18 records: nine selector 08 crowd regions, eight stationary OBJ pieces (selector 01 variants 6–9 and selector 33 variant 3), one pool-6 interactive prop unresolved. All 75 crowd frame records and four additional OBJ image records decoded against the supplied HF program/graphics data. Preserve mixed background regions as positioned RGBA replacements, not cutout sprites. Preview uses scroll 1/2/3 and static OBJ overlay, 768×288 atlas crop. It is an orthographic reference, not live row-scroll emulation; upper transparent area and outstanding prop are not synthesized. Ceiling strip is exclusively user-authored.

## Previous target: E. Honda

`OFFLINE.bat --stage E_Honda` selects Honda. Use `--stage <stage name>` to select a different stage or `--stage all` only when intentionally rebuilding all stages. All three export passes honor selection; other stage folders remain untouched and index.json retains previous entries. Dhalsim, Ryu and Guile are skipped for the current task.

Visual reference: https://www.spriters-resource.com/arcade/streetfighter2/asset/27199/ (arcade rip; compare, do not substitute for the HF ROM).
Honda: 11 native spawn records; selector 09 water strips at 0x1FD92 (four 21-tile patterns, retain live attributes); selector 0A round-over mural at 0x1FE9E (three 3x3 native scroll-3 patches with 10/14/18-tick durations, loop back to second frame); selector 01 subselector 0 changes OBJ palette bank 31/30/31/29 every 10 ticks after round end. Native effects in 01_E_Honda/native_effects/. Falling droplets, splash child actors, OBJ images and palette timing still need assembly/verification. Do not cut background pixels out of native mixed patches.

## Primary workflow: direct-ROM stage extraction

```powershell
git pull --ff-only
.\cps1_extractor\OFFLINE.bat
```

No emulator, gameplay, screenshots, or compilation required. Python standard library only. World 921209 chip CRCs and corrected CPU-order SHA-256 are validated. Twelve stage folders under `exports/sf2hf/stages/` each contain three 1024×512 transparent scroll atlases and their original tile IDs, attributes, palette words and block pointers. These are native ROM block atlases, not camera-aligned full stage composites. Stage-specific row scrolling, animation, layer registration and environmental objects are next; do not manually stitch captured screenshots.

Verified ROM anchors: map pointer tables 0xAD090/0xAD0E0/0xAD130, scroll 1 metatiles 0x110000 and block table 0x116800, scroll 2 blocks 0x120000, scroll 3 blocks 0x118000, stage palettes 0x100000/0x105000/0x10A000. Graphics mapping follows FBNeo S9263B. All assets stay local.

## Stage actors and stateful animation

The three scroll atlases alone are NOT a complete stage. SF2HF loads 123 native stage actors across the 12 fighter stages via the pointer table at 0xA3A20 (count-minus-one, 12-byte spawn records). Every stage exports `actors.json` with native coordinates, scroll, depth, selector, subselector, and resolved pool-8 handler. Unresolved actors are explicitly marked. Native dispatch 0x1C76A, stage OBJ palette 0xADC80, image coordinate lookup 0xA1284. Guile selector 0x19 exports `jet_cockpit.png` and `jet_tail.png` from actual OBJ image records, not screenshots. Guile selector 0x00 and Balrog selector 0x06 export original 8-byte scroll-animation records with duration, flags, image patch tile data and loop target. Balrog includes the round-over transition, position changes, and bird child-spawn metadata; the bird trajectory/frame data is still pending. Frame patches are stored as tile data, not yet animated by a viewer.

Reference sources (do not substitute other revisions' addresses or third-party ripped artwork for the local ROM):
- [SF2 World Warrior rewrite: stage actor initializer](https://github.com/dasi/sf2ww/blob/main/FistBlue/lib.c)
- [Actor state handlers](https://github.com/dasi/sf2ww/blob/main/FistBlue/actions/actions.c)
- [Native sprite assembly](https://github.com/dasi/sf2ww/blob/main/FistBlue/sprite.c)
- [CPS-1 graphics study](https://fabiensanglard.net/cps1_gfx/index.html) (Guile cockpit/tail are OBJ)
- [SF2 row scrolling](https://sf2platinum.wordpress.com/2020/10/15/row-scrolling-for-parallax-effects/)
- [SF2 ROM lineage](https://github.com/ROMArchaeology/sf2-lineage)
- [Arcade sprite sheet comparison](https://www.spriters-resource.com/arcade/streetfighter2/)

Next: complete native actor/image coverage, including all animation types (scroll patches, OBJ clips, child actors, interactive props), then camera/row-scroll composition and a state-selectable stage/character viewer. Validate completeness against the original ROM and use ripped images as visual comparisons only.

## Preserve native image formats

Animation patch rectangles are not necessarily transparent character sprites. Never use a palette mask or guessed background restoration to convert mixed background-bearing art into standalone actors. Preserve the original ROM pixels and the native rendering operation.

Dhalsim rear elephants (Scroll 2): the original 7×7 tile patches include architectural pixels. Keep the complete resting map intact. Export `native_fight_NNN.png` and `native_round_over_NNN.png` as exact 112×112 replacement patches, and `initial.png` / `fight_NNN.png` / `round_over_NNN.png` as full 192×128 regions containing the complete elephants and their original temple context. Each frame has a native position, duration, tile writes and replacement rectangle. Apply via RGBA replacement, not alpha blend. This is an independent animated background region, not a static actor or a cleanly isolated sprite. The front elephants (Scroll 3) occupy a transparent plane and are exported as standalone transparent poses. Preserve the separate source atlases.

Reference comparison: https://www.spriters-resource.com/arcade/streetfighter2/asset/624242/ demonstrates the mixed rear patches and isolated front elephants. Match the local HF ROM rather than substitute another revision's pixels. An authored background without the rear elephants would be a separate reconstruction, not a verified ROM extraction.

For the other stages preserve original scenery and export raw native patch data until the correct format is established per actor. A native mixed animation region is valid output, not a failure of extraction. Static-only merging remains mandatory.

## Static-only scene rule (all stages)

Only positively verified stationary geometry can enter the static OBJ overlay. Native selector 19 (Guile jet) and the fixed-position selector 33 variants 0–4 are currently allowed. Selector 33 variant 5 randomizes its initial position in HF and is not merged. Interactive/breakable objects, controllers, actors that move, animate or respond to round events, and unknown objects remain separate. Never infer static behavior from the resting pose or a single frame.

The Dhalsim selector 07 controller expands four children using the native HF scroll/position tables at 0x1ED64/0x1ED68. Trumpet clips 0x1EE18, round-over clips 0x1EED0; random delay and 112-tick active interval retained. The two Scroll 2 elephants retain their original background context; the two Scroll 3 elephants are transparent independent actors. This is event-driven, not an unconditional looping animation. Original atlases remain intact.

Every stage has explicit actor classification and unresolved actor IDs in scene.json and per-stage coverage in scene_report.json. An unresolved actor can still be embedded in an original scroll layer: do NOT call that a finished clean stage. Continue the native dispatch/child-spawn/OBJ/interaction audit until every actor is resolved and compare the recomposed initial scene to the original. No manual screenshots or guessed hidden backgrounds.

## Editable scene contract

Never bake moving people, fighters, animals, or state-dependent objects into final scenery. Preserve their own transparent images, original frame durations, event transitions, and native anchors. Static OBJ geometry belongs in the scene at the correct native position, while remaining separately editable. No scaling of characters or gameplay geometry when adding height to the stage. Keep the floor fixed and extend upward. Native viewport 384×224; native stage camera range 256..640 X, 0..16 Y, ground plane 40 Y-up. Each stage's actual initial scroll coordinates and layer order are read from the ROM. Export the full 1024×512 native block atlases as immutable references, plus:

- `scenery_scroll1/2/3.png`: source maps with only verified independently transparent actors detached; mixed animation regions and unresolved layers preserved.
- `static_objects.png`: native-coordinate static OBJ overlay; individual source PNGs retained.
- `actors/NNN/initial.png`: original actor pixels, with position in scene.json; fight and round-over frame PNGs/manifests preserve native tile writes and anchors.
- `scene.json`: editable scene registration, camera/ground metadata, object placement, explicit unresolved actor status.
- `stages/scene_report.json`: measured export coverage.

Preserve mixed native animation regions without inventing concealed scenery or removing their background pixels. Do not fabricate hidden artwork, erase unmatched scenery, or flatten actors into background. Row scroll, exact native layer priority/occlusion, other OBJ actor clips, and fighter action tables still require verification. Extended height is authoring space, not an assertion that the ROM contains extra scenery. No gameplay or capture is required.

## Optional runtime reference capture

ROM: `F:\xmvsf-recomp\rom\sf2hf.zip` (local only). Use the same UCRT64 toolchain as the existing project.

```powershell
Set-Location F:\xmvsf-recomp
git pull --ff-only
# Only if the donor has not already been copied:
powershell -ExecutionPolicy Bypass -File .\cps1_extractor\COPY_FBNEO.ps1
.\cps1_extractor\BUILD.bat
.\cps1_extractor\RUN.bat
```

The default donor is `F:\dev\FBNeo`. Use `-Donor <path>` if that is not the source checkout. The importer copies tracked source/build inputs including tracked local edits, excluding ROM archives, saves, Git metadata and build outputs. Do not rerun it over an instrumented donor unless refreshing the source intentionally. BUILD installs an idempotent capture hook in the isolated copy; no stable tree edits or GitHub Actions. If the donor differs from the known renderer layout, the installer refuses rather than guessing.

Enter a match. From a second PowerShell window in the repository root:

```powershell
.\cps1_extractor\CAPTURE.bat
.\cps1_extractor\EXPORT.bat
```

Use 32-bit video. Wait for the new shot directory's STATUS.txt to read COMPLETE before exporting. CAPTURE requests one frame via START.flag; repeat at different camera positions. EXPORT converts all completed shots without external Python packages.

Each `captures/shot_NNNN/` contains native and background-composite PNGs, isolated Scroll 1/2/3 and object PNGs with alpha, raw RGBA, video RAM (including live tilemaps and row-scroll tables), the effective native palette, and frame metadata. The shared `captures/graphics.bin` is FBNeo's decoded graphics buffer. Keep captures and ROMs local.

## Extraction architecture

1. Establish exact native viewport parity and layer separation. The object pass still includes fighters, HUD objects and stage sprites; the background pass is scroll scenery only, not a complete clean stage.
2. Decode all live tilemap entries against the SF2HF graphics mapper and effective palette, including offscreen tiles. Verify against captured native pixels. Preserve flips, row scroll and priority.
3. Track camera movement and animated object/tile changes, distinguish environmental objects from actors, then export world-space stage layers and their parallax/animation metadata.
4. Trace the ROM's map streaming/loading routines if viewport traversal does not expose complete maps.

No CPS-2-specific rendering assumptions in the capture hook. Start with whichever stage is easiest to reach and compare the native and isolated images before automating traversal. Local Windows build and actual ROM capture must be verified; they cannot be run from the remote source editor.
