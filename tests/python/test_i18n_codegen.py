"""Tests for tools/i18n_codegen.py escaping.

Run from the repository root: python -m unittest discover -s tests/python -v
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import i18n_codegen  # noqa: E402


class EscapeCppTests(unittest.TestCase):
    def test_astral_characters_use_the_eight_digit_form(self) -> None:
        # \ud83d\ude00 is a universal character name in the surrogate range: ill-formed C++.
        self.assertEqual(i18n_codegen.escape_cpp("\U0001F600"), "\\U0001f600")

    def test_bmp_and_ascii(self) -> None:
        self.assertEqual(i18n_codegen.escape_cpp('a"\\\n\u00e9'), 'a\\"\\\\\\n\\u00e9')

    def test_no_surrogate_escapes_in_the_generated_header(self) -> None:
        header = (Path(__file__).resolve().parents[2] / "src" / "i18n_generated.h").read_text(encoding="utf-8")
        self.assertIsNone(re.search(r"\\u[dD][89a-fA-F][0-9a-fA-F]{2}", header))


if __name__ == "__main__":
    unittest.main()
