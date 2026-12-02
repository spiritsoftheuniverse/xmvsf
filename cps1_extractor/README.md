# CPS-1 extractor — SF2 Hyper Fighting

Dedicated local FBNeo workspace, independent of XMVSF recomp and its stable FBNeo tree.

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

## Pixel ownership, not tile ownership

Animation patch rectangles are not actor silhouettes. A native scroll tile can contain an elephant AND a curtain/pillar/floor, and the unchanged body can sit outside its animation patch. The original whole-tile detachment method was incorrect and is disabled for every stage. Do not re-enable it. Mixed patches now export as `raw_patch.png` and `raw_fight_*.png` / `raw_round_over_*.png`; they are research data, not actor sprites. Original scenery is preserved until pixel ownership is verified per actor. Old generated files from earlier exports may remain on disk; scene.json is authoritative for which files belong to the new scene.

Dhalsim: separate complete front elephants from the transparent Scroll 3 plane. For the rear elephants, use the native World 921209 RGB444 skin/gold ramps, bounded mirrored positions and connected silhouettes to retain the temple pixels. Reconstruct each full pose from the original map plus its native frame patch; export independent transparent PNGs with absolute layer coordinates. Recover covered temple pixels from alternate native poses or matching same-column donor tiles. `occluded_scroll2.png` explicitly marks unresolved concealed pixels in magenta. Do not treat transparent missing pixels as complete scenery. The source map and native animation records remain untouched. Verify every isolated actor visually and recompose the initial frame without changing any visible scenery.

Reference comparison: https://www.spriters-resource.com/arcade/streetfighter2/asset/624242/ shows the two isolated foreground elephants but also mixed temple/rear-elephant patches; this is an independent visual confirmation that the two layer formats need different handling. Do not substitute its alternate-revision artwork for HF ROM pixels.

Continue actor-by-actor across all twelve stages, including background restoration, before claiming clean scene completion.

## Static-only scene rule (all stages)

Only positively verified stationary geometry can enter the static OBJ overlay. Native selector 19 (Guile jet) and the fixed-position selector 33 variants 0–4 are currently allowed. Selector 33 variant 5 randomizes its initial position in HF and is not merged. Interactive/breakable objects, controllers, actors that move, animate or respond to round events, and unknown objects remain separate. Never infer static behavior from the resting pose or a single frame.

The Dhalsim selector 07 controller expands four children using the native HF scroll/position tables at 0x1ED64/0x1ED68. Trumpet clips 0x1EE18, round-over clips 0x1EED0; random delay and 112-tick active interval retained. The two Scroll 2 and two Scroll 3 resting elephant poses are separated using pixel ownership, not whole tile matches. This is event-driven, not an unconditional looping animation. Original atlases remain intact.

Every stage has explicit actor classification and unresolved actor IDs in scene.json and per-stage coverage in scene_report.json. An unresolved actor can still be embedded in an original scroll layer: do NOT call that a finished clean stage. Continue the native dispatch/child-spawn/OBJ/interaction audit until every actor is resolved and compare the recomposed initial scene to the original. No manual screenshots or guessed hidden backgrounds.

## Editable scene contract

Never bake moving people, fighters, animals, or state-dependent objects into final scenery. Preserve their own transparent images, original frame durations, event transitions, and native anchors. Static OBJ geometry belongs in the scene at the correct native position, while remaining separately editable. No scaling of characters or gameplay geometry when adding height to the stage. Keep the floor fixed and extend upward. Native viewport 384×224; native stage camera range 256..640 X, 0..16 Y, ground plane 40 Y-up. Each stage's actual initial scroll coordinates and layer order are read from the ROM. Export the full 1024×512 native block atlases as immutable references, plus:

- `scenery_scroll1/2/3.png`: source maps with only pixel-audited actor silhouettes detached; unresolved layers preserved.
- `static_objects.png`: native-coordinate static OBJ overlay; individual source PNGs retained.
- `actors/NNN/initial.png`: original actor pixels, with position in scene.json; fight and round-over frame PNGs/manifests preserve native tile writes and anchors.
- `scene.json`: editable scene registration, camera/ground metadata, object placement, explicit unresolved actor status.
- `stages/scene_report.json`: measured export coverage.

The actor detachment preserves visible background pixels; genuinely concealed pixels lacking native evidence are marked by an occlusion mask. Do not fabricate hidden artwork, erase unmatched scenery, or flatten actors into background. Row scroll, exact native layer priority/occlusion, other OBJ actor clips, and fighter action tables still require verification. Extended height is authoring space, not an assertion that the ROM contains extra scenery. No gameplay or capture is required.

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
