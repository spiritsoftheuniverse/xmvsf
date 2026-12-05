"""Create three source overlays from the exact working MVC/XMVSF donor.
Never modify the original donor checkout, source, objects or executable.
"""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
UNITS = ("burn/drv/capcom/cps_draw", "burn/drv/capcom/cps_run", "burner/sdl/run")

def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()

def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = content.encode("utf-8", errors="surrogateescape")
    if not path.is_file() or path.read_bytes() != data:
        path.write_bytes(data)

def read(path):
    return path.read_bytes().decode("utf-8", errors="surrogateescape").replace("\r\n", "\n")

def insert(text, pattern, addition, label, before=False):
    matches = list(re.finditer(pattern, text, re.M))
    if len(matches) != 1:
        raise ValueError(f"{label}: expected one anchor, found {len(matches)}")
    m = matches[0]
    pos = m.start() if before else m.end()
    return text[:pos] + addition + text[pos:]

def quoted_header(name):
    return '#include "' + (ROOT / name).as_posix() + '"\n'

def patch_draw(text):
    for symbol in ("XM44WriteBufferedSprites", "XM47ResetCapturedTiles", "XM47WriteSpriteTiles"):
        if symbol not in text:
            raise ValueError("Original MVC capture declaration missing: " + symbol)
    if "CPS2ExtractToggle" in text:
        raise ValueError("Donor already contains CPS2 extractor modifications")
    return text + "\n" + quoted_header("cps2_capture.h") + """
bool CPS2ExtractToggle() { return cps2_extract::toggle(); }
void CPS2ExtractStop() { cps2_extract::stop(); }
void CPS2ExtractFrame(bool drawn) { cps2_extract::capture(drawn); }
"""

def patch_run(text):
    text = insert(text, r'^INT32\s+CpsRunExit\s*\(\s*\)\s*\{',
                  "\n    CPS2ExtractStop();", "driver exit")
    start = re.search(r'^INT32\s+Cps2Frame\s*\(\s*\)\s*\{', text, re.M)
    if not start:
        raise ValueError("Cps2Frame not found")
    head, body = text[:start.start()], text[start.start():]
    body = insert(body, r'SekSetCyclesScanline\(nCpsCycles\s*/\s*nCpsNumScanlines\);',
                  "\n    cps2_extract::practiceBeforeFrame();", "native practice hook")
    body = insert(body, r'^[ \t]*LatchCpsFrg\(\);',
                  "    CPS2ExtractFrame(pBurnDraw != NULL);\n", "native frame capture", before=True)
    body = insert(body, r'if\s*\(!Cps2DisableQSnd\)\s*QsndEndFrame\(\);',
                  "\n    CPS2StartupTrace();", "native startup observer")
    # No reset hooks, no changes to reset vectors, ROM, cipher or CPU core.
    return ('extern void CPS2ExtractStop();\nextern void CPS2ExtractFrame(bool);\n'
            + head + quoted_header("cps2_practice.h")
            + quoted_header("proven_startup.h") + "\n" + body)

def patch_frontend(text):
    return ("#include <cstdlib>\nextern bool CPS2ExtractToggle();\n" +
            insert(text, r'\bwhile\s*\(\s*SDL_PollEvent\s*\(\s*&event\s*\)\s*\)\s*\{',
                   """
            // Capture before the old F9 replay/save shortcuts consume it.
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F9 &&
                bDrvOkay && std::getenv("CPS2_CAPTURE_DIR")) {
                if (!event.key.repeat && CPS2ExtractToggle()) continue;
                if (event.key.repeat) continue;
            }
""", "main SDL event poll"))

def prepare(donor, exe, out):
    original_exe = donor / "fbneo.exe"
    link_map = donor / "obj/xm8635_link.map"
    if not exe.is_file() or not original_exe.is_file() or not link_map.is_file():
        raise ValueError("Need working TEST executable, donor fbneo.exe and original linker map")
    if sha(exe) != sha(original_exe):
        raise ValueError("Working TEST and donor fbneo.exe differ; do not mix caches. Select the TEST built by this donor.")
    loads = re.findall(r'^LOAD\s+(obj/[A-Za-z0-9_./+-]+\.o)\s*$', read(link_map), re.M)
    if len(loads) < 100 or len(set(loads)) != len(loads):
        raise ValueError("Original linker map is incomplete or ambiguous")
    replacements = {f"obj/{unit}.o": unit for unit in UNITS}
    required = set(replacements) | {"obj/drivers.o", "obj/burner/sdl/main.o",
        "obj/burn/drv/capcom/cps_obj.o", "obj/cpu/m68k/m68kcpu.o", "obj/cpu/m68k/m68kops.o"}
    if not required.issubset(loads):
        raise ValueError("Original linker map missing " + ", ".join(sorted(required - set(loads))))
    for item in loads:
        path = donor / item
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing or empty original link input: {path}")
        if path.stat().st_mtime > link_map.stat().st_mtime + 2:
            raise ValueError(f"Object newer than original link map: {path}")
    if link_map.stat().st_mtime + 2 < original_exe.stat().st_mtime:
        state = donor / "../../../test/build_cache/last_success.tsv"
        if not state.is_file() or sha(exe) not in read(state):
            raise ValueError("Original linker map predates the executable and no matching build receipt exists")
    # Source-specific link symbols must exist in the original MVC object.
    symbols = subprocess.check_output(["nm", "-C", "--defined-only",
        str(donor / "obj/burn/drv/capcom/cps_obj.o")], text=True, errors="replace")
    for symbol in ("XM44WriteBufferedSprites", "XM47ResetCapturedTiles", "XM47WriteSpriteTiles"):
        if not re.search(r"\b" + symbol + r"\(", symbols):
            raise ValueError("Original MVC object missing " + symbol)
    source = donor / "src"
    patches = (patch_draw, patch_run, patch_frontend)
    for unit, patch in zip(UNITS, patches):
        text = read(source / (unit + ".cpp"))
        write(out / "src" / (unit + ".cpp"), patch(text))
        (out / "obj" / unit).parent.mkdir(parents=True, exist_ok=True)
    response = [((out / "obj" / (replacements[item]+".o")).as_posix()
                 if item in replacements else item) for item in loads]
    write(out / "link.rsp", "\n".join('"' + item + '"' for item in response) + "\n")
    identity = {"donor": donor.as_posix(), "exe_sha256": sha(exe),
                "map_sha256": sha(link_map), "makefile_sha256": sha(donor/"makefile.sdl2"),
                "compiler": subprocess.check_output(["gcc","--version"],text=True).splitlines()[0]}
    write(out / "donor.signature", json.dumps(identity, sort_keys=True) + "\n")
    print(f"Proven donor verified: {exe.name}; {len(loads)-3} original link objects, three isolated replacements.", flush=True)

if __name__ == "__main__":
    try:
        prepare(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), ROOT/"runtime"/"proven")
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"Proven donor preflight failed: {exc}", file=sys.stderr)
        sys.exit(1)
