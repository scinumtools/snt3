"""Check the specification appendix and published Sphinx download."""

from __future__ import annotations

import argparse
from pathlib import Path

from build import _page_count, _pdf_text
from versions import ROOT, resolve


def _check_appendix(spec: Path, flyer: Path) -> str:
    pages = _page_count(flyer)
    last = _page_count(spec)
    if pages < 1 or last < pages:
        raise RuntimeError("The specification does not contain the complete cheat-sheet appendix")
    appendix = []
    for page in range(1, pages + 1):
        spec_page = last - pages + page
        expected = _pdf_text(flyer, page, page)
        actual = _pdf_text(spec, spec_page, spec_page)
        if "".join(expected.split()) != "".join(actual.split()):
            raise RuntimeError(f"The specification cheat-sheet appendix page {page} is missing or stale")
        appendix.append(actual)
    text = "\n".join(appendix)
    if "DIPL" not in text or "PUEL" not in text or "quickreference" not in "".join(text.lower().split()):
        raise RuntimeError("The specification does not end with the cheat-sheet appendix")
    return text


def check(html_dir: Path) -> None:
    flyer = ROOT / "docs/dipl/cheatsheet/dipl-cheatsheet.pdf"
    spec = ROOT / "build/dipl-specification.pdf"
    published = html_dir / "dipl-cheatsheet.pdf"
    index = html_dir / "dipl/index.html"
    if not published.is_file() or published.read_bytes() != flyer.read_bytes():
        raise RuntimeError("Sphinx did not publish the prebuilt cheat-sheet PDF")
    for language in ("dipl", "puel", "diph5"):
        filename = f"{language}-specification.pdf"
        built = (ROOT / "build" / filename).read_bytes()
        for target in (
            ROOT / "docs" / language / filename,
            ROOT / "docs/source/_static" / filename,
            html_dir / "_static" / filename,
        ):
            if not target.is_file() or target.read_bytes() != built:
                raise RuntimeError(f"The {language.upper()} specification copy is missing or stale: {target}")
    html = index.read_text(encoding="utf-8")
    if "../dipl-cheatsheet.pdf" not in html or "../_static/dipl-specification.pdf" not in html:
        raise RuntimeError("The DIPL page is missing a reference download link")
    text = _check_appendix(spec, flyer)
    for name, version in resolve(require_commit=False).items():
        if version not in text:
            raise RuntimeError(f"The specification appendix is missing {name.upper()} {version}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html_dir", type=Path)
    check(parser.parse_args().html_dir)
    print("Specification appendix and Sphinx download are current")
