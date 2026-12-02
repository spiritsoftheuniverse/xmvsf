# CPS-1 extractor

Dedicated workspace for runtime-assisted CPS-1 level extraction, separate from the XMVSF recomp frontend and its stable FBNeo tree.

## Local donor setup (Windows)

```powershell
.\cps1_extractor\COPY_FBNEO.ps1
```

The default donor is `F:\dev\FBNeo`. Override with `-Donor <path>` if needed. The script copies tracked source/build inputs from the donor's working tree into `cps1_extractor/FBNeo/`, including tracked local edits. It does not copy ROM archives, saves, build outputs, or Git metadata. Keep ROMs local. Preserve FBNeo license notices.

## Architecture

Use the original FBNeo CPS-1 driver and renderer to capture decoded tile IDs and indexed pixels, live tile maps, palettes, scroll/row-scroll registers, layer priority, and objects. Reconstruct world-space transparent layers from that evidence. Do not import XMVSF-specific CPS-2 assumptions or modify the existing stable build tree. Start with a known stage and verify pixel parity against native FBNeo output before automating level traversal.

Build and test locally. No GitHub Actions. This folder is scaffolding; the extractor itself has not yet been implemented.
