"""Verify complete PDF appendices, including a two-page quick reference."""

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


@unittest.skipUnless(shutil.which("gs"), "Ghostscript is required")
class CheatsheetAppendixTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="snt appendix café ")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def pdf(self, name, pages):
        source = self.root / f"{name}.ps"
        output = self.root / f"{name}.pdf"
        commands = ["%!PS-Adobe-3.0", "/Helvetica findfont 12 scalefont setfont"]
        for text in pages:
            commands.append(f"72 720 moveto ({text}) show showpage")
        source.write_text("\n".join(commands) + "\n", encoding="utf-8")
        subprocess.run(
            ["gs", "-q", "-dBATCH", "-dNOPAUSE", "-sDEVICE=pdfwrite",
             f"-sOutputFile={output}", str(source)],
            check=True, capture_output=True,
        )
        return output

    def check_appendix(self, spec, flyer):
        scripts = Path(__file__).resolve().parents[1] / "dipl/cheatsheet"
        return subprocess.run(
            [sys.executable, "-c", """
import sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
from check_outputs import _check_appendix
_check_appendix(Path(sys.argv[2]), Path(sys.argv[3]))
""", str(scripts), str(spec), str(flyer)],
            capture_output=True, text=True, encoding="utf-8",
        )

    def test_one_and_two_page_appendices(self):
        for pages in (["DIPL and PUEL quick reference"],
                      ["DIPL and PUEL quick reference", "Remaining examples and versions"]):
            with self.subTest(pages=len(pages)):
                flyer = self.pdf("reference", pages)
                spec = self.pdf("specification", ["Language specification", *pages])
                result = self.check_appendix(spec, flyer)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_missing_stale_reordered_and_nonterminal_pages(self):
        pages = ["DIPL and PUEL quick reference", "Remaining examples and versions"]
        flyer = self.pdf("reference", pages)
        cases = {
            "missing-first": [pages[1]],
            "missing-last": [pages[0]],
            "stale-first": ["DIPL and PUEL quick reference with old examples", pages[1]],
            "stale-last": [pages[0], "Outdated examples and versions"],
            "reordered": list(reversed(pages)),
            "nonterminal": [*pages, "Unexpected trailing page"],
        }
        for name, appendix in cases.items():
            with self.subTest(case=name):
                spec = self.pdf("specification", ["Language specification", *appendix])
                result = self.check_appendix(spec, flyer)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("is missing or stale", result.stderr)


if __name__ == "__main__":
    unittest.main()
