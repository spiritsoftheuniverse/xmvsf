from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / "recomp/games/xmvsf/src"
old = root / "dev/stable/buildtree/src/burner/sdl"
original = (old / "xmvsf_stage30_frame_data.h").read_text()
# Recomp now has a targeted fix to the original event engine: multi-window
# collision evidence. Retain the original motion/clock/attribution entry points.
engine = (src / "frame_data_original.h").read_text()
for anchor in ("void recordContacts(", "void recordWallTicks(", "void onFrame(",
               "static inline bool xm30VisualHeld(", "static inline XM30FloatPose xm30FloatPose("):
    assert anchor in original and anchor in engine
assert "activeBits[64]" in engine and "xm30MarkActive(e,frame)" in engine
assert "Keep ownership through genuine inactive gaps." in engine
pane = (root / "recomp/port/xmvsf_frame_pane.h").read_text()
assert "xm30ActiveAt(e,native)" in pane
assert "if(held)tick(x+w,y+MOVE_Y,BAR_H,109,116,128);" in pane
assert "tick(x,y+HIT_Y,2,255,126,126)" not in pane
capture = (src / "frame_data_capture.h").read_text()
assert "c.Read(" not in capture and "c.Write(" not in capture
assert "c.ram[a-0xff0000u]" in capture and "c.rom[a]" in capture
assert "base=point" in capture and "b(c,point+0x220)&1u" in capture
assert "if(!id||(id&0x8000))continue;" in capture
assert "sample.projectileHits[n]=attack" in capture
game = (src / "game.cpp").read_text()
assert game.index("xmvsf_frames::Before(machine);") > game.index("ChoosingLayoutBeforeCpu(machine);")
assert game.index("xmvsf_frames::After(machine);") < game.index("xmvsf_dizzy::After(machine);")
menu = (root / "recomp/port/xmvsf_training_menu.h").read_text()
assert 'case 9:toggle("xmvsf_training_frame_data")' in menu
assert "DISPLAY DATA" not in menu and "DrawData(" not in menu
assert "xmvsf_training_display" not in (src / "training.cpp").read_text()
front = (root / "recomp/port/frontend_sdl.cpp").read_text()
assert "framePaneReserved" in front and "initialPane" in front
assert "paneTransition" not in front and "framePaneSized" not in front
assert "trainingMenu.DrawData" not in front
assert "xmvsf_training_display" not in front
assert "d.ownFramePresentation = true" in (src / "training.cpp").read_text()
assert "if(!d.ownFramePresentation)" in (root / "recomp/fight/session.cpp").read_text()
gpp = shutil.which("g++")
assert gpp, "UCRT64 g++ required"
with tempfile.TemporaryDirectory(prefix="xmvsf_frame_data_") as d:
    exe = Path(d) / "frame_data.exe"
    subprocess.run([gpp, "-std=c++20", "-Wall", "-Wextra",
                    str(root / "recomp_port/tests/test_original_frame_data.cpp"),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
