#!/usr/bin/env python3
"""Exercise the native Akuma controller with synthetic big-endian ROM/RAM."""
from pathlib import Path
import shutil
import subprocess
import tempfile

def main():
    compiler = shutil.which("g++")
    assert compiler, "UCRT64 g++ is required"
    source = Path(__file__).with_suffix(".cpp")
    with tempfile.TemporaryDirectory(prefix="xmvsf_akuma_") as temp:
        exe = Path(temp) / "akuma.exe"
        subprocess.run([compiler, "-std=c++20", str(source), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)

if __name__ == "__main__":
    main()
