"""Exercise the actual PlatformIO pre-script without starting a firmware build."""

import io
import runpy
import sys
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import MagicMock

SCRIPT = Path(__file__).resolve().parents[1] / "check_gfx.scons"


class CheckGfxTest(unittest.TestCase):
    def setUp(self) -> None:
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.project = Path(temp.name)

    def manifest(self, directory: str, version: str) -> Path:
        path = (
            self.project / directory / "GFX_Library_for_Arduino" / "library.properties"
        )
        path.parent.mkdir(parents=True)
        path.write_text(f"name=GFX Library for Arduino\n{version}\n", encoding="utf-8")
        return path

    def check(self, paths: list[str], *, fails: bool = False) -> str:
        env = MagicMock()
        env.__getitem__.return_value = str(self.project)
        env.GetProjectOption.return_value = paths
        env.Exit.side_effect = sys.exit
        stderr = io.StringIO()
        with redirect_stderr(stderr):
            try:
                globals_ = {"Import": MagicMock(), "env": env}
                runpy.run_path(str(SCRIPT), init_globals=globals_)
            except SystemExit as exc:
                self.assertTrue(fails, stderr.getvalue())
                self.assertEqual(exc.code, 1)
            else:
                self.assertFalse(fails, "unexpectedly accepted the library directories")
                env.Exit.assert_not_called()
                self.assertEqual(stderr.getvalue(), "")
        if fails:
            env.Exit.assert_called_once_with(1)
            self.assertIn("version=1.5.6", stderr.getvalue())
            self.assertIn("docs/HARDWARE.md", stderr.getvalue())
        return stderr.getvalue()

    def test_conflict_in_either_order(self) -> None:
        old = self.manifest("old", "version=1.5.5")
        good = self.manifest("good", "version=1.5.6")
        for paths in (["old", "good"], ["good", "old"]):
            with self.subTest(paths=paths):
                message = self.check(paths, fails=True)
                for path in (old, good):
                    self.assertIn(str(path), message)
                self.assertIn("version=1.5.5", message)

    def test_relative_absolute_and_missing_paths(self) -> None:
        self.manifest("good", "version=1.5.6")
        self.check(["good"])
        self.check(["missing", str(self.project / "good")])
        self.check(["missing", "good"])

    def test_matching_copies(self) -> None:
        for directory in ("first", "second"):
            self.manifest(directory, "version=1.5.6")
        self.check(["first", "second"])

    def test_exact_version_required(self) -> None:
        self.manifest("wrong", "version=1.5.60")
        self.check(["wrong"], fails=True)

    def test_unreadable_copy_cannot_be_hidden_by_valid_copy(self) -> None:
        self.manifest("good", "version=1.5.6")
        broken = self.manifest("broken", "version=1.5.6")
        broken.write_bytes(b"version=\xff")
        self.assertIn(str(broken), self.check(["good", "broken"], fails=True))

    def test_no_manifest(self) -> None:
        self.check([], fails=True)
        message = self.check(["missing"], fails=True)
        self.assertIn(str(self.project / "missing"), message)

    def test_ambiguous_or_missing_version(self) -> None:
        self.manifest("good", "version=1.5.6")
        self.manifest("ambiguous", "version=1.5.6\nversion=1.5.5")
        self.manifest("unknown", "")
        for directory in ("ambiguous", "unknown"):
            with self.subTest(directory=directory):
                self.check(["good", directory], fails=True)


if __name__ == "__main__":
    unittest.main()
