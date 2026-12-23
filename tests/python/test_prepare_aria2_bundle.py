"""Tests for tools/prepare_aria2_bundle.py: the network is faked, the checksum handling is real.

Run from the repository root: python -m unittest discover -s tests/python -v
"""

from __future__ import annotations

import hashlib
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import prepare_aria2_bundle  # noqa: E402


class LoadZipTests(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.zip_path = Path(self.tmp.name) / "aria2.zip"
        self.data = b"pretend zip bytes"
        self.digest = hashlib.sha256(self.data).hexdigest()

    def test_a_matching_cached_zip_is_used_without_the_network(self) -> None:
        self.zip_path.write_bytes(self.data)
        with mock.patch.object(prepare_aria2_bundle, "download_zip", side_effect=AssertionError("network used")):
            self.assertEqual(prepare_aria2_bundle.load_zip("https://x/aria2.zip", self.digest, self.zip_path), self.data)

    def test_a_tampered_cached_zip_is_replaced_by_a_verified_download(self) -> None:
        self.zip_path.write_bytes(b"tampered")
        with mock.patch.object(prepare_aria2_bundle, "download_zip", return_value=self.data) as download:
            result = prepare_aria2_bundle.load_zip("https://x/aria2.zip", self.digest, self.zip_path)
        download.assert_called_once()
        self.assertEqual(result, self.data)
        self.assertEqual(self.zip_path.read_bytes(), self.data)

    def test_a_first_build_downloads_and_keeps_the_zip(self) -> None:
        with mock.patch.object(prepare_aria2_bundle, "download_zip", return_value=self.data):
            prepare_aria2_bundle.load_zip("https://x/aria2.zip", self.digest, self.zip_path)
        self.assertEqual(self.zip_path.read_bytes(), self.data)

    def test_a_wrong_download_is_refused_and_not_kept(self) -> None:
        response = mock.MagicMock()
        response.__enter__.return_value.read.return_value = self.data
        with mock.patch.object(prepare_aria2_bundle.urllib.request, "urlopen", return_value=response):
            with self.assertRaises(SystemExit):
                prepare_aria2_bundle.load_zip("https://x/aria2.zip", "0" * 64, self.zip_path)
        self.assertFalse(self.zip_path.exists())


if __name__ == "__main__":
    unittest.main()
