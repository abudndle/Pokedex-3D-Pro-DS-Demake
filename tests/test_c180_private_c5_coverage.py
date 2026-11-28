import importlib.util
import io
import json
import os
import stat
import sys
import tempfile
import zipfile
from unittest import mock
import pathlib
import struct
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("c180",ROOT/"tools/c180_private_c5_coverage.py")
mod=importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
IS_WINDOWS = sys.platform.startswith("win") or sys.platform == "cygwin"
class C180Coverage(unittest.TestCase):
    def fixture(self):
        data=bytearray(0x90)
        data[:2]=b"\xc5\x78"
        struct.pack_into("<H",data,0x14,1)
        struct.pack_into("<I",data,0x3c,0x78)
        struct.pack_into("<I",data,0x40,0x8c)
        struct.pack_into("<I",data,0x44,0x8c)
        struct.pack_into("<5I",data,0x78,0x8c,0,0x00040001,0,0)
        return data
    def test_valid_structural_fixture(self):
        result=mod.inspect(self.fixture())
        self.assertEqual(result["primary"],1)
        self.assertFalse(result["vertex_semantics_verified"])
    def test_original_0x26_marker_is_a_warning_not_corruption(self):
        data = self.fixture()
        struct.pack_into("<I", data, 0x78 + 16, 0x26)
        result = mod.inspect(data)
        self.assertEqual(result["structural_errors"], [])
        self.assertEqual(result["primary_descriptor_0x26_flags"], 1)
        self.assertFalse(result["vertex_semantics_verified"])
        self.assertFalse(result["topology_verified"])

    def test_unknown_or_misplaced_descriptor_flags_still_fail(self):
        for value in (1, 0x25, 0x27, 0x2600, 0xffffffff):
            with self.subTest(flag=value):
                data = self.fixture()
                struct.pack_into("<I", data, 0x78 + 16, value)
                self.assertTrue(mod.inspect(data)["structural_errors"])
        data = self.fixture()
        struct.pack_into("<I", data, 0x78 + 4, 0x26)
        self.assertTrue(mod.inspect(data)["structural_errors"])

    def test_730_synthetic_models_accept_only_seven_expected_warnings(self):
        members = []
        for model in sorted(mod.EXPECTED):
            data = self.fixture()
            if model in (76, 77, 145, 377, 391, 663, 729):
                struct.pack_into("<I", data, 0x78 + 16, 0x26)
            members.append((f"decoded_c5/p{model:03d}.c5", data))
        result = mod.audit([self.archive(members)])
        self.assertEqual(result["present"], 730)
        self.assertEqual(result["missing"], [])
        self.assertEqual(result["structural_failures"], [])
        self.assertTrue(result["all_structural_checks_passed"])
        self.assertEqual(result["descriptor_0x26_warning_models"],
                         [76, 77, 145, 377, 391, 663, 729])
        self.assertFalse(result["topology_verified"])

    def test_reject_invalid_table_bounds(self):
        data=self.fixture()
        struct.pack_into("<I",data,0x40,0x80)
        with self.assertRaises(ValueError):mod.inspect(data)
    def test_report_invalid_payload(self):
        data=self.fixture()
        struct.pack_into("<I",data,0x78,0xffffffff)
        self.assertTrue(mod.inspect(data)["structural_errors"])
    def archive(self, members):
        buffer = io.BytesIO()
        with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
            for name, data in members:
                archive.writestr(name, data)
        buffer.seek(0)
        return buffer

    def test_empty_archive_list_rejected(self):
        with self.assertRaisesRegex(ValueError, "no original C5"):
            mod.audit([])

    def test_unexpected_member_rejected(self):
        with self.assertRaisesRegex(ValueError, "unexpected C5 ZIP member"):
            mod.audit([self.archive([("README.txt", b"unrelated")])])

    def test_duplicate_member_name_rejected(self):
        with self.assertRaisesRegex(ValueError, "duplicate ZIP member"):
            mod.audit([self.archive([("README.txt", b"a"), ("README.txt", b"b")])])

    def test_single_model_is_incomplete_not_verified(self):
        report = mod.audit([self.archive([("decoded_c5/p000.c5", self.fixture())])])
        self.assertEqual(report["present"], 1)
        self.assertEqual(len(report["missing"]), 729)
        self.assertFalse(report["all_structural_checks_passed"])
        self.assertFalse(report["topology_verified"])

    def test_noncanonical_model_name_rejected(self):
        archive = self.archive([("decoded_c5/p000_extra.c5", self.fixture())])
        with self.assertRaisesRegex(ValueError, "noncanonical"):
            mod.audit([archive])

    def test_duplicate_model_rejected(self):
        archive = self.archive([("decoded_c5/p000.c5", self.fixture()),
                                ("decoded_c5/p000.c5", self.fixture())])
        with self.assertRaisesRegex(ValueError, "duplicate"):
            mod.audit([archive])

    def test_out_of_roster_model_rejected(self):
        archive = self.archive([("decoded_c5/p721.c5", self.fixture())])
        with self.assertRaisesRegex(ValueError, "out-of-roster"):
            mod.audit([archive])

    def test_oversized_member_fails_without_reading(self):
        archive = self.archive([("decoded_c5/p000.c5", self.fixture())])
        with mock.patch.object(mod, "MAX_C5_BYTES", 16):
            report = mod.audit([archive])
        self.assertEqual(report["structural_failures"], [0])
        self.assertEqual(report["models"]["p000"]["error"], "invalid or oversized C5 member")

    def test_aggregate_uncompressed_budget(self):
        data = self.fixture()
        archive = self.archive([("decoded_c5/p000.c5", data),
                                ("decoded_c5/p001.c5", data)])
        with mock.patch.object(mod, "MAX_TOTAL_C5_BYTES", len(data) + 1):
            with self.assertRaisesRegex(ValueError, "aggregate C5"):
                mod.audit([archive])

    def test_archive_entry_budget(self):
        archive = self.archive([("decoded_c5/p000.c5", self.fixture()),
                                ("decoded_c5/p001.c5", self.fixture())])
        with mock.patch.object(mod, "MAX_ZIP_ENTRIES", 1):
            with self.assertRaisesRegex(ValueError, "ZIP entry budget"):
                mod.audit([archive])

    def test_reject_unexpected_c5_name_in_source_folder(self):
        archive = self.archive([("decoded_c5/unexpected.c5", self.fixture())])
        with self.assertRaisesRegex(ValueError, "noncanonical"):
            mod.audit([archive])

    def test_atomic_private_report_does_not_truncate_hardlink(self):
        if IS_WINDOWS:
            self.skipTest("Hardlinks and 0o600 permissions not reliably testable on Windows")
        with tempfile.TemporaryDirectory() as directory:
            original = pathlib.Path(directory) / "original.txt"
            original.write_text("must stay unchanged")
            report = pathlib.Path(directory) / "private.json"
            os.link(original, report)
            mod.write_private_report(report, {"models": {"p000": {"sha256": "synthetic"}}})
            self.assertEqual(original.read_text(), "must stay unchanged")
            self.assertEqual(json.loads(report.read_text())["models"]["p000"]["sha256"],
                             "synthetic")
            self.assertEqual(stat.S_IMODE(report.stat().st_mode), 0o600)

    def test_refuse_symlink_report_destination(self):
        if IS_WINDOWS:
            self.skipTest("Symlinks not reliably testable on Windows")
        with tempfile.TemporaryDirectory() as directory:
            destination = pathlib.Path(directory) / "destination.txt"
            destination.write_text("unchanged")
            link = pathlib.Path(directory) / "private.json"
            link.symlink_to(destination)
            with self.assertRaisesRegex(ValueError, "symlink"):
                mod.write_private_report(link, {})
            self.assertEqual(destination.read_text(), "unchanged")

    def test_private_report_mode_and_location(self):
        if IS_WINDOWS:
            # On Windows, just test that the report is written and readable
            with tempfile.TemporaryDirectory() as directory:
                report = pathlib.Path(directory) / "private" / "report.json"
                mod.write_private_report(report, {"models": {"p000": {"sha256": "synthetic"}}})
                self.assertIn("synthetic", report.read_text())
        else:
            with tempfile.TemporaryDirectory() as directory:
                report = pathlib.Path(directory) / "private" / "report.json"
                mod.write_private_report(report, {"models": {"p000": {"sha256": "synthetic"}}})
                self.assertEqual(stat.S_IMODE(os.stat(report).st_mode), 0o600)
                self.assertIn("synthetic", report.read_text())
            with self.assertRaisesRegex(ValueError, "outside the public repository"):
                mod.write_private_report(ROOT / "c180-private-report.json", {})

if __name__=="__main__":unittest.main()
