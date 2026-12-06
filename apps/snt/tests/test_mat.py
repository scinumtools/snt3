import re

import pytest
from conftest import checked


def table_rows(text, header):
    lines = text.splitlines()
    start = next((index for index, line in enumerate(lines) if line.startswith(header)), None)
    assert start is not None, (header, text)
    rows = []
    for line in lines[start + 2:]:
        if not line.strip():
            break
        rows.append(line.split())
    return rows


def leading_number(text):
    match = re.match(r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:e[-+]?\d+)?", text)
    assert match, text
    return float(match.group(0))


def row_by_name(rows, name):
    return next(row for row in rows if row[0] == name)


def test_mat_help(cli):
    page = checked(cli("mat"))
    assert page == checked(cli("mat", "--help"))
    for fragment in ("Module: Materials (MAT)", "Commands:", "Options:", "Examples:", "Fields:", "--field NAME"):
        assert fragment in page
    for command in ("element", "substance", "material"):
        assert command in page


def test_dipl_materials_collection_is_explicit(cli, tmp_path):
    code = 'formula str = "H2O"\nwater mat_substance({?formula})\n'
    baseline = cli("dip", "parse", "--input", "string", code, "--print")
    assert baseline.returncode != 0 and b"Unknown" in baseline.stderr
    result = checked(cli("dip", "parse", "--functions", "materials", "--input", "string", code,
                         "--request", "water.protons", "--value"))
    assert float(result) == 10
    for collection in ("missing", "mat"):
        invalid = cli("dip", "parse", "--functions", collection, "--input", "string", "value int = 1")
        assert invalid.returncode != 0 and b"Unknown DIPL function module" in invalid.stderr
    assert cli("dip", "parse", "--functions", "--input", "string", "value int = 1").returncode != 0
    path = tmp_path / "material model μ.dip"
    path.write_text(code, encoding="utf-8")
    snapshot = tmp_path / "material snapshot.diph5"
    checked(cli("dip", "parse", "--input", "file", path, "--functions", "materials",
                "--functions", "materials", "--save", snapshot))
    result = checked(cli("dip", "parse", "--load", snapshot, "--request", "water.protons", "--value"))
    assert float(result) == 10
    invalid = cli("dip", "parse", "--load", snapshot, "--functions", "materials")
    assert invalid.returncode != 0
    output = tmp_path / "materials.json"
    checked(cli("report", "--input", "file", path, "--functions", "materials", "--format", "json", "--output", output))
    assert "water.protons" in output.read_text(encoding="utf-8")


def test_mat_element(cli):
    carbon = checked(cli("mat", "element", "C{13+2}"))
    assert re.search(r"^Element\s+C\{13\+2\}$", carbon, re.MULTILINE)
    assert re.search(r"^Isotope selection\s+explicit$", carbon, re.MULTILINE)
    assert re.search(r"^Declared isotope\s+13$", carbon, re.MULTILINE)
    assert re.search(r"^Charge\s+\+2$", carbon, re.MULTILINE)
    assert re.search(r"^Electrons\s+4$", carbon, re.MULTILINE)
    assert "13.002258" in carbon

    proton = checked(cli("mat", "element", "H{1+1}"))
    assert re.search(r"^Charge\s+\+1$", proton, re.MULTILINE)
    assert re.search(r"^Electrons\s+0$", proton, re.MULTILINE)
    assert re.search(r"^Mass\s+1\.0072765\*u$", proton, re.MULTILINE)

    hydride = checked(cli("mat", "element", "H{1-1}"))
    assert re.search(r"^Charge\s+-1$", hydride, re.MULTILINE)
    assert re.search(r"^Electrons\s+2$", hydride, re.MULTILINE)
    assert re.search(r"^Mass\s+1\.0083736\*u$", hydride, re.MULTILINE)

    for particle, mass in (("[p]", "1.0072765"), ("[n]", "1.0086649"), ("[e]", "5.4857991e-4")):
        result = checked(cli("mat", "element", particle))
        assert re.search(rf"^Mass\s+{re.escape(mass)}\*u$", result, re.MULTILINE)
        assert "{m_" not in result

    boron = checked(cli("mat", "element", "B", "--natural"))
    assert "natural abundance" in boron
    assert re.search(r"^Effective isotope number\s+10\.801", boron, re.MULTILINE)
    assert "10.811028" in boron

    curium = checked(cli("mat", "element", "Cm", "--default-isotopes"))
    assert "default isotope" in curium
    assert re.search(r"^Effective isotope number\s+243$", curium, re.MULTILINE)
    assert "243.06139" in curium

    for symbol, isotope in (("Tc", 98), ("Rn", 222), ("Ra", 226), ("Np", 237)):
        result = checked(cli("mat", "element", symbol, "--default-isotopes"))
        assert re.search(rf"^Effective isotope number\s+{isotope}$", result, re.MULTILINE)


def test_mat_substance_composition(cli):
    water = checked(cli("mat", "substance", "H2O"))
    assert re.search(r"^Substance\s+H2O$", water, re.MULTILINE)
    assert re.search(r"^Formula mass\s+18\.015286\*u$", water, re.MULTILINE)
    assert re.search(r"^Protons per formula unit\s+10$", water, re.MULTILINE)

    rows = table_rows(water, "Component")
    hydrogen = row_by_name(rows, "H")
    oxygen = row_by_name(rows, "O")
    total = row_by_name(rows, "sum")
    assert float(hydrogen[1]) == pytest.approx(2.0)
    assert float(oxygen[1]) == pytest.approx(1.0)
    assert float(hydrogen[2]) == pytest.approx(2.0 / 3.0, rel=1e-7)
    assert float(oxygen[2]) == pytest.approx(1.0 / 3.0, rel=1e-7)
    assert float(hydrogen[3]) + float(oxygen[3]) == pytest.approx(1.0, rel=1e-7)
    assert float(total[2]) == pytest.approx(1.0)
    assert float(total[3]) == pytest.approx(1.0)


def test_mat_substance_matter(cli):
    water = checked(
        cli(
            "mat", "substance", "H2O", "--default-isotopes",
            "--mass-density", "997*kg/m3", "--volume", "1*L",
        )
    )
    assert re.search(r"^Mass\s+997\*g$", water, re.MULTILINE)
    assert re.search(r"^Mass density\s+0\.997\*g\*cm-3$", water, re.MULTILINE)
    assert re.search(r"^Total species number density\s+1\.0000921e23\*cm-3$", water, re.MULTILINE)

    rows = table_rows(water, "Species")
    hydrogen = row_by_name(rows, "H")
    oxygen = row_by_name(rows, "O")
    total = row_by_name(rows, "sum")
    total_number_density = float(total[1].split("*")[0])
    assert float(hydrogen[1].split("*")[0]) == pytest.approx(2.0 * total_number_density / 3.0, rel=1e-6)
    assert float(oxygen[1].split("*")[0]) == pytest.approx(total_number_density / 3.0, rel=1e-6)
    assert leading_number(hydrogen[2]) + leading_number(oxygen[2]) == pytest.approx(0.997, rel=1e-6)
    assert leading_number(total[2]) == pytest.approx(0.997, rel=1e-6)
    assert leading_number(total[4]) == pytest.approx(997.0, rel=1e-6)


def test_mat_selected_fields(cli):
    assert checked(cli("mat", "element", "C{13+2}", "--field", "charge", "--field", "mass")) == (
        "+2\n13.002258*u\n"
    )
    assert checked(cli("mat", "substance", "H2O", "--field", "formula_mass")) == "18.015286*u\n"
    assert checked(cli("mat", "substance", "H2O", "--field", "formula", "--field", "component_count")) == (
        "H2O\n2\n"
    )
    assert checked(
        cli("mat", "substance", "H2O", "--mass-density", "997*kg/m3", "--volume", "1*L",
            "--field", "matter_mass")
    ) == "997*g\n"
    assert checked(
        cli("mat", "material", "2 <H2O> 3 <NaCl>", "--norm", "number", "--field", "mean_species_mass")
    ) == "42.271739*u\n"


def test_mat_material_normalization_and_matter(cli):
    mixture = checked(cli("mat", "material", "0.2 <H2O> 0.8 <NaCl>"))
    assert re.search(r"^Normalization\s+number_fraction$", mixture, re.MULTILINE)
    rows = table_rows(mixture, "Component")
    water = row_by_name(rows, "H2O")
    salt = row_by_name(rows, "NaCl")
    assert float(water[1]) == pytest.approx(0.2)
    assert float(water[2]) == pytest.approx(0.2)
    assert float(salt[1]) == pytest.approx(0.8)
    assert float(salt[2]) == pytest.approx(0.8)

    batch = checked(cli("mat", "material", "2 <H2O> 3 <NaCl>", "--norm", "number"))
    assert re.search(r"^Reference species count\s+5$", batch, re.MULTILINE)
    assert re.search(r"^Reference batch mass\s+211\.35869\*u$", batch, re.MULTILINE)
    assert re.search(r"^Mean species mass\s+42\.271739\*u$", batch, re.MULTILINE)

    brine = checked(
        cli(
            "mat", "material", "0.965 <H2O> 0.035 <NaCl>", "--norm", "mass_fraction",
            "--mass-density", "1.02*g/cm3", "--volume", "1*L",
        )
    )
    assert re.search(r"^Normalization\s+mass_fraction$", brine, re.MULTILINE)
    assert re.search(r"^Mass\s+1\.02e3\*g$", brine, re.MULTILINE)

    composition = table_rows(brine, "Component")
    water = row_by_name(composition, "H2O")
    salt = row_by_name(composition, "NaCl")
    assert float(water[3]) == pytest.approx(0.965, rel=1e-7)
    assert float(salt[3]) == pytest.approx(0.035, rel=1e-7)
    assert float(water[3]) + float(salt[3]) == pytest.approx(1.0, rel=1e-7)

    species = table_rows(brine, "Species")
    water = row_by_name(species, "H2O")
    salt = row_by_name(species, "NaCl")
    total = row_by_name(species, "sum")
    assert leading_number(water[2]) == pytest.approx(0.965 * 1.02, rel=1e-6)
    assert leading_number(salt[2]) == pytest.approx(0.035 * 1.02, rel=1e-6)
    assert leading_number(total[2]) == pytest.approx(1.02, rel=1e-6)
    assert leading_number(total[4]) == pytest.approx(1020.0, rel=1e-6)


def test_mat_matter_validation(cli):
    rounded = checked(
        cli(
            "mat", "substance", "H2O", "--mass-density", "0.997*g/cm3",
            "--number-density", "3.3327665e22*cm-3",
        )
    )
    assert re.search(r"^Mass density\s+0\.997\*g\*cm-3$", rounded, re.MULTILINE)


def test_mat_particle_charges_and_ion_mass_model(cli):
    for particle, charge in (("[p]", r"\+1"), ("[n]", "0"), ("[e]", "-1")):
        result = checked(cli("mat", "element", particle))
        assert re.search(rf"^Charge\s+{charge}$", result, re.MULTILINE)
        assert "Mass approximation" not in result
    for command, expression in (("element", "U{238+47}"), ("substance", "H{1+1}"),
                                ("material", "<H{1+1}>")):
        result = checked(cli("mat", command, expression))
        assert "Mass correction" in result
        assert "NIST reference ionization energies applied" in result
        assert "Mass approximation" not in result
    for command, expression in (("element", "Og{294+1}"), ("substance", "H{1-1}"),
                                ("material", "<H{1-1}>")):
        result = checked(cli("mat", command, expression))
        assert "Mass approximation" in result
        assert "digits do not imply accuracy" in result
        assert "Mass correction" not in result
    mixed = checked(cli("mat", "material", "<H{1+1}> <H{1-1}>"))
    assert "Mass correction" in mixed and "Mass approximation" in mixed
    helium = checked(cli("mat", "element", "He{4+2}"))
    assert re.search(r"^Ionization energy sum\s+79\.005155\*eV$", helium, re.MULTILINE)


@pytest.mark.parametrize(
    "args,fragment",
    [
        (("mat", "element", "Cm"), b"natural abundance"),
        (("mat", "element", "Xx"), b"Unknown element"),
        (("mat", "material", "0.2 <H2O> 0.8 <NaCl>", "--norm", "bogus"), b"normalization mode"),
        (("mat", "material", "0.2 <H2O> 0.8 <NaCl>", "--natural", "--default-isotopes"),
         b"mutually exclusive"),
        (("mat", "element", "C", "--number-density"), b"requires exactly one value"),
        (("mat", "substance", "H2O", "--field"), b"requires exactly one field name"),
        (("mat", "substance", "H2O", "--field", "bogus"), b"not available for this MAT result"),
        (("mat", "substance", "H2O", "--field", "matter_mass"), b"not available for this MAT result"),
        (("mat", "element", "C", "--bogus"), b"Unknown option"),
        (("mat", "substance"), b"requires an expression"),
        (("mat", "unknown", "C"), b"Unknown MAT command"),
        (("mat", "material", "0.2 <H2O", "--norm", "number"), b"Invalid material expression"),
        (("mat", "material", "1e308 <H2O> 1e308 <NaCl>"), b"Invalid composition"),
        (("mat", "material", "1e308 * 1e308 * <H2O>"), b"Invalid material composition"),
        (("mat", "element", "H{1+2}"), b"Invalid charge state"),
        (("mat", "element", "H{0}"), b"Invalid isotope number"),
        (("mat", "substance", "D{3}"), b"Conflicting isotope alias"),
        (("mat", "substance", "H65536*65537"), b"Invalid stoichiometric count"),
        (("mat", "substance", "H2147483647H"), b"Invalid stoichiometric count"),
        (("mat", "substance", "H2O", "--mass-density", "[1,-1]*g/cm3"), b"Scalar quantity required"),
        (("mat", "substance", "H2O", "--volume", "1/0*L"), b"Non-finite matter quantity"),
        (("mat", "substance", "H2O", "--volume", "0/0*L"), b"Non-finite matter quantity"),
    ],
)
def test_mat_errors(cli, args, fragment):
    result = cli(*args)
    assert result.returncode == 2
    assert fragment in result.stderr, result.stderr.decode(errors="replace")
