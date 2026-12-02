#!/usr/bin/env python3
"""Manual, local-only OST Studio regression checks. Not part of native BUILD_TEST."""
import hashlib
import math
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import wave

sys.path.insert(0, str(Path(__file__).resolve().parent))
import audio_studio_server as studio


def make_aiff(path: Path, frequency: int = 440, amplitude: int = 6000) -> None:
    # Lossless 16-bit PCM AIFF fixture; Python 3.14 has no aifc module.
    path.parent.mkdir(parents=True, exist_ok=True)
    samples = [round(amplitude * math.sin(2 * math.pi * frequency * n / 22050))
               for n in range(4410)]
    pcm = struct.pack(">{}h".format(len(samples)), *samples)
    def chunk(name, data):
        return name + struct.pack(">I", len(data)) + data + bytes(len(data) % 2)
    rate = bytes.fromhex("400dac44000000000000")  # 22050 Hz, extended float
    comm = struct.pack(">hIh", 1, len(samples), 16) + rate
    body = b"AIFF" + chunk(b"COMM", comm) + chunk(b"SSND", bytes(8) + pcm)
    path.write_bytes(b"FORM" + struct.pack(">I", len(body)) + body)


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def first_peak(path: Path) -> int:
    data = path.read_bytes()
    pos = 12
    while pos + 8 <= len(data):
        tag, size = struct.unpack_from(">4sI", data, pos)
        if tag == b"SSND":
            offset = struct.unpack_from(">I", data, pos + 8)[0]
            raw = data[pos + 16 + offset:pos + 8 + size]
            values = struct.unpack(">{}h".format(len(raw) // 2), raw)
            return max(abs(x) for x in values)
        pos += 8 + size + size % 2
    raise AssertionError("AIFF has no sound data")


class StudioTest(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.old = (studio.AUDIO, studio.STATE, studio.BACKUPS, studio.LEVELS, studio.IDENTITY)
        studio.AUDIO = Path(self.folder.name) / "audio"
        studio.STATE = studio.AUDIO / ".ost_studio"
        studio.BACKUPS = studio.STATE / "originals"
        studio.LEVELS = studio.STATE / "levels.json"
        studio.IDENTITY = studio.STATE / "file_identity.json"
        self.addCleanup(self.reset_paths)
        make_aiff(studio.AUDIO / "music" / "theme.aiff")
        make_aiff(studio.AUDIO / "impact.aiff")

    def reset_paths(self) -> None:
        studio.AUDIO, studio.STATE, studio.BACKUPS, studio.LEVELS, studio.IDENTITY = self.old

    def test_recursive_tabs_and_private_backup_exclusion(self):
        library = studio.media_files()
        self.assertEqual([(r["group"], r["name"]) for r in library],
                         [("Effects", "impact.aiff"), ("Music", "theme.aiff")])
        self.assertFalse(any(".ost_studio" in x["path"] for x in library))

    def test_wav_excluded_from_library_and_direct_routes(self):
        for relative in ("music/source.wav", "effect.WAV"):
            path = studio.AUDIO / relative
            with wave.open(str(path), "wb") as writer:
                writer.setnchannels(1)
                writer.setsampwidth(2)
                writer.setframerate(22050)
                writer.writeframes(bytes(32))
            before = digest(path)
            self.assertNotIn(relative, [entry["path"] for entry in studio.media_files()])
            with self.assertRaises(ValueError):
                studio.resolve_audio(relative)
            self.assertEqual(digest(path), before)

    def test_path_traversal_rejected(self):
        for name in ("../outside.wav", "/outside.wav", ".ost_studio/levels.json",
                     "music\\theme.aiff", "missing.wav"):
            with self.subTest(name=name):
                with self.assertRaises((ValueError, OSError)):
                    studio.resolve_audio(name)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_gain_is_always_from_first_original(self):
        audio = studio.AUDIO / "music" / "theme.aiff"
        pristine_hash = digest(audio)
        original_peak = first_peak(audio)
        result = studio.save_audio("music/theme.aiff", 50)
        backup = studio.AUDIO / result["backup"]
        self.assertTrue(backup.is_file())
        self.assertEqual(digest(backup), pristine_hash)
        self.assertAlmostEqual(first_peak(audio), original_peak * 0.5, delta=3)
        studio.save_audio("music/theme.aiff", 150)
        self.assertAlmostEqual(first_peak(audio), original_peak * 1.5, delta=4)
        self.assertEqual(digest(backup), pristine_hash)
        studio.save_audio("music/theme.aiff", 100)
        self.assertEqual(digest(audio), pristine_hash)
        self.assertEqual(studio.load_levels()["music/theme.aiff"], 100)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_failed_export_keeps_current_file_and_original(self):
        path = studio.AUDIO / "impact.aiff"
        source_hash = digest(path)
        old_codec = studio.codec_args
        studio.codec_args = lambda *_: ["-c:a", "not_a_codec"]
        try:
            with self.assertRaises(RuntimeError):
                studio.save_audio("impact.aiff", 150)
        finally:
            studio.codec_args = old_codec
        self.assertEqual(digest(path), source_hash)
        self.assertEqual(digest(studio.BACKUPS / "impact.aiff"), source_hash)

    def test_clear_backup_preserves_working_audio_and_resets_identity(self):
        audio = studio.AUDIO / "music" / "theme.aiff"
        backup = studio.BACKUPS / "music" / "theme.aiff"
        backup.parent.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(audio.read_bytes())
        studio.atomic_json(studio.IDENTITY, {"music/theme.aiff": {
            "backup": digest(backup), "output": "a" * 64}}, ".identity-")
        studio.atomic_settings({"music/theme.aiff": 180})
        make_aiff(audio, frequency=660)
        current = digest(audio)
        studio.clear_backup("music/theme.aiff")
        self.assertFalse(backup.exists())
        self.assertEqual(digest(audio), current)
        self.assertNotIn("music/theme.aiff", studio.read_identities())
        self.assertNotIn("music/theme.aiff", studio.load_levels())
        status, _, _ = studio.backup_identity(audio, backup, None, None)
        self.assertEqual(status, "new")

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_clear_backup_next_save_uses_current_song(self):
        audio = studio.AUDIO / "music" / "theme.aiff"
        studio.save_audio("music/theme.aiff", 50)
        make_aiff(audio, frequency=660)
        current = digest(audio)
        studio.clear_backup("music/theme.aiff")
        result = studio.save_audio("music/theme.aiff", 100)
        self.assertEqual(digest(studio.AUDIO / result["backup"]), current)
        self.assertEqual(digest(audio), current)

    def test_identical_length_song_swap_is_not_same_file(self):
        original = studio.AUDIO / "music" / "theme.aiff"
        backup = studio.BACKUPS / "music" / "theme.aiff"
        backup.parent.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(original.read_bytes())
        unchanged_sha = digest(original)
        status, _, _ = studio.backup_identity(original, backup, None, None)
        self.assertEqual(status, "same")
        # Deliberately match byte size to prove the check uses every byte.
        make_aiff(original, frequency=660)
        self.assertEqual(original.stat().st_size, backup.stat().st_size)
        self.assertNotEqual(digest(original), unchanged_sha)
        status, _, _ = studio.backup_identity(original, backup, None, 100)
        self.assertEqual(status, "replaced")

    def test_legacy_gain_mismatch_requires_explicit_rebase(self):
        original = studio.AUDIO / "music" / "theme.aiff"
        backup = studio.BACKUPS / "music" / "theme.aiff"
        backup.parent.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(original.read_bytes())
        make_aiff(original, frequency=660)
        status, _, _ = studio.backup_identity(original, backup, None, 150)
        self.assertEqual(status, "legacy_unknown")

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_swapped_song_auto_replaces_old_original(self):
        path = studio.AUDIO / "music" / "theme.aiff"
        first = studio.save_audio("music/theme.aiff", 50)
        backup = studio.AUDIO / first["backup"]
        old_backup = digest(backup)
        make_aiff(path, frequency=660)
        new_source = digest(path)
        self.assertEqual(path.stat().st_size, backup.stat().st_size)
        result = studio.save_audio("music/theme.aiff", 150)
        self.assertTrue(result["backup_replaced"])
        self.assertNotEqual(digest(backup), old_backup)
        self.assertEqual(digest(backup), new_source)
        self.assertNotEqual(digest(path), new_source)
        studio.save_audio("music/theme.aiff", 100)
        self.assertEqual(digest(path), new_source)
        record = studio.read_identities()["music/theme.aiff"]
        self.assertEqual(record["backup"], new_source)
        self.assertEqual(record["output"], new_source)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_failed_export_does_not_clear_old_backup_on_swap(self):
        path = studio.AUDIO / "music" / "theme.aiff"
        record = studio.save_audio("music/theme.aiff", 80)
        backup = studio.AUDIO / record["backup"]
        before = digest(backup)
        make_aiff(path, frequency=880)
        swapped = digest(path)
        previous = studio.codec_args
        studio.codec_args = lambda *_: ["-c:a", "not_a_codec"]
        try:
            with self.assertRaises(RuntimeError):
                studio.save_audio("music/theme.aiff", 170)
        finally:
            studio.codec_args = previous
        self.assertEqual(digest(backup), before)
        self.assertEqual(digest(path), swapped)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_legacy_backup_with_adjusted_song_can_be_reset_explicitly(self):
        path = studio.AUDIO / "music" / "theme.aiff"
        backup = studio.BACKUPS / "music" / "theme.aiff"
        backup.parent.mkdir(parents=True, exist_ok=True)
        backup.write_bytes(path.read_bytes())
        studio.atomic_settings({"music/theme.aiff": 150})
        make_aiff(path, frequency=660)
        new_source = digest(path)
        with self.assertRaisesRegex(RuntimeError, "predates file identity"):
            studio.save_audio("music/theme.aiff", 100)
        self.assertNotEqual(digest(backup), new_source)
        result = studio.save_audio("music/theme.aiff", 100, replace_original=True)
        self.assertTrue(result["backup_replaced"])
        self.assertEqual(digest(backup), new_source)
        self.assertEqual(digest(path), new_source)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_peak_scan_does_not_measure_previous_song_after_swap(self):
        path = studio.AUDIO / "music" / "theme.aiff"
        studio.save_audio("music/theme.aiff", 50)
        original_peak = studio.peak_scan("music/theme.aiff")["peak_dbfs"]
        make_aiff(path, frequency=660, amplitude=2400)
        new_peak = studio.peak_scan("music/theme.aiff")["peak_dbfs"]
        self.assertLess(new_peak, original_peak - 6)

    @unittest.skipUnless(studio.FFMPEG and studio.FFPROBE, "FFmpeg/FFprobe not installed")
    def test_peak_scan_original_after_save(self):
        first = studio.peak_scan("music/theme.aiff")["peak_dbfs"]
        studio.save_audio("music/theme.aiff", 180)
        original = studio.peak_scan("music/theme.aiff")["peak_dbfs"]
        self.assertAlmostEqual(original, first, delta=0.1)


if __name__ == "__main__":
    unittest.main()
