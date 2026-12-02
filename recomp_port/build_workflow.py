#!/usr/bin/env python3
"""Explicit maintenance for the checked-in XMVSF recomp baseline."""
from pathlib import Path
import subprocess
import sys
import time

PORT = Path(__file__).resolve().parent
ROOT = PORT.parent
RECOMP = ROOT / "recomp"

INSTALLERS = (
    "apply_menu.py",
    "apply_classic_renderer.py",
    "apply_textured_menu.py",
    "apply_options.py",
    "apply_pad_owners.py",
    "apply_stage_picker.py",
)
REGRESSION_TESTS = (
    "tests/test_version_guard.py",
    "tests/test_native_capture.py",
    "tests/test_textured_menu.py",
    "tests/test_sf2fontlarge.py",
    "tests/test_csbackground_fdb.py",
    "tests/test_character_select_grid.py",
    "tests/test_original_frame_data.py",
    "tests/test_menu_film.py",
    "tests/test_logo_intro.py",
    "tests/test_capture_lifecycle.py",
    "tests/test_pad_owners_preflight.py",
    "tests/test_pad_owners.py",
    "tests/test_options.py",
    "tests/test_stage_picker.py",
    "tests/test_training_entry.py",
    "tests/test_select_reveal.py",
    "tests/test_fight_voice_entry.py",
    "tests/test_p2_early_takeover.py",
    "tests/test_p2_selector_gap.py",
    "tests/test_f10_m68k_capture.py",
    "tests/test_f10_status.py",
    "tests/test_vs_hud_shock.py",
    "tests/test_akuma_native.py",
)

# These headers are deliberately mirrored for historical installers/tests.
# The ordinary build compiles the committed recomp/port tree directly.
MIRRORS = (
    "xmvsf_home.h", "xmvsf_menu_audio.h", "xmvsf_window.h",
    "xmvsf_intro_timeline.h", "xmvsf_palette_fx.h", "xmvsf_ii_strikes.h",
    "xmvsf_menu_textures.h", "xmvsf_menu_film.h", "xmvsf_film_edge_dither.h",
    "xmvsf_native_capture.h", "xmvsf_options.h", "xmvsf_capture_lifecycle.h",
    "xmvsf_pad_owners.h", "xmvsf_stage_picker.h",
)

def check_mirrors():
    mismatches = [
        name for name in MIRRORS
        if (PORT / name).read_bytes() != (RECOMP / "port" / name).read_bytes()
    ]
    if mismatches:
        raise SystemExit("Integration copies differ; inspect and reconcile explicitly: "
                         + ", ".join(mismatches))

def main():
    if len(sys.argv) != 2 or sys.argv[1] not in ("repair", "check"):
        raise SystemExit("Usage: build_workflow.py check | repair")
    mode = sys.argv[1]
    if mode == "check":
        check_mirrors()
    steps = INSTALLERS if mode == "repair" else REGRESSION_TESTS
    failures = []
    started = time.monotonic()
    for index, name in enumerate(steps, 1):
        print(f"[{index}/{len(steps)}] {name}", flush=True)
        start = time.monotonic()
        result = subprocess.run([sys.executable, str(PORT / name)], cwd=RECOMP)
        print(f"{name}: {'PASS' if not result.returncode else 'FAIL'} "
              f"({time.monotonic() - start:.1f}s)", flush=True)
        if result.returncode:
            failures.append(name)
            if mode == "repair":
                break  # Never run later installers over a failed migration.
    if mode == "repair" and not failures:
        check_mirrors()
    print(f"{mode}: {len(failures)} failure(s); {time.monotonic() - started:.1f}s", flush=True)
    if failures:
        print("Failed: " + ", ".join(failures), flush=True)
        return 1
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
