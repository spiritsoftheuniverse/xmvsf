#!/usr/bin/env python3
"""Local regression tests for the ROM-backed XMVSF Palette Studio.

Synthetic program bytes only. Does not need the user's copyrighted ROM.
Run: py -3 palette_editor\test_palette_studio.py
"""
from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile
from io import BytesIO
from unittest import mock

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("xmvsf_palette_server", HERE / "palette_studio_server.py")
assert spec and spec.loader
studio = importlib.util.module_from_spec(spec)
spec.loader.exec_module(studio)


def synthetic_program() -> bytes:
    """19 safe palette pointers + deterministic 0xFRGB colour words."""
    mem = bytearray(studio.ROM_SIZE)
    offset = studio.TABLE_ADDRESS - studio.PROGRAM_START
    for who in range(len(studio.CHARACTERS)):
        base = studio.PROGRAM_START + 0x20000 + who * 0xC0
        # Raw xvs.05a is word-swapped relative to recomp Program().
        pointer = base.to_bytes(4, "big")
        mem[offset + who * 4:offset + who * 4 + 4] = bytes(
            (pointer[1], pointer[0], pointer[3], pointer[2]))
        for set_no in range(2):
            for line in range(3):
                for pen in range(16):
                    word = 0xF000 | (((who + pen) & 15) << 8) | (((set_no + pen) & 15) << 4) | ((line + pen) & 15)
                    at = base - studio.PROGRAM_START + set_no * studio.SET_SIZE + line * 32 + pen * 2
                    mem[at:at + 2] = word.to_bytes(2, "little")
    return bytes(mem)


class DecoderTests(unittest.TestCase):
    def setUp(self) -> None:
        self.program = synthetic_program()
        self.originals, self.addresses = studio.decode_palettes(self.program, verify_crc=False)

    def test_exact_character_roster(self):
        self.assertEqual(len(self.originals), 19)
        self.assertEqual(studio.CHARACTERS[8], "Apocalypse")
        self.assertEqual(studio.CHARACTERS[18], "Chun-Li (Alpha)")
        self.assertEqual(studio.ORIGINAL_CRC, 0x7DB6025D)

    def test_exact_68000_addresses_and_shapes(self):
        base = studio.PROGRAM_START + 0x20000
        self.assertEqual(self.addresses[0][0][0][0], f"0x{base:06X}")
        self.assertEqual(self.addresses[0][1][2][15], f"0x{base + 0x60 + 2 * 32 + 15 * 2:06X}")
        self.assertEqual(self.addresses[18][0][0][0], f"0x{base + 18 * 0xC0:06X}")
        self.assertEqual([len(s) for s in self.originals[0]], [3, 3])
        self.assertEqual(len(self.originals[0][1][2]), 16)

    def test_rom_file_endianness_matches_recomp_loader(self):
        # The xvs.05a file stores low byte before high byte, and the
        # original recomp explicitly swaps these pairs when loading.
        source = (HERE.parent / "recomp" / "machine" / "romset.cpp").read_text(encoding="utf-8")
        self.assertIn("set.program.push_back(data[program[n].highFirst ? i : i + 1]);", source)
        self.assertIn('int.from_bytes(program[off:off + 2], "little")',
                      (HERE / "palette_studio_server.py").read_text(encoding="utf-8"))
        table = studio.TABLE_ADDRESS - studio.PROGRAM_START
        # 0x120000 is native big-endian, but on disk appears 12 00 00 00.
        self.assertEqual(self.program[table:table + 4], bytes.fromhex("12000000"))
        self.assertEqual(self.originals[0][0][0][1], "#111111")
        # The former decoder interpreted raw 12 00 00 00 as address 0x12000000.
        self.assertNotEqual(int.from_bytes(self.program[table:table + 4], "big"), 0x120000)

    def test_colour_translation_is_4bit(self):
        # For character=0, set=P, line=Body, pen=1 -> 0xF111.
        self.assertEqual(self.originals[0][0][0][1], "#111111")
        self.assertEqual(self.originals[0][1][2][15], "#FF0011")
        self.assertEqual(studio.quantized_hex(0xFABC), "#AABBCC")

    def test_wrong_crc_and_bad_pointer_are_refused(self):
        with self.assertRaises(ValueError):
            studio.decode_palettes(self.program)
        with self.assertRaises(ValueError):
            studio.extract_program(self.program)
        corrupted = bytearray(self.program)
        at = studio.TABLE_ADDRESS - studio.PROGRAM_START
        corrupted[at:at + 4] = (0x500000).to_bytes(4, "big")
        with self.assertRaises(ValueError):
            studio.decode_palettes(bytes(corrupted), verify_crc=False)

    def test_zip_rom_rejects_wrong_crc_without_writing(self):
        stream = BytesIO()
        with zipfile.ZipFile(stream, "w") as archive:
            archive.writestr("xmvsf/xvs.05a", self.program)
        with self.assertRaises(ValueError):
            studio.extract_program(stream.getvalue())

    def test_original_colors_are_immutable(self):
        reference = copy.deepcopy(self.originals)
        working = copy.deepcopy(self.originals[9])
        working[0][0][1] = "#AABBCC"
        self.assertEqual(self.originals, reference)
        self.assertNotEqual(working, reference[9])

    def test_original_png_sources_are_reference_only(self):
        # Portraits are always alongside the source-native combat frame,
        # and remain unchanged by palette edits.
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn("Portrait reference", (HERE / "palette_studio_server.py").read_text(encoding="utf-8"))
        self.assertIn("read-only source PNG", (HERE / "README.md").read_text(encoding="utf-8"))
        self.assertIn('id="portraitPreview"', html)
        self.assertIn('class="preview-pair"', html)
        self.assertIn('id="preview"', html)
        self.assertIn("kind==='sprite'||kind==='viewer'", html)
        self.assertIn("paintSprite(canvas,img,'portrait')", html)
        self.assertIn("if(kind==='portrait'&&original()&&target)", html)
        self.assertIn("function drawProfileStrip()", html)

    def test_missing_rom_does_not_disable_new_and_explains_missing_sprite(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        server = (HERE / "palette_studio_server.py").read_text(encoding="utf-8")
        # A failed auto-load must not strand the user with an inert button.
        self.assertIn("$('newProfile').disabled=false;", html)
        self.assertNotIn("newProfile').disabled=!original()", html)
        self.assertIn("state.newAfterLoad=true;", html)
        self.assertIn("if(state.newAfterLoad){state.newAfterLoad=false;makeProfile();}", html)
        self.assertIn("$('romInput').click();", html)
        self.assertIn("source_warning", html)
        self.assertIn('"source_warning": SOURCE_WARNING', server)
        # No actual Model viewer export -> visible, actionable explanation.
        self.assertIn("NO NATIVE EXAMPLE", html)
        self.assertIn("Generate 3 examples", html)
        self.assertIn("NO NATIVE EXAMPLE", html)

    def test_custom_palette_name_and_unified_bank_controls(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn('for="selectedName">Custom palette name', html)
        self.assertIn('id="selectedName" type="text"', html)
        self.assertIn("state.name=state.name.trim();", html)
        self.assertIn("stageCurrent();", html)
        self.assertIn("state.colors[0][state.line][state.pen]=hex.toUpperCase();", html)
        self.assertIn("state.colors[1][state.line][state.pen]=hex.toUpperCase();", html)
        self.assertIn("state.colors=[copy(base),copy(base)];", html)
        self.assertNotIn('id="setP"', html)
        self.assertNotIn('id="setK"', html)
        self.assertNotIn("$('setP')", html)
        self.assertNotIn("$('setK')", html)

    def test_two_originals_appear_as_read_only_dropdown_options(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn("['original','Original P · read only']", html)
        self.assertIn("['original-k','Original K · read only']", html)
        self.assertIn("state.set=mode==='original-k'?1:0", html)
        self.assertIn("state.mode==='original-k'?'Original K · read only'", html)
        self.assertIn("state.colors=[copy(base),copy(base)];state.set=0;", html)
        self.assertIn('id="profileStrip"', html)
        self.assertIn("function drawProfileStrip()", html)
        self.assertIn("fetchProfilePreviews()", html)
        self.assertIn("button.onclick=()=>openProfile(entry.id||entry.mode)", html)
        self.assertIn("paintSprite(canvas,img,image.type,{colours:entry.colours,bank:entry.bank}", html)
        self.assertNotIn('id="spriteBase"', html)
        self.assertNotIn('id="spriteStrip"', html)
        self.assertNotIn("spriteBase').onchange", html)
        self.assertNotIn('id="generateAllSprites"', html)
        self.assertIn("drawExampleTypes()", html)

    def test_drag_color_from_one_swatch_to_another_in_custom_profile(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn("function swatchDragStart(event,line,pen,button)", html)
        self.assertIn("function swatchDragOver(event,button)", html)
        self.assertIn("function swatchDrop(event,line,pen)", html)
        self.assertIn("button.classList.add('drag-source')", html)
        self.assertIn("button.classList.add('drag-target')", html)
        self.assertIn("b.draggable=editable();", html)
        self.assertIn("b.addEventListener('dragstart',ev=>swatchDragStart(ev,l,p,b))", html)
        self.assertIn("b.addEventListener('drop',ev=>swatchDrop(ev,l,p))", html)
        self.assertIn("const color=colors()[state.set][line][pen];", html)
        self.assertIn("drag.id!==state.id||drag.draftKey!==state.draftKey", html)
        self.assertIn("if(drag.line===line&&drag.pen===pen)return;", html)
        self.assertIn("state.line=line;state.pen=pen;", html)
        self.assertIn("setEdited(drag.color);", html)
        self.assertIn("hueFromSelected();renderColorInspector();", html)
        self.assertIn("if(!editable()){event.preventDefault();return}", html)
        self.assertIn("clearSwatchDrag();", html)
        self.assertIn("b.addEventListener('dragend',clearSwatchDrag)", html)
        self.assertIn("drag one color swatch onto another", html)

    def test_native_pen_map_preserves_equal_rgb_owners(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "Ryu.png"
            path.write_bytes(b"\x89PNG\r\n\x1a\n" + b"\0" * 8 + b"\0\0\0\x03\0\0\0\x01")
            sidecar = path.with_name(path.name + ".pens")
            # Two visible pixels can have equal RGB and different pen indices.
            data = b"XPEN\0\x03\0\x01" + bytes([5, 9, 255])
            sidecar.write_bytes(data)
            self.assertEqual(studio.native_pen_map(path), data)
            sidecar.write_bytes(data[:-1] + bytes([15]))
            self.assertIsNone(studio.native_pen_map(path))
            sidecar.write_bytes(data[:-1])
            self.assertIsNone(studio.native_pen_map(path))
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn("target[targetBank][owner.line][owner.pen]", html)
        self.assertIn("state.line=indexed.line;state.pen=indexed.pen;", html)
        renderer = (HERE.parent / "recomp" / "video" / "video.cpp").read_text(encoding="utf-8")
        self.assertIn("captureObjectPens[x] = priority[x] == 31 ? pens[x]", renderer)

    def test_integer_sprite_zoom_and_click_to_native_palette_swatch(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn('id="spriteZoomIn"', html)
        self.assertIn('id="spriteZoomOut"', html)
        self.assertIn('id="spriteZoomFit"', html)
        self.assertIn('id="spriteViewport"', html)
        self.assertIn("spriteZoom:0,previewPick:null", html)
        self.assertIn("state.spriteZoom=Math.max(1,Math.min(12", html)
        self.assertIn("const factor=main&&state.spriteZoom>0?state.spriteZoom:autoScale;", html)
        self.assertIn("ctx.imageSmoothingEnabled=false;", html)
        self.assertIn("max-width:none;max-height:none", html)
        self.assertIn("overflow:auto", html)
        self.assertIn("function nativePaletteMatches(color,preferredLine=0)", html)
        self.assertIn("function pickNativeSpritePixel(event)", html)
        self.assertIn("$('preview').addEventListener('click',pickNativeSpritePixel);", html)
        self.assertIn("ctx.drawImage(capture.image,-x,-y);", html)
        self.assertIn("ctx.getImageData(0,0,1,1).data", html)
        self.assertIn("const matches=nativePaletteMatches(color,capture.sprite.line||0);", html)
        self.assertIn("state.line=choice.line;state.pen=choice.pen;", html)
        self.assertIn("hueFromSelected();drawSwatches();renderColorInspector();", html)
        self.assertIn("if(!rgba[3])", html)
        self.assertIn("if(!matches.length)", html)
        self.assertIn("matches.length>1", html)
        self.assertIn("state.previewPick={image:img,sprite,who:selection};", html)
        self.assertIn("state.previewPick=null;", html)
        # Color picking inspects the original image pixel, not a recolored
        # destination pixel whose RGB may no longer exist in the ROM.
        self.assertNotIn("getImageData(x,y,1,1)", html)

    def test_native_multi_frame_row_capture_and_gallery_cyclers(self):
        model_cpp = (HERE.parent / "recomp" / "model" / "model.cpp").read_text(encoding="utf-8")
        model_header = (HERE.parent / "recomp" / "model" / "model.h").read_text(encoding="utf-8")
        main = (HERE.parent / "recomp" / "port" / "main.cpp").read_text(encoding="utf-8")
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        server = (HERE / "palette_studio_server.py").read_text(encoding="utf-8")
        self.assertIn("std::map<int,int> candidates[kMostLines];", model_cpp)
        self.assertIn("g_scan.candidates[line][g_scan.choice]", model_cpp)
        self.assertIn("std::vector<int> AnimationsForLine(int line, int maxChoices)", model_cpp)
        self.assertIn("std::vector<int> AnimationsForLine(int line, int maxChoices", model_header)
        self.assertIn("g_sampleHashes[line].count(hash)", model_cpp)
        self.assertIn("g_sampleHashes[line].insert(hash)", model_cpp)
        self.assertIn("for(const auto pixel:picture.pixels)mix(pixel);", model_cpp)
        self.assertIn("constexpr int kSamplesPerRow = 24;", main)
        self.assertIn("constexpr int kMaxChoicesPerRow = 96;", main)
        self.assertIn("for (const int choice : choices)", main)
        self.assertIn("fromThisAnimation >= 1", main)
        self.assertIn("model::ExportPaletteExamplePng(*p.machine, out, line, captured + 1)", main)
        self.assertIn("g_exportOnlyPaletteSlot = slot;", model_cpp)
        self.assertIn('Row [23](?: [0-9]{2})?', server)
        self.assertIn("def priority(file: Path) -> tuple[int, int, str]", server)
        self.assertIn("function rowSamples(line)", html)
        self.assertIn("function chooseRowSample(line,delta)", html)
        self.assertIn("state.sampleIndex[line]=next;", html)
        self.assertIn("next.textContent='▶'", html)
        self.assertIn("back.textContent='◀'", html)
        self.assertIn("counter.textContent=images.length?(index+1)+' / '+images.length:'0 / 0';", html)
        self.assertIn("state.selectedSprite=images[next];", html)

    def test_numbered_row_exports_are_discovered_in_sequence(self):
        with tempfile.TemporaryDirectory() as folder:
            old = studio.VIEWER_EXPORTS
            studio.VIEWER_EXPORTS = (Path(folder),)
            try:
                for name in ("Wolverine.png", "Wolverine Row 2.png",
                             "Wolverine Row 2 02.png", "Wolverine Row 2 10.png",
                             "Wolverine Row 3.png", "Wolverine Row 3 02.png",
                             "Wolverine Row 2 99.png", "Cyclops Row 2 02.png"):
                    (Path(folder) / name).write_bytes(b"synthetic-test-image")
                files = studio.model_viewer_exports(0)
                self.assertEqual([f.name for f in files], [
                    "Wolverine.png", "Wolverine Row 2.png",
                    "Wolverine Row 2 02.png", "Wolverine Row 2 10.png",
                    "Wolverine Row 2 99.png", "Wolverine Row 3.png",
                    "Wolverine Row 3 02.png"])
                entries = studio.sprite_list(0)
                row2 = [x for x in entries if x.get("line") == 1]
                row3 = [x for x in entries if x.get("line") == 2]
                self.assertEqual([x["sample"] for x in row2], [1, 2, 10, 99])
                self.assertEqual([x["sample"] for x in row3], [1, 2])
            finally:
                studio.VIEWER_EXPORTS = old

    def test_native_sprite_generator_calls_headless_recomp_only_on_command(self):
        server = (HERE / "palette_studio_server.py").read_text(encoding="utf-8")
        model_header = (HERE.parent / "recomp" / "model" / "model.h").read_text(encoding="utf-8")
        model_cpp = (HERE.parent / "recomp" / "model" / "model.cpp").read_text(encoding="utf-8")
        main = (HERE.parent / "recomp" / "port" / "main.cpp").read_text(encoding="utf-8")
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn('bool ExportStandingPng(const std::string &folder);', model_header)
        self.assertIn('bool ExportStandingPng(const std::string &folder) {', model_cpp)
        self.assertIn('Cut({frame}, g_modelWidth, Video::kHeight', model_cpp)
        self.assertIn('image_files::WritePng(target, pictures[0], 1)', model_cpp)
        self.assertIn("model::ExportStandingPng(out)", main)
        self.assertIn("model::Scan(*p.machine)", main)
        self.assertIn("model::AnimationForLine(1)", main)
        self.assertIn("model::AnimationForLine(2)", main)
        self.assertIn("model::AnimationShown() == choice", main)
        self.assertIn("model::ExportPaletteExamplePng(*p.machine, out, line, captured + 1)", main)
        self.assertIn("model::AnimationsForLine(line, kMaxChoicesPerRow)", main)
        self.assertIn("model::ResetPaletteExampleSamples()", main)
        self.assertIn("model::IncludeDetachedObjectsForSamples(true)", main)
        self.assertIn("model::IncludeDetachedObjectsForSamples(false)", main)
        self.assertIn("g_d.nearestOnly && !g_includeDetachedSamples", model_cpp)
        self.assertIn("bool ExportPaletteExamplePng(Machine &machine", model_header)
        self.assertIn("CountLines(machine, counts);", model_cpp)
        self.assertIn('" Row %d.png"', model_cpp)
        self.assertIn('" Row %d %02d.png"', model_cpp)
        self.assertIn('--palette-sprites N', main)
        self.assertIn('std::strcmp(c.name, "model_start")', main)
        self.assertIn('model::CharacterNumber() == character', main)
        self.assertIn('creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)', server)
        self.assertIn('route == "/api/capture"', server)
        self.assertIn('route == "/api/capture-status"', server)
        self.assertIn("ROOT / \"recomp\" / \"exports\" / \"palette_studio\"", server)
        self.assertIn('id="generateExamples"', html)
        self.assertNotIn('id="generateSprite"', html)
        self.assertNotIn('id="generateAllSprites"', html)
        self.assertIn('function startCapture(who)', html)
        self.assertIn("if(kind==='portrait'&&original()&&target)", html)
        self.assertIn("drawProfileStrip();drawExampleTypes();drawPreview();drawPortrait();", html)

    def test_secondary_rows_are_native_oam_objects_not_whole_attack_poses(self):
        model_cpp = (HERE.parent / "recomp" / "model" / "model.cpp").read_text(encoding="utf-8")
        main = (HERE.parent / "recomp" / "port" / "main.cpp").read_text(encoding="utf-8")
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        body = model_cpp.split("bool ExportPaletteExamplePng(", 1)[1].split("bool Changed()", 1)[0]
        native = model_cpp.split("bool DrawModel(", 1)[1].split("void Compose(", 1)[0]
        # Old bug: g_model was the ENTIRE fighter whenever a secondary
        # palette slot was present in an attack. Native OAM now filters it.
        self.assertIn("g_exportOnlyPaletteSlot = slot;", body)
        self.assertIn("const bool ink = DrawModel(machine, isolated, &indices);", body)
        self.assertIn("g_exportOnlyPaletteSlot = -1;", body)
        self.assertIn("frame.pixels = std::move(isolated);", body)
        self.assertNotIn("frame.pixels = g_model;", body)
        self.assertIn("(attributes & 0x1Fu) != static_cast<unsigned>(g_exportOnlyPaletteSlot)", native)
        self.assertIn("if (!ink) return false;", body)
        self.assertIn('" Row %d.png"', body)
        self.assertIn('" Row %d %02d.png"', body)
        self.assertIn("Palette Studio Row %d: %s", main)
        self.assertIn("['Body / Character', 'Palette row 2 · secondary', 'Palette row 3 · secondary']", html)
        self.assertNotIn("Effect A", html)
        self.assertNotIn("Effect B", html)

    def test_native_runtime_uses_same_ucrt64_path_as_game_launcher(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder) / "ucrt64"
            bin_dir = root / "bin"
            usr_dir = Path(folder) / "usr" / "bin"
            bin_dir.mkdir(parents=True)
            usr_dir.mkdir(parents=True)
            (bin_dir / "libgcc_s_seh-1.dll").write_bytes(b"synthetic test DLL")
            original = {"PATH": r"C:\Windows\System32"}
            result = studio.native_runtime_environment(
                windows=True, ucrt_root=root, base_env=original)
            self.assertEqual(result["MSYSTEM"], "UCRT64")
            self.assertEqual(result["PATH"].split(";"),
                             [str(bin_dir), str(usr_dir), original["PATH"]])
            self.assertEqual(original, {"PATH": r"C:\Windows\System32"})
            self.assertEqual(
                studio.native_runtime_environment(
                    windows=False, ucrt_root=root, base_env=original), original)

    def test_native_runtime_missing_libgcc_fails_without_deleting_old_exports(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder) / "ucrt64"
            (root / "bin").mkdir(parents=True)
            with self.assertRaisesRegex(OSError, "libgcc_s_seh-1.dll"):
                studio.native_runtime_environment(
                    windows=True, ucrt_root=root, base_env={"PATH": "original"})
            old_root, old_job = studio.ROOT, studio.CAPTURE_JOB.copy()
            studio.ROOT = Path(folder)
            exports = studio.ROOT / "recomp" / "exports" / "palette_studio"
            exports.mkdir(parents=True)
            previous = exports / "Wolverine.png"
            previous.write_bytes(b"previous preview")
            try:
                with mock.patch.object(
                    studio, "native_runtime_environment",
                    side_effect=OSError("Missing UCRT64 libgcc_s_seh-1.dll")
                ), mock.patch.object(studio.subprocess, "run") as runner:
                    studio.native_capture_worker("0")
                runner.assert_not_called()
                self.assertEqual(previous.read_bytes(), b"previous preview")
                self.assertEqual(studio.CAPTURE_JOB["status"], "failed")
                self.assertIn("libgcc_s_seh-1.dll", studio.CAPTURE_JOB["message"])
            finally:
                studio.ROOT = old_root
                studio.CAPTURE_JOB.clear()
                studio.CAPTURE_JOB.update(old_job)

    def test_native_capture_missing_effect_is_not_reported_as_ready(self):
        from types import SimpleNamespace
        with tempfile.TemporaryDirectory() as folder:
            old_root, old_job = studio.ROOT, studio.CAPTURE_JOB.copy()
            studio.ROOT = Path(folder)
            try:
                fake = SimpleNamespace(returncode=1, stdout="",
                    stderr="Palette Studio Body / Character: EXPORTED\n"
                           "Palette Studio Row 2: EXPORTED\n"
                           "Palette Studio Row 3: NO NATIVE ANIMATION\n")
                with mock.patch.object(
                    studio, "native_runtime_environment",
                    return_value={"PATH": "mock-UCRT64"}
                ), mock.patch.object(studio.subprocess, "run", return_value=fake):
                    studio.native_capture_worker("0")
                self.assertEqual(studio.CAPTURE_JOB["status"], "failed")
                self.assertEqual(studio.CAPTURE_JOB["exported"], 2)
                self.assertIn("2/3", studio.CAPTURE_JOB["message"])
            finally:
                studio.ROOT = old_root
                studio.CAPTURE_JOB.clear()
                studio.CAPTURE_JOB.update(old_job)

    def test_explicit_regeneration_clears_numbered_gallery_only_for_fighter(self):
        from types import SimpleNamespace
        with tempfile.TemporaryDirectory() as folder:
            old_root, old_job = studio.ROOT, studio.CAPTURE_JOB.copy()
            studio.ROOT = Path(folder)
            examples = Path(folder) / "recomp" / "exports" / "palette_studio"
            examples.mkdir(parents=True)
            for name in ("Wolverine.png", "Wolverine Row 2.png",
                         "Wolverine Row 2 02.png", "Wolverine Row 2 24.png",
                         "Wolverine Row 3.png", "Wolverine Row 3 03.png",
                         "Wolverine Effect A.png", "Wolverine Effect B.png",
                         "Wolverine 2.png", "Ken.png", "Ken Row 2 02.png"):
                (examples / name).write_bytes(b"old sprite")
            try:
                fake = SimpleNamespace(returncode=1, stdout="",
                    stderr="Palette Studio Body / Character: NOT DRAWN\n")
                with mock.patch.object(
                    studio, "native_runtime_environment",
                    return_value={"PATH": "mock-UCRT64"}
                ), mock.patch.object(studio.subprocess, "run", return_value=fake):
                    studio.native_capture_worker("0")
                for name in ("Wolverine.png", "Wolverine Row 2.png",
                             "Wolverine Row 2 02.png", "Wolverine Row 2 24.png",
                             "Wolverine Row 3.png", "Wolverine Row 3 03.png",
                             "Wolverine Effect A.png", "Wolverine Effect B.png"):
                    self.assertFalse((examples / name).exists())
                self.assertTrue((examples / "Wolverine 2.png").exists())
                self.assertTrue((examples / "Ken.png").exists())
                self.assertTrue((examples / "Ken Row 2 02.png").exists())
            finally:
                studio.ROOT = old_root
                studio.CAPTURE_JOB.clear()
                studio.CAPTURE_JOB.update(old_job)

    def test_native_capture_worker_uses_fixed_recomp_and_isolated_settings(self):
        # Simulate success without running Windows or requiring copyrighted
        # game ROMs. The process must receive a fixed array, never a shell.
        from types import SimpleNamespace
        with tempfile.TemporaryDirectory() as folder:
            old_root, old_status = studio.ROOT, studio.CAPTURE_JOB.copy()
            studio.ROOT = Path(folder)
            try:
                fake = SimpleNamespace(returncode=0,
                    stdout="Palette Studio Body / Character: EXPORTED\n"
                           "Palette Studio Row 2: EXPORTED\n"
                           "Palette Studio Row 3: EXPORTED\n", stderr="")
                with mock.patch.object(
                    studio, "native_runtime_environment",
                    return_value={"PATH": "mock-UCRT64"}
                ), mock.patch.object(studio.subprocess, "run", return_value=fake) as called:
                    studio.native_capture_worker("0")
                cmd = called.call_args.args[0]
                self.assertEqual(Path(cmd[0]).name, "xmvsf.exe")
                self.assertEqual(cmd[-2:], ["--palette-sprites", "0"])
                self.assertIn("palette_studio_eeprom.bin", " ".join(cmd))
                self.assertIn("palette_studio_settings.ini", " ".join(cmd))
                self.assertEqual(called.call_args.kwargs["cwd"], Path(folder) / "recomp")
                self.assertNotIn("shell", called.call_args.kwargs)
                self.assertEqual(called.call_args.kwargs["env"],
                                 {"PATH": "mock-UCRT64"})
                self.assertFalse(studio.CAPTURE_JOB["running"])
                self.assertEqual(studio.CAPTURE_JOB["status"], "ready")
                self.assertEqual(studio.CAPTURE_JOB["exported"], 3)
            finally:
                studio.ROOT = old_root
                studio.CAPTURE_JOB.clear()
                studio.CAPTURE_JOB.update(old_status)

    def test_native_sprite_capture_does_not_execute_arbitrary_command(self):
        # A browser request can ONLY choose a character index; paths and
        # executable are pinned in the server, never supplied by the client.
        with self.assertRaises(ValueError):
            studio.start_native_capture("../something")
        with self.assertRaises(ValueError):
            studio.start_native_capture("19")
        with self.assertRaises(ValueError):
            studio.start_native_capture("1;cmd")

    def test_model_viewer_standing_export_discovery(self):
        # The recomp's Model viewer uses bare Character.png for standing
        # and Character N.png for a repeated standing export. Never infer
        # animation names or a different character by prefix.
        with tempfile.TemporaryDirectory() as folder:
            old = studio.VIEWER_EXPORTS
            studio.VIEWER_EXPORTS = (Path(folder),)
            try:
                for name in ("Ryu.png", "Ryu Row 2.png", "Ryu Row 3.png",
                             "Ryu Effect A.png", "Ryu Effect B.png",
                             "Ryu 2.png", "Ryu A12.png",
                             "Ryu 1.png", "Ryu-special.png", "Ken.png",
                             "Chun-Li.png", "Chun-Li (Alpha).png"):
                    (Path(folder) / name).write_bytes(b"synthetic-data")
                matches = studio.model_viewer_exports(9)
                self.assertEqual([f.name for f in matches], ["Ryu.png", "Ryu Row 2.png", "Ryu Row 3.png", "Ryu 2.png"])
                examples = [v for v in studio.sprite_list(9) if v["type"] == "viewer"]
                self.assertEqual([(v["name"], v["line"]) for v in examples[:3]],
                                 [("Body / Character", 0), ("Palette row 2 · 01", 1), ("Palette row 3 · 01", 2)])
                self.assertEqual([f.name for f in studio.model_viewer_exports(10)], ["Ken.png"])
                # Old whole-fighter "effect" exports must not be shown
                # as if they were the corrected palette-slot captures.
                with self.assertRaises(ValueError):
                    studio.viewer_asset(9, "Ryu Effect A.png")
                with self.assertRaises(ValueError):
                    studio.viewer_asset(9, "Ryu Effect B.png")
                self.assertEqual([f.name for f in studio.model_viewer_exports(11)], ["Chun-Li.png"])
                self.assertEqual([f.name for f in studio.model_viewer_exports(18)], ["Chun-Li (Alpha).png"])
                self.assertEqual(studio.viewer_asset(9, "Ryu.png").name, "Ryu.png")
                with self.assertRaises(ValueError):
                    studio.viewer_asset(9, "Ken.png")
                with self.assertRaises(ValueError):
                    studio.viewer_asset(9, "../Ryu.png")
                with self.assertRaises(ValueError):
                    studio.viewer_asset(9, "Ryu A12.png")
            finally:
                studio.VIEWER_EXPORTS = old

    def test_model_viewer_png_is_discovered_without_upload(self):
        with tempfile.TemporaryDirectory() as folder:
            old = studio.VIEWER_EXPORTS
            old_sprites = studio.SPRITES
            old_portraits = studio.PORTRAITS
            studio.VIEWER_EXPORTS = (Path(folder),)
            studio.SPRITES = Path(folder) / "sprite-storage"
            studio.PORTRAITS = Path(folder) / "portraits"
            try:
                (Path(folder) / "Wolverine.png").write_bytes(b"synthetic-data")
                sprites = studio.sprite_list(0)
                self.assertEqual(len(sprites), 1)
                self.assertEqual(sprites[0]["type"], "viewer")
                self.assertIn("Wolverine.png", sprites[0]["url"])
                self.assertEqual(sprites[0]["name"], "Body / Character")
                self.assertEqual(sprites[0]["line"], 0)
                self.assertEqual(sprites[0]["url"].count("asset/viewer/"), 1)
            finally:
                studio.VIEWER_EXPORTS = old
                studio.SPRITES = old_sprites
                studio.PORTRAITS = old_portraits


class ProfileTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.orig_profile_dir = studio.PROFILES
        self.orig_catalog = studio.GAME_CATALOG
        self.orig_source = studio.SOURCE
        studio.PROFILES = Path(self.tmp.name) / "profiles"
        studio.GAME_CATALOG = Path(self.tmp.name) / "game" / "palettes" / "selection_slots.json"
        originals, addresses = studio.decode_palettes(synthetic_program(), verify_crc=False)
        studio.SOURCE = {"label": "synthetic for testing", "sha256": "test-source-sha",
                         "crc32": "DUMMY", "originals": originals, "addresses": addresses}
        self.addCleanup(self.restore)

    def restore(self) -> None:
        studio.PROFILES = self.orig_profile_dir
        studio.GAME_CATALOG = self.orig_catalog
        studio.SOURCE = self.orig_source

    def make_doc(self) -> dict:
        return {"id": None, "name": "Color Test", "character": 9,
                "source_sha256": "test-source-sha",
                "colours": copy.deepcopy(studio.SOURCE["originals"][9])}

    def test_select_swatch_is_explicit_24bit_metadata_not_a_rom_pen(self):
        doc = self.make_doc()
        doc["swatch"] = "#a12fbc"  # not quantized to CPS-2 steps
        saved = studio.save_profile(doc)
        read = studio.read_profile(9, saved["id"])
        self.assertEqual(read["swatch"], "#A12FBC")
        self.assertEqual(read["colours"][0][0][0], self.make_doc()["colours"][0][0][0])
        self.assertEqual(studio.valid_swatch("#11aa33"), "#11AA33")
        for malformed in ("red", "#FFFFF", "#GG0000", "#12345678", None):
            with self.assertRaises(ValueError):
                studio.valid_swatch(malformed)

    def test_original_p_k_selection_swatch_edits_survive_save_all(self):
        original_banks = copy.deepcopy(studio.SOURCE["originals"][0])
        initial = studio.save_all_profiles({
            "source_sha256": "test-source-sha", "profiles": [],
            "original_swatches": [
                {"character": 0, "bank": 0, "swatch": "#1234ab"},
                {"character": 0, "bank": 1, "swatch": "#ef6732"},
                {"character": 9, "bank": 1, "swatch": "#7e59e0"},
            ]})
        self.assertEqual(initial["original_swatches_saved"], 3)
        saved = studio.saved_original_swatches()
        self.assertEqual(saved[0], {0: "#1234AB", 1: "#EF6732"})
        self.assertEqual(saved[9][1], "#7E59E0")
        catalog = studio.build_selection_catalog()
        self.assertEqual(catalog["characters"][0]["slots"][0]["swatch"], "#1234AB")
        self.assertEqual(catalog["characters"][0]["slots"][1]["swatch"], "#EF6732")
        self.assertEqual(studio.SOURCE["originals"][0], original_banks)
        self.assertEqual(catalog["characters"][0]["slots"][0]["colours"], original_banks[0])
        self.assertEqual(catalog["characters"][0]["slots"][1]["colours"], original_banks[1])
        studio.save_all_profiles({"source_sha256": "test-source-sha", "profiles": []})
        persisted = studio.saved_original_swatches()
        self.assertEqual(persisted[0], {0: "#1234AB", 1: "#EF6732"})
        self.assertEqual(persisted[9][1], "#7E59E0")

    def test_invalid_original_markers_rejected_without_catalog_mutation(self):
        studio.save_all_profiles({
            "source_sha256": "test-source-sha", "profiles": [],
            "original_swatches": [{"character": 0, "bank": 0, "swatch": "#556677"}]})
        before = studio.GAME_CATALOG.read_bytes()
        for overrides in (
            [{"character": 0, "bank": 2, "swatch": "#123456"}],
            [{"character": 0, "bank": True, "swatch": "#123456"}],
            [{"character": 0, "bank": 1, "swatch": "blue"}],
            [{"character": 0, "bank": 1, "swatch": "#123456"},
             {"character": 0, "bank": 1, "swatch": "#ABCDEF"}],
        ):
            with self.assertRaises(ValueError):
                studio.save_all_profiles({
                    "source_sha256": "test-source-sha", "profiles": [],
                    "original_swatches": overrides})
            self.assertEqual(studio.GAME_CATALOG.read_bytes(), before)

    def test_original_marker_ui_unlocked_but_native_palette_edits_locked(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        self.assertIn("const canMark=!!original();", html)
        self.assertIn("state.originalMarkers.set(state.who+':'+state.set,marker);", html)
        self.assertIn("original_swatches:markers", html)
        self.assertIn("originalMarkers:new Map()", html)
        self.assertIn("state.originalMarkers.size", html)
        self.assertIn("function originalSwatch(bank=state.set,who=state.who)", html)
        self.assertIn("if(!editable())return;", html)
        self.assertIn("$('selectedName').disabled=!editable()", html)

    def test_save_all_two_characters_nine_slots_and_isolated_display_swatches(self):
        ryu = self.make_doc()
        ryu["swatch"] = "#AC24EF"
        ryu["colours"][0][0][1] = "#AABBCC"
        wolverine = self.make_doc()
        wolverine["character"] = 0
        wolverine["name"] = "Sunshine"
        wolverine["swatch"] = "#FBCE12"
        payload = {"source_sha256": "test-source-sha",
                   "profiles": [dict(ryu, client_key="draft-1"),
                                dict(wolverine, client_key="draft-2")]}
        result = studio.save_all_profiles(payload)
        self.assertEqual(result["saved"], 2)
        self.assertEqual(result["characters"], 19)
        self.assertEqual(result["slots_per_character"], 9)
        self.assertTrue(studio.GAME_CATALOG.is_file())
        catalog = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        self.assertEqual(catalog["format"], "xmvsf-palette-slots")
        self.assertEqual(catalog["source_sha256"], "test-source-sha")
        self.assertEqual(len(catalog["characters"]), 19)
        self.assertTrue(all(len(row["slots"]) == 9 for row in catalog["characters"]))
        ryu_slots = catalog["characters"][9]["slots"]
        self.assertEqual([v["name"] for v in ryu_slots[:3]],
                         ["Original P", "Original K", "Color Test"])
        self.assertEqual(ryu_slots[2]["swatch"], "#AC24EF")
        self.assertEqual(ryu_slots[2]["colours"][0][1], "#AABBCC")
        self.assertIsNone(ryu_slots[3])
        self.assertEqual(catalog["characters"][0]["slots"][2]["swatch"], "#FBCE12")
        self.assertEqual(catalog["characters"][9]["slots"][0]["kind"], "original")
        self.assertEqual(catalog["characters"][9]["slots"][1]["bank"], 1)
        self.assertEqual(studio.read_profile(0, result["ids"]["draft-2"])["name"], "Sunshine")

    def test_save_all_with_existing_profiles_keeps_existing_slots_before_new(self):
        previous = dict(self.make_doc(), name="Existing")
        saved = studio.save_profile(previous)
        fresh = dict(self.make_doc(), name="New", swatch="#112244",
                     client_key="draft-1")
        result = studio.save_all_profiles(
            {"source_sha256": "test-source-sha", "profiles": [fresh]})
        catalog = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        slots = catalog["characters"][9]["slots"]
        self.assertEqual([slots[2]["profile_id"], slots[3]["profile_id"]],
                         [saved["id"], result["ids"]["draft-1"]])

    def test_save_all_keeps_existing_slot_order_on_rename(self):
        first = dict(self.make_doc(), name="Zulu", swatch="#AC54FA", client_key="draft-1")
        second = dict(self.make_doc(), name="Alpha", swatch="#D92537", client_key="draft-2")
        result = studio.save_all_profiles(
            {"source_sha256": "test-source-sha", "profiles": [first, second]})
        initial = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        order = [x["profile_id"] for x in initial["characters"][9]["slots"][2:4]]
        self.assertEqual(order, [result["ids"]["draft-1"], result["ids"]["draft-2"]])
        renamed = studio.read_profile(9, result["ids"]["draft-1"])
        renamed["name"] = "Aardvark"
        studio.save_all_profiles(
            {"source_sha256": "test-source-sha",
             "profiles": [dict(renamed, client_key=renamed["id"])]})
        newer = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        self.assertEqual([x["profile_id"] for x in newer["characters"][9]["slots"][2:4]],
                         order)

    def test_save_all_rejects_bad_batch_before_writing_or_publishing(self):
        good = dict(self.make_doc(), swatch="#123456", client_key="draft-1")
        bad = dict(self.make_doc(), swatch="not-a-color", client_key="draft-2")
        with self.assertRaisesRegex(ValueError, "swatch"):
            studio.save_all_profiles(
                {"source_sha256": "test-source-sha", "profiles": [good, bad]})
        self.assertEqual(studio.profile_list(9), [])
        self.assertFalse(studio.GAME_CATALOG.exists())
        with self.assertRaisesRegex(ValueError, "ROM source"):
            studio.save_all_profiles(
                {"source_sha256": "wrong-source", "profiles": [good]})

    def test_nine_total_slots_enforces_seven_custom_without_partial_saves(self):
        updates = [dict(self.make_doc(), name=f"Style {i}",
                        swatch=f"#{i:06X}", client_key=f"draft-{i+1}")
                   for i in range(8)]
        with self.assertRaisesRegex(ValueError, "seven custom"):
            studio.save_all_profiles(
                {"source_sha256": "test-source-sha", "profiles": updates})
        self.assertEqual(studio.profile_list(9), [])
        self.assertFalse(studio.GAME_CATALOG.exists())

    def test_save_all_with_no_changes_publishes_originals_only(self):
        result = studio.save_all_profiles(
            {"source_sha256": "test-source-sha", "profiles": []})
        self.assertEqual(result["saved"], 0)
        doc = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        slots = doc["characters"][0]["slots"]
        self.assertEqual(len(slots), 9)
        self.assertIsNone(slots[2])
        self.assertRegex(slots[0]["swatch"], r"^#[0-9A-F]{6}$")

    def test_native_profile_files_export_all_characters_and_preserve_custom_slots(self):
        original = copy.deepcopy(studio.SOURCE["originals"])
        result = studio.save_all_profiles({
            "source_sha256": "test-source-sha", "profiles": [],
            "original_swatches": [{"character": 9, "bank": 1, "swatch": "#123456"}]})
        self.assertEqual(result["native_profiles_exported"], 38)
        catalog = json.loads(studio.GAME_CATALOG.read_text(encoding="utf-8"))
        for entry in catalog["characters"]:
            who = entry["character"]
            for bank, ident in ((0, "original-p"), (1, "original-k")):
                for folder in (studio.PROFILES / studio.slug(who),
                               studio.GAME_CATALOG.parent / "native_profiles" / studio.slug(who)):
                    doc = json.loads((folder / (ident + ".json")).read_text(encoding="utf-8"))
                    self.assertEqual(doc["bank"], bank)
                    self.assertEqual(doc["slot"], bank)
                    self.assertEqual(doc["kind"], "original")
                    self.assertTrue(doc["read_only"])
                    self.assertEqual(doc["swatch"], entry["slots"][bank]["swatch"])
                    self.assertEqual(doc["colours"], original[who])
                self.assertEqual(studio.profile_list(who), [])
        self.assertEqual(studio.SOURCE["originals"], original)
        self.assertEqual(catalog["characters"][9]["slots"][1]["swatch"], "#123456")
        studio.save_all_profiles({"source_sha256": "test-source-sha", "profiles": []})
        target = studio.GAME_CATALOG.parent / "native_profiles" / studio.slug(9) / "original-k.json"
        self.assertEqual(json.loads(target.read_text(encoding="utf-8"))["swatch"], "#123456")

    def test_one_save_all_button_and_cross_character_draft_staging(self):
        html = (HERE / "palette_studio.html").read_text(encoding="utf-8")
        server = (HERE / "palette_studio_server.py").read_text(encoding="utf-8")
        self.assertIn('id="saveAll"', html)
        self.assertNotIn('id="saveProfile"', html)
        self.assertNotIn('id="exportProfile"', html)
        self.assertIn('id="selectionColor" type="color"', html)
        self.assertIn('id="selectionHex" type="text"', html)
        self.assertIn("function stageCurrent()", html)
        self.assertIn("pending:new Map()", html)
        self.assertIn("const staged=[...state.pending.values()].map(copy);", html)
        self.assertIn("stageCurrent(); // never discard edits", html)
        self.assertIn("'/api/save-all'", html)
        self.assertIn("drawProfileStrip()", html)
        self.assertIn("function suggestedSwatch(rows)", html)
        self.assertIn('route == "/api/save-all"', server)

    def test_create_save_open_and_export(self):
        doc = self.make_doc()
        doc["colours"][0][0][1] = "#AABBCC"
        saved = studio.save_profile(doc)
        self.assertRegex(saved["id"], r"^[0-9a-f]{16}$")
        self.assertTrue(studio.profile_path(9, saved["id"]).is_file())
        self.assertEqual(len(studio.profile_list(9)), 1)
        loaded = studio.read_profile(9, saved["id"])
        self.assertEqual(loaded["colours"][0][0][1], "#AABBCC")
        self.assertEqual(studio.SOURCE["originals"][9][0][0][1], "#AA1111")
        exported = studio.export_text(9, loaded)
        self.assertIn("[P]", exported)
        self.assertIn("[K]", exported)
        self.assertIn("#AABBCC", exported)
        self.assertIn("\n-\n", exported)
        self.assertTrue(exported.endswith("\n"))

    def test_repeated_save_uses_same_profile_file(self):
        obj = self.make_doc()
        saved = studio.save_profile(obj)
        obj["id"] = saved["id"]
        obj["colours"][1][2][5] = "#000000"
        studio.save_profile(obj)
        self.assertEqual(len(studio.profile_list(9)), 1)
        self.assertEqual(studio.read_profile(9, saved["id"])["colours"][1][2][5], "#000000")

    def test_profile_thumbnail_data_is_saved_and_source_validated(self):
        doc = self.make_doc()
        doc["name"] = "Blue Scheme"
        doc["colours"][0][0][1] = "#112233"
        saved = studio.save_profile(doc)
        items = studio.profile_previews(9)
        self.assertEqual(len(items), 1)
        self.assertEqual(items[0]["id"], saved["id"])
        self.assertEqual(items[0]["name"], "Blue Scheme")
        self.assertEqual(items[0]["colours"][0][0][1], "#112233")
        self.assertRegex(items[0]["swatch"], r"^#[0-9A-F]{6}$")
        self.assertEqual(studio.profile_previews(10), [])
        studio.SOURCE["sha256"] = "other-ROM"
        self.assertEqual(studio.profile_previews(9), [])

    def test_profile_original_sha_is_enforced(self):
        obj = self.make_doc()
        obj["source_sha256"] = "another-rom"
        with self.assertRaises(ValueError):
            studio.save_profile(obj)
        obj["source_sha256"] = "test-source-sha"
        saved = studio.save_profile(obj)
        studio.SOURCE["sha256"] = "new-source"
        with self.assertRaises(ValueError):
            studio.read_profile(9, saved["id"])

    def test_rejects_unsafe_profile_input(self):
        doc = self.make_doc()
        for name in ("../bad", "x/y", " ", "n" * 61):
            doc["name"] = name
            with self.assertRaises(ValueError):
                studio.save_profile(doc)
        doc["name"] = "Good"
        doc["colours"][0][0][0] = "#F01234"
        with self.assertRaises(ValueError):
            studio.save_profile(doc)
        doc["colours"][0][0][0] = "#AA1122"
        doc["colours"][1][2] = []
        with self.assertRaises(ValueError):
            studio.save_profile(doc)

    def test_profile_id_cannot_escape_folder(self):
        for unsafe in ("../main", "..", "/tmp/foo", "x" * 20):
            with self.assertRaises(ValueError):
                studio.profile_path(9, unsafe)
        with self.assertRaises(ValueError):
            studio.read_profile(18, "0123456789abcdef")

    def test_user_content_never_overwrites_rom(self):
        source_path = Path(self.tmp.name) / "xvs.05a"
        original = synthetic_program()
        source_path.write_bytes(original)
        studio.save_profile(self.make_doc())
        self.assertEqual(source_path.read_bytes(), original)


if __name__ == "__main__":
    unittest.main(verbosity=2)
