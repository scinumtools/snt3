#include "snt/api/mat_eval.h"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <snt/mat/data.h>
#include <snt/mat/element.h>
#include <snt/mat/matter.h>
#include <snt/mat/settings.h>

namespace py = pybind11;

namespace snt::bind::python {

    void init_api_mat(py::module_& m) {

        py::enum_<mat::IsotopeSelection>(m, "IsotopeSelection", "Method used to select an isotope.")
            .value("EXPLICIT", mat::IsotopeSelection::EXPLICIT)
            .value("NATURAL", mat::IsotopeSelection::NATURAL)
            .value("DEFAULT", mat::IsotopeSelection::DEFAULT)
            .value("PARTICLE", mat::IsotopeSelection::PARTICLE);

        py::enum_<mat::Norm>(m, "Norm", "Material component normalization mode.")
            .value("NUMBER", mat::Norm::NUMBER)
            .value("NUMBER_FRACTION", mat::Norm::NUMBER_FRACTION)
            .value("MASS_FRACTION", mat::Norm::MASS_FRACTION)
            .export_values();

        py::class_<mat::MatterSpec>(m, "MatterSpec", "Optional physical inputs for a matter calculation.")
            .def(py::init<>(), "Create an empty matter specification.")
            .def_readwrite("number_density", &mat::MatterSpec::number_density)
            .def_readwrite("mass_density", &mat::MatterSpec::mass_density)
            .def_readwrite("volume", &mat::MatterSpec::volume)
            .def_readwrite("mass", &mat::MatterSpec::mass);

        py::class_<mat::ComponentData>(m, "ComponentData", "One component of a formula or material mixture.")
            .def_readonly("expression", &mat::ComponentData::expression)
            .def_readonly("proportion", &mat::ComponentData::proportion)
            .def_readonly("count", &mat::ComponentData::count)
            .def_readonly("mass", &mat::ComponentData::mass)
            .def_readonly("protons", &mat::ComponentData::protons)
            .def_readonly("neutrons", &mat::ComponentData::neutrons)
            .def_readonly("electrons", &mat::ComponentData::electrons)
            .def_readonly("number_fraction", &mat::ComponentData::number_fraction)
            .def_readonly("mass_fraction", &mat::ComponentData::mass_fraction)
            .def_readonly("ion_mass_approximation", &mat::ComponentData::ion_mass_approximation)
            .def_readonly("ion_mass_correction", &mat::ComponentData::ion_mass_correction);

        py::class_<mat::CompositeRow>(m, "CompositeRow", "One component, sum, or average row of a composite.")
            .def_readonly("expression", &mat::CompositeRow::expression)
            .def_readonly("count", &mat::CompositeRow::count)
            .def_readonly("mass", &mat::CompositeRow::mass)
            .def_readonly("protons", &mat::CompositeRow::protons)
            .def_readonly("neutrons", &mat::CompositeRow::neutrons)
            .def_readonly("electrons", &mat::CompositeRow::electrons)
            .def_readonly("number_fraction", &mat::CompositeRow::number_fraction)
            .def_readonly("mass_fraction", &mat::CompositeRow::mass_fraction)
            .def_readonly("ion_mass_approximation", &mat::CompositeRow::ion_mass_approximation)
            .def_readonly("ion_mass_correction", &mat::CompositeRow::ion_mass_correction);

        py::class_<mat::CompositeData>(m, "CompositeData", "Composition of a formula or material mixture.")
            .def_readonly("components", &mat::CompositeData::components)
            .def_readonly("sum", &mat::CompositeData::sum)
            .def_readonly("avg", &mat::CompositeData::avg);

        py::class_<mat::MatterSpecies>(m, "MatterSpecies", "A species used to derive matter values.")
            .def_readonly("expression", &mat::MatterSpecies::expression)
            .def_readonly("number_fraction", &mat::MatterSpecies::number_fraction)
            .def_readonly("mass", &mat::MatterSpecies::mass);

        py::class_<mat::MatterRow>(m, "MatterRow", "One component, sum, or average row of matter values.")
            .def_readonly("expression", &mat::MatterRow::expression)
            .def_readonly("number_density", &mat::MatterRow::number_density)
            .def_readonly("mass_density", &mat::MatterRow::mass_density)
            .def_readonly("count", &mat::MatterRow::count)
            .def_readonly("mass", &mat::MatterRow::mass);

        py::class_<mat::MatterData>(m, "MatterData", "Matter values and component rows.")
            .def_readonly("volume", &mat::MatterData::volume)
            .def_readonly("mass", &mat::MatterData::mass)
            .def_readonly("mass_density", &mat::MatterData::mass_density)
            .def_readonly("number_density", &mat::MatterData::number_density)
            .def_readonly("total_number_density", &mat::MatterData::total_number_density)
            .def_readonly("components", &mat::MatterData::components)
            .def_readonly("sum", &mat::MatterData::sum)
            .def_readonly("avg", &mat::MatterData::avg);

        py::class_<mat::ElementData>(m, "ElementData", "Physical facts about an element expression.")
            .def_readonly("expression", &mat::ElementData::expression)
            .def_readonly("element", &mat::ElementData::element)
            .def_readonly("declared_isotope", &mat::ElementData::declared_isotope)
            .def_readonly("effective_isotope_number", &mat::ElementData::effective_isotope_number)
            .def_readonly("charge", &mat::ElementData::charge)
            .def_readonly("mass", &mat::ElementData::mass)
            .def_readonly("protons", &mat::ElementData::protons)
            .def_readonly("neutrons", &mat::ElementData::neutrons)
            .def_readonly("electrons", &mat::ElementData::electrons)
            .def_readonly("selection", &mat::ElementData::selection)
            .def_readonly("natural", &mat::ElementData::natural)
            .def_readonly("ion_mass_approximation", &mat::ElementData::ion_mass_approximation)
            .def_readonly("ion_mass_correction", &mat::ElementData::ion_mass_correction)
            .def_readonly("applied_ionization_energy_eV", &mat::ElementData::applied_ionization_energy_eV);

        py::class_<api::MatElementResult>(m, "ElementResult", "Element facts and optional matter values.")
            .def_readonly("element", &api::MatElementResult::element)
            .def_readonly("matter", &api::MatElementResult::matter);

        py::class_<api::MatSubstanceResult>(m, "SubstanceResult", "Formula composition and optional matter values.")
            .def_readonly("formula", &api::MatSubstanceResult::formula)
            .def_readonly("composite", &api::MatSubstanceResult::composite)
            .def_readonly("matter", &api::MatSubstanceResult::matter);

        py::class_<api::MatMaterialResult>(m, "MaterialResult", "Mixture composition and optional matter values.")
            .def_readonly("expression", &api::MatMaterialResult::expression)
            .def_readonly("normalization", &api::MatMaterialResult::normalization)
            .def_readonly("reference_count", &api::MatMaterialResult::reference_count)
            .def_readonly("composite", &api::MatMaterialResult::composite)
            .def_readonly("matter", &api::MatMaterialResult::matter);

        m.def(
            "element",
            &api::evaluate_mat_element,
            py::arg("expression"),
            py::arg("natural") = true,
            py::arg("matter") = mat::MatterSpec{},
            "Evaluate one element expression."
        );
        m.def(
            "substance",
            &api::evaluate_mat_substance,
            py::arg("expression"),
            py::arg("natural") = true,
            py::arg("matter") = mat::MatterSpec{},
            "Evaluate one chemical formula."
        );
        m.def(
            "material",
            &api::evaluate_mat_material,
            py::arg("expression"),
            py::arg("normalization") = "number_fraction",
            py::arg("natural") = true,
            py::arg("matter") = mat::MatterSpec{},
            "Evaluate one material mixture."
        );
        m.def(
            "normalization_name",
            [](const mat::Norm normalization) { return std::string(mat::to_string(normalization)); },
            py::arg("normalization"),
            "Return the canonical name of a material normalization mode."
        );
        m.def(
            "quantity_value",
            [](const puq::Quantity& value, const std::string& units) { return mat::quantity_value(value, units); },
            py::arg("value"),
            py::arg("units"),
            "Convert a quantity to units and return its scalar estimate."
        );
    }

} // namespace snt::bind::python
