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

        py::class_<api::MATElement>(m, "MATElement", "Command object for evaluating one element expression.")
            .def(py::init<std::string>(), py::arg("expression"), "Create an element command.")
            .def(
                "argument_natural",
                &api::MATElement::argument_natural,
                py::arg("natural") = true,
                "Select natural isotope abundances or the deterministic default isotope."
            )
            .def(
                "argument_matter",
                &api::MATElement::argument_matter,
                py::arg("matter"),
                "Replace all optional matter inputs."
            )
            .def(
                "argument_number_density",
                &api::MATElement::argument_number_density,
                py::arg("value"),
                "Set the reference-unit number density."
            )
            .def(
                "argument_mass_density",
                &api::MATElement::argument_mass_density,
                py::arg("value"),
                "Set the material mass density."
            )
            .def("argument_volume", &api::MATElement::argument_volume, py::arg("value"), "Set the material volume.")
            .def("argument_mass", &api::MATElement::argument_mass, py::arg("value"), "Set the total material mass.")
            .def("execute", &api::MATElement::execute, "Evaluate the configured element command.");

        py::class_<api::MATSubstance>(m, "MATSubstance", "Command object for evaluating one chemical formula.")
            .def(py::init<std::string>(), py::arg("expression"), "Create a substance command.")
            .def(
                "argument_natural",
                &api::MATSubstance::argument_natural,
                py::arg("natural") = true,
                "Select natural isotope abundances or the deterministic default isotope."
            )
            .def(
                "argument_matter",
                &api::MATSubstance::argument_matter,
                py::arg("matter"),
                "Replace all optional matter inputs."
            )
            .def(
                "argument_number_density",
                &api::MATSubstance::argument_number_density,
                py::arg("value"),
                "Set the reference-unit number density."
            )
            .def(
                "argument_mass_density",
                &api::MATSubstance::argument_mass_density,
                py::arg("value"),
                "Set the material mass density."
            )
            .def("argument_volume", &api::MATSubstance::argument_volume, py::arg("value"), "Set the material volume.")
            .def("argument_mass", &api::MATSubstance::argument_mass, py::arg("value"), "Set the total material mass.")
            .def("execute", &api::MATSubstance::execute, "Evaluate the configured substance command.");

        py::class_<api::MATMaterial>(m, "MATMaterial", "Command object for evaluating one material mixture.")
            .def(py::init<std::string>(), py::arg("expression"), "Create a material command.")
            .def(
                "argument_natural",
                &api::MATMaterial::argument_natural,
                py::arg("natural") = true,
                "Select natural isotope abundances or the deterministic default isotope."
            )
            .def(
                "argument_normalization",
                py::overload_cast<const std::string&>(&api::MATMaterial::argument_normalization),
                py::arg("normalization"),
                "Set the component normalization mode by name."
            )
            .def(
                "argument_normalization",
                py::overload_cast<mat::Norm>(&api::MATMaterial::argument_normalization),
                py::arg("normalization"),
                "Set the component normalization mode."
            )
            .def(
                "argument_matter",
                &api::MATMaterial::argument_matter,
                py::arg("matter"),
                "Replace all optional matter inputs."
            )
            .def(
                "argument_number_density",
                &api::MATMaterial::argument_number_density,
                py::arg("value"),
                "Set the reference-unit number density."
            )
            .def(
                "argument_mass_density",
                &api::MATMaterial::argument_mass_density,
                py::arg("value"),
                "Set the material mass density."
            )
            .def("argument_volume", &api::MATMaterial::argument_volume, py::arg("value"), "Set the material volume.")
            .def("argument_mass", &api::MATMaterial::argument_mass, py::arg("value"), "Set the total material mass.")
            .def("execute", &api::MATMaterial::execute, "Evaluate the configured material command.");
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
