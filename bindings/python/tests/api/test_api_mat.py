import pytest
from scinumtools3.puq import Quantity

mat = pytest.importorskip("scinumtools3.api.mat")


def test_element():
    command = mat.MATElement("C{13+2}")
    result = command.execute()

    assert result.element.expression == "C{13+2}"
    assert result.element.charge == 2
    assert result.element.electrons == 4
    assert mat.quantity_value(result.element.mass, "u") == pytest.approx(13.002258, abs=1e-6)


def test_substance():
    command = mat.MATSubstance("H2O")
    result = command.execute()

    assert result.formula == "H2O"
    assert len(result.composite.components) == 2
    assert mat.quantity_value(result.composite.sum.mass, "u") == pytest.approx(18.015286, abs=1e-6)
    assert result.composite.sum.protons == pytest.approx(10)


def test_material_with_matter():
    matter = mat.MatterSpec()
    matter.mass_density = Quantity(1.02, "g/cm3")
    matter.volume = Quantity(1, "L")

    command = mat.MATMaterial("0.965 <H2O> 0.035 <NaCl>")
    command.argument_normalization("mass_fraction")
    command.argument_matter(matter)
    result = command.execute()

    assert result.normalization == mat.Norm.MASS_FRACTION
    assert mat.normalization_name(result.normalization) == "mass_fraction"
    assert result.reference_count == pytest.approx(1)
    assert result.matter.mass is not None
    assert mat.quantity_value(result.matter.mass, "g") == pytest.approx(1020, abs=1e-9)
    assert len(result.matter.components) == 2


def test_default_isotope_mode():
    command = mat.MATElement("Cm")
    command.argument_natural(False)
    result = command.execute()

    assert result.element.selection == mat.IsotopeSelection.DEFAULT
    assert not result.element.natural


def test_invalid_formula():
    with pytest.raises(RuntimeError):
        mat.MATSubstance("H2O)").execute()


def test_individual_arguments():
    command = mat.MATSubstance("H2O")
    command.argument_natural(False)
    command.argument_mass_density(Quantity(1.0, "g/cm3"))
    command.argument_volume(Quantity(1.0, "L"))

    result = command.execute()
    assert result.matter.mass is not None
    assert mat.quantity_value(result.matter.mass, "g") == pytest.approx(1000, abs=1e-9)


def test_enum_normalization():
    command = mat.MATMaterial("0.965 <H2O> 0.035 <NaCl>")
    command.argument_normalization(mat.Norm.MASS_FRACTION)
    result = command.execute()

    assert result.normalization == mat.Norm.MASS_FRACTION


def test_invalid_normalization():
    command = mat.MATMaterial("H2O")
    with pytest.raises(RuntimeError, match="normalization"):
        command.argument_normalization("molarity")
