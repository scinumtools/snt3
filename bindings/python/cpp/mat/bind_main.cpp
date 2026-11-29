#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/matter.h>
#include <snt/mat/settings.h>
#include <snt/mat/substance.h>

namespace py = pybind11;

namespace snt::bind::python {

    void init_mat(py::module_& m) {

        py::class_<mat::Element>(m, "Element", "An element, isotope, ion, or free particle.")
            .def(
                py::init<const std::string&, int, bool, const mat::MatterSpec&>(),
                py::arg("expression"),
                py::arg("proportion") = 1,
                py::arg("natural") = true,
                py::arg("matter") = mat::MatterSpec{},
                "Evaluate one element expression."
            )
            .def_property_readonly("expression", [](const mat::Element& self) { return self.get_expression(); })
            .def_property_readonly("symbol", &mat::Element::get_symbol)
            .def_property_readonly("isotope", &mat::Element::get_isotope)
            .def_property_readonly("charge", &mat::Element::get_charge)
            .def_property_readonly("natural", &mat::Element::get_natural)
            .def_property_readonly("selection", &mat::Element::get_selection)
            .def_property_readonly("effective_isotope_number", &mat::Element::get_effective_isotope_number)
            .def_property_readonly("natural_abundance_sum", &mat::Element::get_natural_abundance_sum)
            .def_property_readonly("proportion", [](const mat::Element& self) { return self.get_proportion(); })
            .def_property_readonly("component_mass", [](const mat::Element& self) { return self.get_component_mass(); })
            .def("mass", [](const mat::Element& self) { return self.get_mass(); })
            .def("mass_density", [](const mat::Element& self) { return self.get_mass_density(); })
            .def("number_density", [](const mat::Element& self) { return self.get_number_density(); })
            .def("total_number_density", [](const mat::Element& self) { return self.get_total_number_density(); })
            .def("volume", [](const mat::Element& self) { return self.get_volume(); })
            .def("matter_spec", [](const mat::Element& self) { return self.get_matter_spec(); })
            .def("data", &mat::Element::data, "Return the typed element record.")
            .def("data_matter", &mat::Element::data_matter, "Return derived matter values.")
            .def("set_matter", &mat::Element::set_matter, py::arg("matter"), "Replace matter inputs.")
            .def("to_string", &mat::Element::to_string)
            .def("__str__", [](const mat::Element& self) { return self.to_string(); })
            .def("__repr__", [](const mat::Element& self) { return self.to_string(); });

        py::class_<mat::Substance>(m, "Substance", "A stoichiometric chemical formula.")
            .def(py::init<>(), "Create an empty substance.")
            .def(py::init<double>(), py::arg("number"), "Create a substance from a scalar number.")
            .def(
                py::init<const std::string&, double, bool, const mat::MatterSpec&>(),
                py::arg("expression"),
                py::arg("proportion") = 1.0,
                py::arg("natural") = true,
                py::arg("matter") = mat::MatterSpec{},
                "Evaluate one chemical formula."
            )
            .def(
                py::init<const mat::ElementMap&, double, bool, const mat::MatterSpec&>(),
                py::arg("elements"),
                py::arg("proportion") = 1.0,
                py::arg("natural") = true,
                py::arg("matter") = mat::MatterSpec{},
                "Create a substance from element counts."
            )
            .def_property_readonly("expression", [](const mat::Substance& self) { return self.get_expression(); })
            .def_property_readonly("formula", &mat::Substance::formula)
            .def_property_readonly("natural", [](const mat::Substance& self) { return self.get_natural(); })
            .def_property_readonly("normalization", [](const mat::Substance& self) { return self.normalization(); })
            .def_property_readonly(
                "reference_count", [](const mat::Substance& self) { return self.get_reference_count(); }
            )
            .def_property_readonly("proportion", [](const mat::Substance& self) { return self.get_proportion(); })
            .def_property_readonly(
                "component_mass", [](const mat::Substance& self) { return self.get_component_mass(); }
            )
            .def("composite_mass", [](const mat::Substance& self) { return self.get_composite_mass(); })
            .def("mass", [](const mat::Substance& self) { return self.get_mass(); })
            .def("mass_density", [](const mat::Substance& self) { return self.get_mass_density(); })
            .def("number_density", [](const mat::Substance& self) { return self.get_number_density(); })
            .def("total_number_density", [](const mat::Substance& self) { return self.get_total_number_density(); })
            .def("volume", [](const mat::Substance& self) { return self.get_volume(); })
            .def("matter_spec", [](const mat::Substance& self) { return self.get_matter_spec(); })
            .def("add", &mat::Substance::add, py::arg("expression"), py::arg("proportion") = 1)
            .def("data_components", &mat::Substance::data_components)
            .def("data_composite", &mat::Substance::data_composite)
            .def("data_matter", &mat::Substance::data_matter)
            .def("set_matter", &mat::Substance::set_matter, py::arg("matter"), "Replace matter inputs.")
            .def("to_string", &mat::Substance::to_string)
            .def("__str__", [](const mat::Substance& self) { return self.to_string(); })
            .def("__repr__", [](const mat::Substance& self) { return self.to_string(); });

        py::class_<mat::Material>(m, "Material", "A mixture of substances.")
            .def(py::init<>(), "Create an empty material.")
            .def(
                py::init<const std::string&, mat::Norm, bool, const mat::MatterSpec&>(),
                py::arg("expression"),
                py::arg("normalization") = mat::Norm::NUMBER_FRACTION,
                py::arg("natural") = true,
                py::arg("matter") = mat::MatterSpec{},
                "Evaluate one material mixture."
            )
            .def(
                py::init<const mat::SubstanceMap&, mat::Norm, bool, const mat::MatterSpec&>(),
                py::arg("substances"),
                py::arg("normalization") = mat::Norm::NUMBER_FRACTION,
                py::arg("natural") = true,
                py::arg("matter") = mat::MatterSpec{},
                "Create a material from substance amounts."
            )
            .def_property_readonly("expression", [](const mat::Material& self) { return self.get_expression(); })
            .def_property_readonly("natural", [](const mat::Material& self) { return self.get_natural(); })
            .def_property_readonly("normalization", [](const mat::Material& self) { return self.normalization(); })
            .def_property_readonly(
                "reference_count", [](const mat::Material& self) { return self.get_reference_count(); }
            )
            .def("composite_mass", [](const mat::Material& self) { return self.get_composite_mass(); })
            .def("mass", [](const mat::Material& self) { return self.get_mass(); })
            .def("mass_density", [](const mat::Material& self) { return self.get_mass_density(); })
            .def("number_density", [](const mat::Material& self) { return self.get_number_density(); })
            .def("total_number_density", [](const mat::Material& self) { return self.get_total_number_density(); })
            .def("volume", [](const mat::Material& self) { return self.get_volume(); })
            .def("matter_spec", [](const mat::Material& self) { return self.get_matter_spec(); })
            .def("add", &mat::Material::add, py::arg("expression"), py::arg("proportion") = 1.0)
            .def("data_components", &mat::Material::data_components)
            .def("data_composite", &mat::Material::data_composite)
            .def("data_matter", &mat::Material::data_matter)
            .def("set_matter", &mat::Material::set_matter, py::arg("matter"), "Replace matter inputs.")
            .def("to_string", &mat::Material::to_string)
            .def("__str__", [](const mat::Material& self) { return self.to_string(); })
            .def("__repr__", [](const mat::Material& self) { return self.to_string(); });
    }

} // namespace snt::bind::python
