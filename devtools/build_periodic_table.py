"""Generate MAT data from NIST using only the Python standard library.

Run from any directory: python3 devtools/build_periodic_table.py
Use --isotopes-html, --ionization-csv and --ionization-info-html for offline
regeneration from previously downloaded responses. No build-time network is needed.
"""

import argparse
import csv
from datetime import datetime, timezone
from decimal import Decimal
import hashlib
from html import unescape
from html.parser import HTMLParser
import io
import json
import math
from pathlib import Path
import re
from urllib.parse import urlencode
from urllib.request import Request, urlopen

ISOTOPE_URL = "https://physics.nist.gov/cgi-bin/Compositions/stand_alone.pl"
ASD_BASE = "https://physics.nist.gov/cgi-bin/ASD/ie.pl"
ASD_PARAMS = dict(spectra="H-Og", units="1", format="2", order="0", at_num_out="on",
                  ion_charge_out="on", sp_name_out="on", e_out="0", unc_out="on", biblio="on")
IONIZATION_URL = ASD_BASE + "?" + urlencode(ASD_PARAMS)
INFO_URL = ASD_BASE + "?" + urlencode(dict(spectra="H", units="1", format="0", at_num_out="on",
                                          ion_charge_out="on", e_out="0", unc_out="on"))


class TableRows(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.rows, self.row, self.cell = [], [], None

    def handle_starttag(self, tag, attrs):
        if tag == "tr":
            self.row = []
        elif tag == "td":
            self.cell = [dict(attrs), ""]

    def handle_data(self, data):
        if self.cell is not None:
            self.cell[1] += data

    def handle_endtag(self, tag):
        if tag == "td" and self.cell is not None:
            self.row.append(self.cell)
            self.cell = None
        elif tag == "tr":
            self.rows.append(self.row)
            self.row = []


def nist_number(text):
    """Return value, absolute parenthesized uncertainty, and extrapolation flag."""
    text = re.sub(r"\s+", "", unescape(text))
    if not text:
        return None, None, False
    match = re.fullmatch(r"([0-9]+(?:\.[0-9]*)?)(?:\(([0-9]+)#?\))?(#?)", text)
    if not match:
        raise ValueError(f"Unrecognized NIST number: {text!r}")
    number = Decimal(match[1])
    uncertainty = None if match[2] is None else float(Decimal(match[2]).scaleb(number.as_tuple().exponent))
    return float(number), uncertainty, "#" in text


def parse_isotopes(html):
    parser = TableRows()
    parser.feed(html)
    isotopes, representatives, seen = [], [], set()
    z, symbol = None, None
    for cells in parser.rows:
        right = [text.strip() for attrs, text in cells if attrs.get("align") == "right"]
        if len(right) == 2:
            z, a = map(int, right)
            symbol = next(text.strip() for attrs, text in cells if attrs.get("align") == "center")
            for _, text in cells:
                if re.fullmatch(r"\s*\[\d+\]\s*", text):
                    representatives.append((symbol, int(text.strip()[1:-1])))
        elif len(right) == 1:
            a = int(right[0])
        else:
            continue
        values = [text for attrs, text in cells if "align" not in attrs]
        mass, mass_unc, estimated = nist_number(values[0])
        abundance, abundance_unc, _ = nist_number(values[1])
        if (z, a) in seen or z is None or mass is None or not math.isfinite(mass) or mass <= 0:
            raise ValueError("Invalid or duplicate isotope row")
        seen.add((z, a))
        if abundance is not None and not 0 <= abundance <= 1:
            raise ValueError("Invalid isotope abundance")
        # Preserve the legacy five leading fields. Blank abundance means no
        # representative natural composition, not a measured zero uncertainty.
        isotopes.append((symbol, z, a, mass, abundance or 0.0, mass_unc, abundance_unc, estimated))
    for symbol, a in representatives:
        if not any(row[0] == symbol and row[2] == a for row in isotopes):
            raise ValueError(f"Representative isotope missing: {symbol}-{a}")
    return isotopes, representatives


def spreadsheet_text(value):
    value = value.strip()
    return value[2:-1] if value.startswith('="') and value.endswith('"') else value


def parse_ionization(text):
    reader = csv.DictReader(io.StringIO(text))
    required = {"At. num", "Ion Charge", "Prefix", "Suffix", "Sp. Name", "References",
                "Ionization Energy (a) (eV)", "Uncertainty (b) (eV)"}
    if not required.issubset(reader.fieldnames or []):
        raise ValueError("Unexpected NIST ASD CSV schema")
    rows, seen = [], set()
    for record in reader:
        row = {key: spreadsheet_text(value or "") for key, value in record.items() if key is not None}
        if not row["At. num"].isdigit():
            continue  # NIST's explanatory footer
        z, charge = int(row["At. num"]), int(row["Ion Charge"])
        if not 1 <= z <= 118 or not 0 <= charge < z or (z, charge) in seen:
            raise ValueError("Invalid or duplicate ionization stage")
        seen.add((z, charge))
        energy_text, uncertainty_text = row["Ionization Energy (a) (eV)"], row["Uncertainty (b) (eV)"]
        energy = float(energy_text) if energy_text else None
        uncertainty = float(uncertainty_text) if uncertainty_text else None
        if energy is not None and (not math.isfinite(energy) or energy <= 0):
            raise ValueError("Invalid ionization energy")
        if uncertainty is not None and (not math.isfinite(uncertainty) or uncertainty < 0):
            raise ValueError("Invalid ionization uncertainty")
        markers = (row["Prefix"], row["Suffix"])
        methods = {("", ""): "EVALUATED", ("(", ")"): "THEORETICAL", ("[", "]"): "SEMIEMPIRICAL"}
        if markers not in methods:
            raise ValueError(f"Unknown NIST energy classification: {markers}")
        method = methods[markers] if energy is not None else "UNKNOWN"
        rows.append((z, charge, energy, uncertainty, method, row["References"], energy_text, uncertainty_text))
    return sorted(rows)


def cpp_optional(value):
    return "std::nullopt" if value is None else repr(value)


def periodic_header(isotopes, representatives, digest):
    rep_rows = "\n".join(f'        {{"{symbol}", {a}}},' for symbol, a in representatives)
    iso_rows = "\n".join(
        f'        {{"{symbol}", {z}, {a}, {mass!r}, {abundance!r}, {cpp_optional(mu)}, '
        f'{cpp_optional(au)}, {str(estimated).lower()}}},'
        for symbol, z, a, mass, abundance, mu, au, estimated in isotopes)
    return f'''// Generated by devtools/build_periodic_table.py; do not edit.
// NIST source: {ISOTOPE_URL}
// Response SHA-256: {digest}
#ifndef MAT_PERIODIC_TABLE_H
#define MAT_PERIODIC_TABLE_H
#include <array>
#include <optional>
#include <string_view>
namespace snt::mat {{
    inline constexpr std::string_view PT_SOURCE_URL = "{ISOTOPE_URL}";
    inline constexpr std::string_view PT_SOURCE_SHA256 = "{digest}";
    inline constexpr std::array<std::string_view, 2> PT_HEADER = {{"Z", "A"}};
    struct Isotope {{
        std::string_view symbol;
        unsigned int protons;
        unsigned int isotope_number;
        double relative_atomic_mass;
        double natural_abundance;
        std::optional<double> mass_uncertainty_u;
        std::optional<double> abundance_uncertainty;
        bool mass_extrapolated;
    }};
    struct RepresentativeIsotope {{
        std::string_view symbol;
        unsigned int isotope_number;
    }};
    inline constexpr std::array<RepresentativeIsotope, {len(representatives)}> PT_REPRESENTATIVE = {{{{
{rep_rows}
    }}}};
    inline constexpr std::array<Isotope, {len(isotopes)}> PT_DATA = {{{{
{iso_rows}
    }}}};
    inline constexpr size_t PT_NUM_DATA = PT_DATA.size();
    inline constexpr size_t PT_NUM_REPRESENTATIVE = PT_REPRESENTATIVE.size();
}} // namespace snt::mat
#endif
'''


def ionization_header(rows, digest, version):
    data = "\n".join(
        f'        {{{z}, {charge}, {cpp_optional(energy)}, {cpp_optional(uncertainty)}, '
        f'IonizationMethod::{method}, {json.dumps(refs)}, {json.dumps(energy_text)}, {json.dumps(uncertainty_text)}}},'
        for z, charge, energy, uncertainty, method, refs, energy_text, uncertainty_text in rows)
    return f'''// Generated by devtools/build_periodic_table.py; do not edit.
// NIST ASD version {version}; response SHA-256: {digest}
#ifndef MAT_IONIZATION_TABLE_H
#define MAT_IONIZATION_TABLE_H
#include <array>
#include <snt/mat/ionization.h>
namespace snt::mat::detail {{
    inline constexpr std::string_view IONIZATION_VERSION = "{version}";
    inline constexpr std::array<IonizationEnergy, {len(rows)}> IONIZATION_DATA = {{{{
{data}
    }}}};
}} // namespace snt::mat::detail
#endif
'''


def read_source(path, url):
    if path:
        return Path(path).read_bytes()
    with urlopen(Request(url, headers={"User-Agent": "SciNumTools-MAT-data-importer"}), timeout=60) as response:
        return response.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--isotopes-html", type=Path)
    parser.add_argument("--ionization-csv", type=Path)
    parser.add_argument("--ionization-info-html", type=Path)
    parser.add_argument("--snapshot-dir", type=Path, help="Save exact input responses for offline regeneration")
    parser.add_argument("--output-dir", type=Path, default=Path(__file__).resolve().parents[1] / "include/snt/mat")
    args = parser.parse_args()
    inputs = [(args.isotopes_html, ISOTOPE_URL), (args.ionization_csv, IONIZATION_URL),
              (args.ionization_info_html, INFO_URL)]
    responses = [read_source(path, url) for path, url in inputs]
    hashes = [hashlib.sha256(data).hexdigest() for data in responses]
    isotopes, representatives = parse_isotopes(responses[0].decode("utf-8"))
    energies = parse_ionization(responses[1].decode("utf-8-sig"))
    if len(isotopes) < 300 or len({row[1] for row in isotopes}) != 118:
        raise ValueError("Incomplete isotope response; refusing to replace generated data")
    if len(energies) < 5000 or not {(1, 0), (92, 0), (92, 91)}.issubset({row[:2] for row in energies}):
        raise ValueError("Incomplete ASD response; refusing to replace generated data")
    info = re.sub(r"<[^>]+>", "", unescape(responses[2].decode("utf-8")))
    version = re.search(r"ver\.\s*([0-9]+\.[0-9]+)", info)
    if not version:
        raise ValueError("NIST ASD version missing from citation response")
    if args.snapshot_dir:
        args.snapshot_dir.mkdir(parents=True, exist_ok=True)
        for name, data in zip(("isotopes.html", "ionization.csv", "ionization-info.html"), responses):
            (args.snapshot_dir / name).write_bytes(data)
    manifest = dict(retrieved_utc=datetime.now(timezone.utc).isoformat(), asd_version=version[1],
                    sources=[dict(url=url, sha256=digest) for (_, url), digest in zip(inputs, hashes)],
                    isotopes=len(isotopes), ionization_stages=len(energies),
                    known_ionization_energies=sum(row[2] is not None for row in energies))
    # Validate every response before replacing any output; individual files use atomic renames.
    outputs = {"periodic_table.h": periodic_header(isotopes, representatives, hashes[0]),
               "ionization_table.h": ionization_header(energies, hashes[1], version[1]),
               "element_data_sources.json": json.dumps(manifest, indent=2) + "\n"}
    args.output_dir.mkdir(parents=True, exist_ok=True)
    for name, content in outputs.items():
        destination = args.output_dir / name
        staging = destination.with_suffix(destination.suffix + ".tmp")
        staging.write_text(content, encoding="utf-8")
        staging.replace(destination)
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
