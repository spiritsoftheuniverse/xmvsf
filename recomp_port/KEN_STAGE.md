# Ken Harbor (custom stage 11)

The seven authored kenstage_scroll1..7 PNGs are discovered under _art or the 04_Ken extractor export directory (also accepts kenstage_1..7). They were not tracked when the renderer was implemented. Missing/ambiguous authored PNGs fail with a diagnostic; raw three-scroll atlas is not substituted. The stage uses 11_ken.png and kenstage.ogg.

Right anchor at max camera X for every layer, zero bottom padding. Scroll2 and 3 are full camera rate. Draw order 7 through 2, then world OBJ, then scroll1 chains, then authored HUD/HC gauges. Front scroll1 rate 118%, rear scroll4/5/6 share 52% horizontal camera motion to prevent seams opening between water pieces and the rear boat, clouds 15%. Scroll5 retains independent vertical bob. Boat 3 dips 0..5px in a 240-frame cosine cycle; boat 5 uses 330 frames. All registered patches inherit parent X/Y/bob automatically. Cloud drift 0.14px/frame to right, periodic multiscale curl field with stronger deformation at locally darker edges, nearest-neighbor sampling. These rates and periods are initial presentation defaults.

Native mixed RGBA actor 005 (US flag) attaches to scroll5; 006..012 attach to scroll3. Runtime registration searches the authored layer for distinctive native frame pixels and verifies opaque match; ambiguous or low-confidence registrations are skipped and logged. Only matching original pixels can be replaced. Native fight and round-over scripts retained, victory accelerated 3x, including training KO. No guessed static prop placements or unresolved breakable objects. Actual edited art and actor registration must be validated locally. Camera limit derives from tallest authored canvas; no guest camera or collision writes.

Cloud horizontal repeat uses the nontransparent X bounds of scroll7 rather than its padded canvas. Drift, curl periodicity and all source sampling use the same repeat width; Y and interior alpha remain unchanged.

Scroll1 chains are shifted left by half their visible horizontal artwork span, excluding transparent canvas margins. Their parallax and post-fighter/pre-HUD draw order remain unchanged.

The left boat (scroll3) shifts left only as far as needed to hide its cut edge two pixels past the left camera limit, with all parent actors retained. Water scroll4/6 use synchronized nearest-neighbor ripple displacement (approximately 2px horizontal, 1px vertical), limited to native blue-purple pixels; alpha, boats and nonwater scenery remain unchanged. Edited art was still untracked during implementation, so verify the actual cut edge and water mask locally.
