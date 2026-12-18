#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <snt/dip/edit_session.h>

namespace py = pybind11;

namespace snt::bind::python {
    void init_edit_session(py::module_& m) {
        py::enum_<dip::ValueEditPolicy>(m, "ValueEditPolicy")
            .value("LiteralOnly", dip::ValueEditPolicy::LiteralOnly)
            .value("ReplaceExpression", dip::ValueEditPolicy::ReplaceExpression);
        py::enum_<dip::SourceLocationRole>(m, "SourceLocationRole")
            .value("Source", dip::SourceLocationRole::Source)
            .value("Declaration", dip::SourceLocationRole::Declaration)
            .value("Modification", dip::SourceLocationRole::Modification)
            .value("Override", dip::SourceLocationRole::Override)
            .value("Definition", dip::SourceLocationRole::Definition)
            .value("Registration", dip::SourceLocationRole::Registration);
        py::class_<dip::SourceRange>(m, "SourceRange")
            .def_readonly("begin", &dip::SourceRange::begin)
            .def_readonly("end", &dip::SourceRange::end);
        py::class_<dip::InspectedSourceLocation>(m, "InspectedSourceLocation")
            .def_readonly("role", &dip::InspectedSourceLocation::role)
            .def_readonly("source", &dip::InspectedSourceLocation::source)
            .def_readonly("line", &dip::InspectedSourceLocation::line)
            .def_readonly("logical_source_name", &dip::InspectedSourceLocation::logical_source_name)
            .def_readonly("logical_line", &dip::InspectedSourceLocation::logical_line)
            .def_readonly("modification_index", &dip::InspectedSourceLocation::modification_index)
            .def_readonly("embedded_registration", &dip::InspectedSourceLocation::embedded_registration)
            .def_readonly("source_text_available", &dip::InspectedSourceLocation::source_text_available);
        py::class_<dip::ValueEditTarget>(m, "ValueEditTarget")
            .def_readonly("id", &dip::ValueEditTarget::id)
            .def_readonly("path", &dip::ValueEditTarget::path)
            .def_readonly("location", &dip::ValueEditTarget::location)
            .def_readonly("document", &dip::ValueEditTarget::document)
            .def_readonly("range", &dip::ValueEditTarget::range)
            .def_readonly("value_text", &dip::ValueEditTarget::value_text)
            .def_readonly("literal", &dip::ValueEditTarget::literal)
            .def_readonly("unavailable_reason", &dip::ValueEditTarget::unavailable_reason)
            .def("editable", &dip::ValueEditTarget::editable);
        py::class_<dip::EditSession>(
            m, "EditSession", "Validated assignment edits in a live DIPL source or DIPfile project."
        )
            .def(
                py::init<const std::filesystem::path&, bool>(),
                py::arg("artifact"),
                py::arg("allow_unset_setup_values") = false
            )
            .def("contains_document", &dip::EditSession::contains_document, py::arg("path"))
            .def("document_text", &dip::EditSession::document_text, py::arg("path"))
            .def("value_edit_targets", &dip::EditSession::value_edit_targets, py::arg("path"))
            .def(
                "preview_value",
                &dip::EditSession::preview_value,
                py::arg("target"),
                py::arg("value"),
                py::arg("policy") = dip::ValueEditPolicy::LiteralOnly
            )
            .def(
                "save_value",
                &dip::EditSession::save_value,
                py::arg("target"),
                py::arg("value"),
                py::arg("policy") = dip::ValueEditPolicy::LiteralOnly
            );
    }
} // namespace snt::bind::python
