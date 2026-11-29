import pytest

import scinumtools3.mat as mat
from scinumtools3.api.mat import quantity_value
from scinumtools3.puq import Quantity


def test_element_object():
    element = mat.Element("C{13+2}")

    assert element.symbol == "C"
    assert element.charge == 2
    assert element.data().electrons == 4
    assert quantity_value(element.data().mass, "u") == pytest.approx(13.002258, abs=1e-6)


def test_substance_object_and_matter():
    matter = mat.MatterSpec()
    matter.mass_density = Quantity(997, "kg/m3")
    matter.volume = Quantity(1, "L")
    substance = mat.Substance("H2O", matter=matter)

    assert substance.formula == "H2O"
    assert len(substance.data_composite().components) == 2
    assert substance.data_composite().sum.protons == pytest.approx(10)
    assert substance.mass().to_string() == "997*g"


def test_material_object():
    matter = mat.MatterSpec()
    matter.mass_density = Quantity(1.02, "g/cm3")
    matter.volume = Quantity(1, "L")
    material = mat.Material(
        "0.965 <H2O> 0.035 <NaCl>", mat.Norm.MASS_FRACTION, matter=matter
    )

    assert material.normalization == mat.Norm.MASS_FRACTION
    assert material.reference_count == pytest.approx(1)
    assert quantity_value(material.mass(), "g") == pytest.approx(1020, abs=1e-9)
    assert len(material.data_matter().components) == 2


def test_material_from_substance_map():
    material = mat.Material({"H2O": 0.2, "NaCl": 0.8})

    assert material.reference_count == pytest.approx(1)
    assert [row.expression for row in material.data_components()] == ["H2O", "NaCl"]


def test_invalid_formula():
    with pytest.raises(RuntimeError):
        mat.Substance("H2O)")
