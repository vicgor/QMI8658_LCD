"""Exercise the actual PlatformIO pre-script without starting a firmware build."""

import io
import json
import re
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

    def manifest(
        self,
        directory: str,
        version: str,
        folder: str = "GFX_Library_for_Arduino",
        name: str = "GFX Library for Arduino",
    ) -> Path:
        path = self.project / directory / folder / "library.properties"
        path.parent.mkdir(parents=True)
        path.write_text(f"name={name}\n{version}\n", encoding="utf-8")
        return path

    def link(
        self,
        directory: str,
        target: Path,
        name: str = "copy",
        cwd: str | None = None,
        **spec_fields: object,
    ) -> Path:
        path = self.project / directory / f"{name}.pio-link"
        path.parent.mkdir(parents=True, exist_ok=True)
        data = {
            "cwd": str(self.project) if cwd is None else cwd,
            "spec": {"uri": f"symlink://{target}", **spec_fields},
        }
        path.write_text(json.dumps(data), encoding="utf-8")
        return path

    def check(
        self, paths: list[str], *, fails: bool = False, expected_stderr: str = ""
    ) -> str:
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
                self.assertEqual(stderr.getvalue(), expected_stderr)
        if fails:
            env.Exit.assert_called_once_with(1)
            self.assertIn("docs/HARDWARE.md", stderr.getvalue())
        return stderr.getvalue()

    def test_conflict_in_either_order(self) -> None:
        old = self.manifest("old", "version=1.5.5")
        self.assert_conflict(old)

    def test_link_conflict_in_either_order(self) -> None:
        old = self.manifest("external", "version=1.5.5", "renamed")
        link = self.link("old", old.parent.relative_to(self.project))
        good = self.manifest("good", "version=1.5.6")
        for paths in (["old", "good"], ["good", "old"]):
            with self.subTest(paths=paths):
                message = self.check(paths, fails=True)
                self.assertIn(f"{link} -> {old}: version=1.5.5", message)
                self.assertIn(f"{good}: version=1.5.6", message)

    def test_absolute_link_and_matching_copy(self) -> None:
        target = self.manifest("external", "version=1.5.6")
        self.link("libs", target.parent)
        self.check(["libs"])
        self.manifest("libs", "version=1.5.6")
        other = self.manifest("external", "version=2", "other", name="Other")
        self.link("unrelated", other.parent)
        self.check(["libs", "unrelated"])

    def test_linked_header_requires_manifest(self) -> None:
        self.manifest("libs", "version=1.5.6")
        target = self.project / "fork"
        (target / "src").mkdir(parents=True)
        (target / "src/Arduino_GFX_Library.h").touch()
        link = self.link("libs", target)
        self.assertIn(str(link), self.check(["libs"], fails=True))

    def test_broken_link(self) -> None:
        self.manifest("good", "version=1.5.6")
        link = self.link("libs", Path("missing"))
        warning = (
            f"Warning: skipping broken link: {link} -> {self.project / 'missing'}\n"
        )
        self.check(["libs", "good"], expected_stderr=warning)
        self.assertIn(warning, self.check(["libs"], fails=True))

    def test_link_to_regular_file(self) -> None:
        target = self.manifest("libs", "version=1.5.6")
        link = self.link("libs", target)
        warning = f"Warning: skipping broken link: {link} -> {target}\n"
        self.check(["libs"], expected_stderr=warning)

    def test_directory_with_link_suffix(self) -> None:
        self.manifest("libs", "version=1.5.6")
        old = self.manifest("libs", "version=1.5.5", "x.pio-link")
        message = self.check(["libs"], fails=True)
        self.assertIn(f"{old}: version=1.5.5", message)

    def test_broken_link_in_conflict_report(self) -> None:
        self.manifest("libs", "version=1.5.6")
        old = self.manifest("external", "version=1.5.5")
        self.link("libs", old.parent, name="old")
        broken = self.link("libs", Path("missing"), cwd=str(old.parent))
        target = old.parent / "missing"
        message = self.check(["libs"], fails=True)
        checked = message.partition("Checked paths:\n")[2]
        self.assertIn(f"{old}: version=1.5.5", checked)
        self.assertIn(f"{broken} -> {target}: skipped, not a directory", checked)

    def test_platformio_spec_fields(self) -> None:
        target = self.manifest("external", "version=1.5.6")
        link = self.link("libs", target.parent)
        uri = f"symlink://{target.parent}"
        for fields in (
            dict(owner=None, id=None, name=None, requirements=None),
            dict(owner="vendor", id=42, name="GFX", requirements="^1.5.0"),
        ):
            with self.subTest(fields=fields):
                data = {"cwd": str(self.project), "spec": dict(uri=uri, **fields)}
                link.write_text(json.dumps(data), encoding="utf-8")
                self.check(["libs"])

    def test_valid_requirements(self) -> None:
        target = self.manifest("external", "version=1.5.6")
        self.link("libs", target.parent)
        self.check(["libs"])  # Omitted requirements
        for value in (
            None,
            "",
            "*",
            "^1.5.0",
            "1.5.6",
            "~1.5.0",
            "!=1.5.5",
            ">=1.5.0,<2.0.0",
            "<1.0.0",
        ):
            with self.subTest(requirements=value):
                self.link("libs", target.parent, requirements=value)
                self.check(["libs"])

    def test_requirements_validate_syntax_only(self) -> None:
        for version, constraint, fails in (
            ("1.5.6", ">=2.0.0", False),
            ("1.5.5", ">=1.0.0", True),
        ):
            with self.subTest(version=version, requirements=constraint):
                target = self.manifest(version, f"version={version}")
                link = self.link("libs", target.parent, requirements=constraint)
                message = self.check(["libs"], fails=fails)
                if fails:
                    self.assertIn(f"{link} -> {target}: version={version}", message)
                    self.assertNotIn("invalid .pio-link", message)

    def test_invalid_requirements(self) -> None:
        self.manifest("libs", "version=1.5.6")
        existing = self.manifest("external", "version=1.5.6").parent
        missing = Path("missing")
        for target, value in (
            (existing, "not-a-version"),
            (missing, "not-a-version"),
            (missing, " "),
            (missing, "\t"),
            (missing, "\n"),
            (missing, "\r\n"),
            (missing, "   "),
            (missing, " \t "),
            (missing, " 1.5.6"),
            (missing, "1.5.6 "),
            (missing, " >=1.5.0"),
            (missing, ">=1.5.0, <2.0.0"),
            (missing, ">="),
            (missing, "1.5.6 || 2.0.0"),
        ):
            with self.subTest(target=target, requirements=value):
                link = self.link("libs", target, requirements=value)
                message = self.check(["libs"], fails=True)
                prefix = f"{link}: invalid .pio-link: spec.requirements:"
                self.assertRegex(message, re.escape(prefix) + r"[ \t]+\S")
                self.assertNotIn("Traceback", message)
                self.assertNotIn("skipping broken link", message)

    def test_invalid_spec_fields(self) -> None:
        good = self.manifest("external", "version=1.5.6")
        old = self.manifest("external", "version=1.5.5", "old")
        link = self.link("libs", good.parent)
        for key, value in (
            ("raw", f"symlink://{old.parent}"),
            ("raw", None),
            ("unexpected", True),
            ("owner", 1),
            ("name", []),
            ("requirements", False),
            ("requirements", True),
            ("requirements", 0),
            ("requirements", 1),
            ("requirements", []),
            ("requirements", {}),
            ("requirements", ["1.5.6"]),
            ("id", "42"),
            ("id", True),
            ("id", 1.5),
        ):
            with self.subTest(key=key, value=value):
                spec: dict[str, object] = {
                    "uri": f"symlink://{good.parent}",
                    key: value,
                }
                link.write_text(json.dumps({"spec": spec}), encoding="utf-8")
                message = self.check(["libs"], fails=True)
                self.assertIn(f"{link}: invalid .pio-link:", message)
                self.assertIn(f"spec.{key}", message)
                self.assertNotIn("Traceback", message)

    def test_malformed_links(self) -> None:
        self.manifest("libs", "version=1.5.6")
        link = self.project / "libs" / "copy.pio-link"
        for content in (
            b"\xff",
            b"{",
            b"[]",
            b"{}",
            b'{"spec":{"uri":42}}',
            b'{"spec":{"uri":"file://other"}}',
            b'{"spec":{"uri":"symlink://"}}',
            b'{"spec":{"uri":"symlink://relative"}}',
            b'{"cwd":"relcwd","spec":{"uri":"symlink://relative"}}',
            rb'{"spec":{"uri":"symlink://bad\u0000target"}}',
            json.dumps(
                {"cwd": f"{self.project}\x00", "spec": {"uri": "symlink://relative"}}
            ).encode(),
            b"[" * 200_000,
        ):
            with self.subTest(content=content[:100]):
                link.write_bytes(content)
                message = self.check(["libs"], fails=True)
                self.assertIn(f"{link}: invalid .pio-link: ", message)
                self.assertNotIn("Traceback", message)

    def test_renamed_conflict_in_either_order(self) -> None:
        old = self.manifest("old", "version=1.5.5", "Arduino_GFX-master")
        (old.parent / "src").mkdir()
        (old.parent / "src/Arduino_GFX_Library.h").touch()
        self.assert_conflict(old)

    def assert_conflict(self, old: Path) -> None:
        good = self.manifest("good", "version=1.5.6")
        for paths in (["old", "good"], ["good", "old"]):
            with self.subTest(paths=paths):
                message = self.check(paths, fails=True)
                self.assertIn(f"{old}: version=1.5.5", message)
                self.assertIn(f"{good}: version=1.5.6", message)

    def test_renamed_manifest_and_unrelated_library(self) -> None:
        self.manifest("libs", "version=1.5.6", "renamed")
        self.manifest("libs", "version=2", "other", name="Other")
        self.check(["libs"])
        self.manifest("libs", "version=1.5.5", "second-copy")
        self.check(["libs"], fails=True)

    def test_header_identifies_shadow_copy(self) -> None:
        self.manifest("libs", "version=1.5.6")
        folder = self.project / "libs" / "shadow"
        (folder / "src").mkdir(parents=True)
        (folder / "src/Arduino_GFX_Library.h").touch()
        self.check(["libs"], fails=True)
        (folder / "library.properties").write_text(
            "name=Fork\nversion=1.5.5\n", encoding="utf-8"
        )
        self.check(["libs"], fails=True)

    def test_relative_absolute_and_missing_paths(self) -> None:
        self.manifest("good", "version=1.5.6")
        self.check(["good"])
        warning = f"Warning: skipping missing lib_extra_dirs path: {self.project / 'missing'}\n"
        self.check(["missing", str(self.project / "good")], expected_stderr=warning)
        self.check(["missing", "good"], expected_stderr=warning)
        self.check(["good", "missing"], expected_stderr=warning)

    def test_version_whitespace(self) -> None:
        for directory, version in (
            ("spaces", "version = 1.5.6"),
            ("tail", "version=1.5.6 "),
        ):
            with self.subTest(version=version):
                self.manifest(directory, version)
                self.check([directory])

    def test_file_as_search_root(self) -> None:
        self.manifest("good", "version=1.5.6")
        path = self.project / "file"
        path.touch()
        with self.assertRaises(OSError) as error:
            list(path.iterdir())
        message = self.check(["good", "file"], fails=True)
        self.assertIn(f"{path}: {error.exception}", message)

    def test_reserved_cores_directory(self) -> None:
        self.manifest("libs", "version=1.5.6")
        self.manifest("libs", "version=1.5.5", "__cores__")
        self.check(["libs"])

    def test_bom_and_crlf(self) -> None:
        path = self.manifest("libs", "version=1.5.6", "renamed")
        path.write_bytes(
            "name=GFX Library for Arduino\r\nversion=1.5.6\r\n".encode("utf-8-sig")
        )
        self.check(["libs"])

    def test_header_only_candidate_with_valid_version(self) -> None:
        path = self.manifest("libs", "version=1.5.6", "fork", name="Fork")
        (path.parent / "Arduino_GFX_Library.h").touch()
        self.check(["libs"])

    def test_non_utf8_manifest_name(self) -> None:
        self.manifest("libs", "version=1.5.6")
        other = self.manifest("libs", "version=2", "other", name="Other")
        other.write_bytes(b"comment=\xff\n" + other.read_bytes())
        self.check(["libs"])
        path = self.manifest("libs", "version=1.5.5", "renamed")
        path.write_bytes(b"comment=\xff\n" + path.read_bytes())
        message = self.check(["libs"], fails=True)
        self.assertIn(f"{path}: ", message)
        self.assertIn("decode", message)

    def test_lowercase_manifest_name(self) -> None:
        self.manifest("libs", "version=1.5.6")
        path = self.manifest(
            "libs", "version=1.5.5", "renamed", name="gfx library for arduino"
        )
        self.assertIn(f"{path}: version=1.5.5", self.check(["libs"], fails=True))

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
