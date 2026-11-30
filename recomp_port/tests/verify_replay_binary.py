#!/usr/bin/env python3
"""Fail before launch if the executable predates the exclusive F9 route."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[2]
exe = root / "recomp/build/xmvsf/xmvsf.exe"
marker = b"XMVSF F9_REPLAY_EXCLUSIVE_V3 READY"
if not exe.is_file():
    sys.exit("F9 replay: executable missing; build first.")
with exe.open("rb") as f:
    tail = b""
    while chunk := f.read(1024 * 1024):
        block = tail + chunk
        if marker in block:
            print("F9 replay: current executable fingerprint PASS")
            break
        tail = block[-len(marker):]
    else:
        sys.exit("F9 replay: stale executable. Run RECOMP_BUILD.bat successfully before launching.")
