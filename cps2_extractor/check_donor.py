"""Read-only donor checks; the only output is a local hook-cache signature."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

def normalized(path):
    return path.read_bytes().replace(b"\r\n", b"\n")

def run(*args):
    return subprocess.check_output(args, text=True, errors="replace", stderr=subprocess.STDOUT)

def write_if_changed(path, content):
    if not path.exists() or path.read_bytes() != content:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)

def prepare_donor_frontend(donor, runtime):
    # Use the source and headers belonging to the already compiled donor.
    # Never compile an old frontend against the newer XMVSF shared headers.
    original = donor / "src/burner/sdl/run.cpp"
    raw = normalized(original)
    text = raw.decode("utf-8", errors="surrogateescape")
    if "CPS2ExtractToggle" in text:
        raise ValueError("Donor frontend already contains a CPS2 hook; use an unmodified donor")
    # Intercept F9 immediately after the main event poll, before menu handlers
    # or the donor's existing QuickState/replay shortcuts can consume it.
    pattern = r"(\bwhile\s*\(\s*SDL_PollEvent\s*\(\s*&event\s*\)\s*\)\s*\{)"
    if len(re.findall(pattern, text)) != 1:
        raise ValueError("Donor main SDL event loop is not uniquely identifiable")
    hook = """
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F9) {
                if (event.key.repeat) continue;
                if (CPS2ExtractToggle()) continue;
            }
"""
    # The old XMVSF donor calls game-specific RAM/audio hooks on every
    # game. Disable that post-frame block in both CPS2 extractor games.
    guard = r"if\s*\(\s*!bPause\s*\)\s*\{(?=\s*xm14ApplyTrainingCheats\s*\()"
    if len(re.findall(guard, text)) != 1:
        raise ValueError("Cannot uniquely isolate donor XMVSF post-frame hooks")
    text = re.sub(guard, "if (!bPause && !std::getenv(\"CPS2_CAPTURE_DIR\")) {", text, count=1)
    text = "#include <cstdlib>\nextern bool CPS2ExtractToggle();\n" + re.sub(
        pattern, lambda m: m.group(0) + hook, text, count=1)
    write_if_changed(runtime / "donor_run.cpp",
                     text.encode("utf-8", errors="surrogateescape"))
    return hashlib.sha256(raw).hexdigest()

def main():
    donor = Path(sys.argv[1]).resolve()
    runtime = Path(sys.argv[2]).resolve()
    source = Path(__file__).resolve().parent.parent / "cps1_extractor" / "FBNeo"
    required = [
        "obj/drivers.o", "obj/burn/drv/capcom/cps_obj.o",
        "obj/burn/drv/capcom/cps_pal.o", "obj/burn/drv/capcom/cps_mem.o",
        "obj/burner/sdl/main.o", "obj/cpu/m68k/m68kcpu.o", "obj/cpu/m68k/m68kops.o",
    ]
    for rel in required:
        p = donor / rel
        if not p.is_file() or p.stat().st_size == 0:
            raise ValueError(f"Donor missing or empty: {p}")
    # Compare the actual ABI headers and the native sprite exporter source.
    # The extractor's three hook translation units are intentionally different.
    abi = ["src/burn/drv/capcom/cps.h", "src/burn/burn.h",
           "src/burn/burnint.h", "src/burner/burner.h",
           "src/burn/drv/capcom/cps_obj.cpp", "makefile.burn_rules"]
    hashes = {}
    for rel in abi:
        expected = normalized(source / rel)
        actual = normalized(donor / rel)
        if expected != actual:
            raise ValueError(f"Donor source mismatch: {rel}; refusing to mix incompatible trees")
        hashes[rel] = hashlib.sha256(actual).hexdigest()
    obj = donor / "obj/burn/drv/capcom/cps_obj.o"
    fmt = run("objdump", "-f", str(obj))
    if "x86-64" not in fmt.lower():
        raise ValueError("Donor object is not x86-64")
    symbols = run("nm", "-C", "--defined-only", str(obj))
    for symbol in ("XM44WriteBufferedSprites", "XM47ResetCapturedTiles", "XM47WriteSpriteTiles"):
        if not re.search(r"\b" + symbol + r"\(", symbols):
            raise ValueError(f"Cached CPS object lacks {symbol}; donor is incompatible")
    pal = run("nm", "-C", "--defined-only", str(donor / "obj/burn/drv/capcom/cps_pal.o"))
    if not re.search(r"\bCpsPalConsumeRestoredCache\(", pal):
        raise ValueError("Cached palette object lacks CpsPalConsumeRestoredCache")
    drivers = run("nm", "-g", "--defined-only", str(donor / "obj/drivers.o"))
    for symbol in ("BurnDrvCpsMshvsf", "BurnDrvCpsXmvsf"):
        if not re.search(r"\b" + symbol + r"\b", drivers):
            raise ValueError(f"Driver aggregate lacks {symbol}")
    compiler = run("gcc", "-dumpmachine").strip()
    if "x86_64" not in compiler or "mingw" not in compiler:
        raise ValueError(f"Expected UCRT64 Windows compiler, got {compiler}")
    prepare_donor_frontend(donor, runtime)
    signature = json.dumps({
        "donor": str(donor), "compiler": compiler,
        "version": run("gcc", "-dumpfullversion").strip(), "abi": hashes,
    }, sort_keys=True) + "\n"
    runtime.mkdir(parents=True, exist_ok=True)
    out = runtime / "donor.signature"
    if not out.exists() or out.read_text(encoding="utf-8") != signature:
        out.write_text(signature, encoding="utf-8")
    print("CPS2: donor ABI, sprite capture symbols and both CPS2 drivers verified.", flush=True)
    print("CPS2: prepared F9 hook using the original donor frontend and headers.", flush=True)

if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"CPS2 donor check failed: {exc}", file=sys.stderr, flush=True)
        sys.exit(1)
