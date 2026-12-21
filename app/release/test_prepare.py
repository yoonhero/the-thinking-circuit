from pathlib import Path
import hashlib
import tempfile
import unittest
from unittest.mock import patch

import prepare


class ReleaseTests(unittest.TestCase):
    def test_preview_only(self):
        doc = prepare.steam_preview("100", "200", "201")
        self.assertIn('"AppID" "200"', doc)
        self.assertIn('"201"', doc)
        self.assertNotIn('"100"', doc)
        self.assertIn('"Preview" "1"', doc)
        self.assertIn('"ContentRoot" "content"', doc)
        self.assertIn('"BuildOutput" "build-output"', doc)
        self.assertNotIn("SetLive", doc)

    def test_invalid_ids(self):
        for value in ("", "0", "-1", "002", "12.3", "１２", "4294967296", '1"\n"SetLive" "public'):
            for i in range(3):
                ids = ["100", "200", "201"]
                ids[i] = value
                with self.subTest(i=i, value=value), self.assertRaises(ValueError):
                    prepare.steam_preview(*ids)
        with self.assertRaises(ValueError):
            prepare.steam_preview("100", "100", "101")

    def test_no_player_state_or_external_links(self):
        with tempfile.TemporaryDirectory() as tmp:
            app = Path(tmp)/prepare.BUNDLE
            c = app/"Contents"
            c.mkdir(parents=True)
            state = c/"campaign.json"
            state.write_text("{}")
            with self.assertRaisesRegex(ValueError, "Unexpected file"):
                prepare.check_bundle(app, False)
            state.unlink()
            (c/"Resources").symlink_to(Path(tmp), target_is_directory=True)
            with self.assertRaisesRegex(ValueError, "Unexpected file"):
                prepare.check_bundle(app, True)

    def test_unapproved_recording_with_the_right_name(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(prepare, "HERE", Path(tmp)):
            music = Path(tmp)/"music"
            music.mkdir()
            tracks = [music/(name + ".flac") for name in prepare.TRACKS]
            for track in tracks:
                track.write_bytes(b"approved")
            digest = hashlib.sha256(b"approved").hexdigest()
            (Path(tmp)/"soundtrack.sha256").write_text(
                "".join(f"{digest}  {track.name}\n" for track in tracks), encoding="ascii")
            prepare.check_soundtrack(music)
            tracks[0].write_bytes(b"approveD")
            with self.assertRaisesRegex(ValueError, "Snap Fit 2"):
                prepare.check_soundtrack(music)

    def test_stapled_ticket_is_not_the_signature(self):
        with tempfile.TemporaryDirectory() as tmp:
            app = Path(tmp)/prepare.BUNDLE
            c = app/"Contents"
            for path in ["Info.plist", "MacOS/"+prepare.NAME, "_CodeSignature/CodeResources",
                         "CodeResources", "Resources/Trace.icns", "Resources/ThirdPartyNotices.txt"]:
                (c/path).parent.mkdir(parents=True, exist_ok=True)
                (c/path).write_bytes(b"fixture")
            art = c/"Resources/art"
            art.mkdir()
            for name in ["icon.png", "trace.svg", "relu.svg", "relu-on.svg", "add.svg", "sub.svg",
                         "addc.svg", "mulc.svg", "chip.svg", "pin-in.svg", "pin-out.svg"]:
                (art/name).write_bytes(b"fixture")
            music = c/"Resources/music"
            music.mkdir()
            for track in prepare.TRACKS[:-1]:
                (music/(track + ".flac")).write_bytes(b"fixture")
            with self.assertRaisesRegex(ValueError, "Missing 08-Just-One.flac"):
                prepare.check_files(app, True)
            (music/"08-Just-One.flac").write_bytes(b"fixture")
            prepare.check_files(app, True)
            with self.assertRaisesRegex(ValueError, "Unexpected file"):
                prepare.check_files(app, False)
            (c/"_CodeSignature/CodeResources").unlink()
            with self.assertRaisesRegex(ValueError, "Missing"):
                prepare.check_files(app, True)

    @patch("prepare.subprocess.run")
    def test_only_steam_overlay_entitlements(self, run):
        run.return_value.stdout = (prepare.HERE/"steam-entitlements.plist").read_bytes()
        flags = prepare.signed_entitlements(prepare.BUNDLE, "arm64")
        self.assertIn("--xml", run.call_args.args[0])
        self.assertEqual(flags, {"com.apple.security.cs.disable-library-validation": True,
                                 "com.apple.security.cs.allow-dyld-environment-variables": True})
        run.return_value.stdout = b""
        self.assertEqual(prepare.signed_entitlements(prepare.BUNDLE, "x86_64"), {})


if __name__ == "__main__":
    unittest.main()
