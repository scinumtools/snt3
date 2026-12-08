#include "../bindings/python/cpp/val/bind_to_value.h"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <snt/core/diagnostic.h>
#include <snt/dip/artifact.h>
#include <snt/dip/inspect/inspector.h>
#include <snt/dip/tools/formatter.h>
#include <snt/dip/tools/linter.h>
#include <snt/dip/tools/validator.h>
#include <utility>

namespace py = pybind11;

namespace snt::bind::python {

    void init_inspection(py::module_& m) {
        py::enum_<core::DiagnosticSeverity>(m, "DiagnosticSeverity")
            .value("Info", core::DiagnosticSeverity::Info)
            .value("Warning", core::DiagnosticSeverity::Warning)
            .value("Error", core::DiagnosticSeverity::Error);

        py::class_<core::SourceLocation>(m, "SourceLocation", "Source file, line, and optional code and column.")
            .def_readonly("source", &core::SourceLocation::source)
            .def_readonly("line", &core::SourceLocation::line)
            .def_readonly("code", &core::SourceLocation::code)
            .def_readonly("column", &core::SourceLocation::column);

        py::class_<core::Diagnostic>(m, "Diagnostic", "Structured error information for a DIP operation.")
            .def_readonly("severity", &core::Diagnostic::severity)
            .def_readonly("code", &core::Diagnostic::code)
            .def_readonly("message", &core::Diagnostic::message)
            .def_readonly("details", &core::Diagnostic::details)
            .def_readonly("suggestion", &core::Diagnostic::suggestion)
            .def_readonly("node_path", &core::Diagnostic::node_path)
            .def_readonly("location", &core::Diagnostic::location)
            .def_readonly("origin", &core::Diagnostic::origin);

        py::enum_<dip::ArtifactKind>(m, "ArtifactKind")
            .value("Unknown", dip::ArtifactKind::Unknown)
            .value("Project", dip::ArtifactKind::Project)
            .value("DIPL", dip::ArtifactKind::DIPL)
            .value("TableText", dip::ArtifactKind::TableText)
            .value("DIPH5", dip::ArtifactKind::DIPH5);

        py::enum_<dip::ValueChangeKind>(m, "ValueChangeKind")
            .value("Declaration", dip::ValueChangeKind::Declaration)
            .value("Modification", dip::ValueChangeKind::Modification)
            .value("Override", dip::ValueChangeKind::Override);

        py::class_<dip::ValueChange>(m, "ValueChange", "An applied change in evaluation order.")
            .def_readonly("kind", &dip::ValueChange::kind)
            .def_readonly("location", &dip::ValueChange::location);

        py::class_<dip::ValueInspection>(
            m, "ValueInspection", "Owned snapshot of an evaluated value and its provenance."
        )
            .def_readonly("path", &dip::ValueInspection::path)
            .def_readonly("type", &dip::ValueInspection::type)
            .def_readonly("shape", &dip::ValueInspection::shape)
            .def_property_readonly(
                "value", [](const dip::ValueInspection& value) { return to_python_value(value.value); }
            )
            .def("to_numpy", [](const dip::ValueInspection& value) { return to_numpy_value(value.value); })
            .def_readonly("units", &dip::ValueInspection::units)
            .def_readonly("metadata", &dip::ValueInspection::metadata)
            .def_readonly("tags", &dip::ValueInspection::tags)
            .def_readonly("provenance", &dip::ValueInspection::provenance)
            .def_readonly("declaration_location", &dip::ValueInspection::declaration_location)
            .def_readonly("override_location", &dip::ValueInspection::override_location)
            .def_readonly("applied_schemas", &dip::ValueInspection::applied_schemas)
            .def_readonly("contributing_schema", &dip::ValueInspection::contributing_schema)
            .def_readonly("table_path", &dip::ValueInspection::table_path)
            .def_readonly("changes", &dip::ValueInspection::changes);

        py::class_<dip::InspectionCapabilities>(
            m, "InspectionCapabilities", "Available inspection operations at a path."
        )
            .def_readonly("has_value", &dip::InspectionCapabilities::hasValue)
            .def_readonly("has_children", &dip::InspectionCapabilities::hasChildren)
            .def_readonly("has_source", &dip::InspectionCapabilities::hasSource)
            .def_readonly("has_provenance", &dip::InspectionCapabilities::hasProvenance)
            .def_readonly("has_tabular_data", &dip::InspectionCapabilities::hasTabularData)
            .def_readonly("has_array_data", &dip::InspectionCapabilities::hasArrayData)
            .def_readonly("has_reference_graph", &dip::InspectionCapabilities::hasReferenceGraph)
            .def_readonly("source_editable", &dip::InspectionCapabilities::sourceEditable)
            .def_readonly("directly_writable", &dip::InspectionCapabilities::directlyWritable);

        py::enum_<exs::CompositionKind>(m, "CompositionKind")
            .value("Operand", exs::CompositionKind::Operand)
            .value("Operator", exs::CompositionKind::Operator)
            .value("Group", exs::CompositionKind::Group);
        py::enum_<exs::OperationType>(m, "OperationType")
            .value("Unary", exs::UNARY_OPERATION)
            .value("Binary", exs::BINARY_OPERATION)
            .value("Ternary", exs::TERNARY_OPERATION)
            .value("Group", exs::GROUP_OPERATION);
        py::class_<exs::CompositionNode>(m, "CompositionNode")
            .def_readonly("kind", &exs::CompositionNode::kind)
            .def_readonly("text", &exs::CompositionNode::text)
            .def_readonly("operator_type", &exs::CompositionNode::operator_type)
            .def_readonly("operation", &exs::CompositionNode::operation)
            .def_readonly("children", &exs::CompositionNode::children);
        py::class_<exs::CompositionGraph>(m, "CompositionGraph")
            .def_readonly("nodes", &exs::CompositionGraph::nodes)
            .def_readonly("root", &exs::CompositionGraph::root);
        py::enum_<dip::DependencyEventKind>(m, "DependencyEventKind")
            .value("Value", dip::DependencyEventKind::Value)
            .value("Condition", dip::DependencyEventKind::Condition)
            .value("Decision", dip::DependencyEventKind::Decision);
        py::class_<dip::DependencyEdge>(m, "DependencyEdge")
            .def_readonly("target", &dip::DependencyEdge::target)
            .def_readonly("request", &dip::DependencyEdge::request)
            .def_readonly("operand", &dip::DependencyEdge::operand);
        py::class_<dip::DependencyEvent>(m, "DependencyEvent")
            .def_readonly("owner", &dip::DependencyEvent::owner)
            .def_readonly("kind", &dip::DependencyEvent::kind)
            .def_readonly("location", &dip::DependencyEvent::location)
            .def_readonly("controlled_by", &dip::DependencyEvent::controlled_by)
            .def_readonly("expression", &dip::DependencyEvent::expression)
            .def_readonly("composition", &dip::DependencyEvent::composition)
            .def_readonly("reads", &dip::DependencyEvent::reads);
        py::class_<dip::DependencyGraph>(m, "DependencyGraph")
            .def_readonly("recorded", &dip::DependencyGraph::recorded)
            .def_readonly("events", &dip::DependencyGraph::events)
            .def(
                "latest",
                [](const dip::DependencyGraph& graph,
                   const std::string& owner,
                   dip::DependencyEventKind kind) -> py::object {
                    const auto* event = graph.latest(owner, kind);
                    return event ? py::cast(*event) : py::none();
                },
                py::arg("owner"),
                py::arg("kind")
            )
            .def("dependencies", &dip::DependencyGraph::dependencies, py::arg("owner"))
            .def("referenced_by", &dip::DependencyGraph::referenced_by, py::arg("target"));

        py::class_<dip::TableColumnInspection>(m, "TableColumnInspection", "Metadata for an evaluated table column.")
            .def_readonly("index", &dip::TableColumnInspection::index)
            .def_readonly("name", &dip::TableColumnInspection::name)
            .def_readonly("path", &dip::TableColumnInspection::path)
            .def_readonly("type", &dip::TableColumnInspection::type)
            .def_readonly("units", &dip::TableColumnInspection::units)
            .def_readonly("metadata", &dip::TableColumnInspection::metadata);

        py::class_<dip::TableInspection>(m, "TableInspection", "Row count and columns in DIPL header order.")
            .def_readonly("path", &dip::TableInspection::path)
            .def_readonly("rows", &dip::TableInspection::rows)
            .def_readonly("columns", &dip::TableInspection::columns);

        py::class_<dip::RecordFilter>(m, "RecordFilter", "Equality filter for a scalar string record field.")
            .def(
                py::init([](std::string field, std::string value) {
                    return dip::RecordFilter{std::move(field), std::move(value)};
                }),
                py::arg("field"),
                py::arg("value")
            )
            .def_readwrite("field", &dip::RecordFilter::field)
            .def_readwrite("value", &dip::RecordFilter::value);

        py::class_<dip::RecordQuery>(
            m, "RecordQuery", "A filtered and paginated query over a map or list collection."
        )
            .def(
                py::init([](std::string collection,
                            std::vector<dip::RecordFilter> filters,
                            std::vector<std::string> fields,
                            std::size_t offset,
                            std::optional<std::size_t> limit) {
                    return dip::RecordQuery{
                        std::move(collection), std::move(filters), std::move(fields), offset, limit
                    };
                }),
                py::arg("collection"),
                py::kw_only(),
                py::arg("filters") = std::vector<dip::RecordFilter>{},
                py::arg("fields") = std::vector<std::string>{},
                py::arg("offset") = 0,
                py::arg("limit") = std::optional<std::size_t>{100}
            )
            .def_readwrite("collection", &dip::RecordQuery::collection)
            .def_readwrite("filters", &dip::RecordQuery::filters)
            .def_readwrite("fields", &dip::RecordQuery::fields)
            .def_readwrite("offset", &dip::RecordQuery::offset)
            .def_readwrite("limit", &dip::RecordQuery::limit)
            .def(
                "add_filter",
                [](dip::RecordQuery& query, dip::RecordFilter filter) -> dip::RecordQuery& {
                    query.filters.push_back(std::move(filter));
                    return query;
                },
                py::arg("filter"),
                py::return_value_policy::reference_internal
            )
            .def(
                "add_field",
                [](dip::RecordQuery& query, std::string field) -> dip::RecordQuery& {
                    query.fields.push_back(std::move(field));
                    return query;
                },
                py::arg("field"),
                py::return_value_policy::reference_internal
            );

        py::class_<dip::RecordField>(m, "RecordField", "One selected field and its evaluated description.")
            .def_readonly("name", &dip::RecordField::name)
            .def_readonly("present", &dip::RecordField::present)
            .def_readonly("description", &dip::RecordField::description);

        py::class_<dip::RecordItem>(m, "RecordItem", "One matching collection item in declaration order.")
            .def_readonly("id", &dip::RecordItem::id)
            .def_readonly("path", &dip::RecordItem::path)
            .def_readonly("fields", &dip::RecordItem::fields);

        py::class_<dip::RecordResult>(m, "RecordResult", "Matching records and the total before pagination.")
            .def_readonly("total", &dip::RecordResult::total)
            .def_readonly("items", &dip::RecordResult::items)
            .def("__len__", [](const dip::RecordResult& result) { return result.items.size(); })
            .def(
                "__iter__",
                [](const dip::RecordResult& result) { return py::make_iterator(result.items); },
                py::keep_alive<0, 1>()
            );

        py::enum_<dip::RecordFormat>(m, "RecordFormat")
            .value("Tsv", dip::RecordFormat::Tsv)
            .value("Nul", dip::RecordFormat::Nul);

        py::class_<dip::tools::FormatOptions>(m, "FormatOptions", "DIPL formatter style options.")
            .def(py::init<>())
            .def_readwrite("blank_lines_between_nodes", &dip::tools::FormatOptions::blank_lines_between_nodes)
            .def_readwrite("final_newline", &dip::tools::FormatOptions::final_newline);

        py::class_<dip::tools::ValidationOptions>(m, "ValidationOptions", "DIPL diagnostic collection limits.")
            .def(py::init<>())
            .def_readwrite("max_syntax_errors", &dip::tools::ValidationOptions::max_syntax_errors);

        py::class_<dip::tools::ValidationResult>(m, "ValidationResult", "Validation diagnostics for one DIPL input.")
            .def_readonly("diagnostics", &dip::tools::ValidationResult::diagnostics)
            .def_property_readonly("valid", &dip::tools::ValidationResult::valid);

        py::class_<dip::tools::LintOptions>(m, "LintOptions", "Advisory DIPL lint rules.")
            .def(py::init<>())
            .def_readwrite("require_public_descriptions", &dip::tools::LintOptions::require_public_descriptions)
            .def_readwrite("warn_deprecated_values", &dip::tools::LintOptions::warn_deprecated_values)
            .def_readwrite("warn_duplicate_options", &dip::tools::LintOptions::warn_duplicate_options)
            .def_readwrite("require_public_option_labels", &dip::tools::LintOptions::require_public_option_labels)
            .def_readwrite(
                "warn_broken_metadata_references", &dip::tools::LintOptions::warn_broken_metadata_references
            )
            .def_readwrite("warn_unused_schemas", &dip::tools::LintOptions::warn_unused_schemas);

        py::class_<dip::tools::LintResult>(m, "LintResult", "Validation errors or advisory lint diagnostics.")
            .def_readonly("input_valid", &dip::tools::LintResult::input_valid)
            .def_readonly("diagnostics", &dip::tools::LintResult::diagnostics)
            .def_property_readonly("clean", &dip::tools::LintResult::clean);

        m.def(
            "detect_artifact",
            &dip::detect_artifact,
            py::arg("path"),
            "Classify a DIP path by its filename without reading its contents."
        );
        m.def(
            "open_artifact",
            [](const std::filesystem::path& path, bool record_dependency_graph) {
                return dip::open_artifact(path, record_dependency_graph);
            },
            py::arg("path"),
            py::arg("record_dependency_graph") = false,
            "Open a DIPfile, DIPL source, or DIPH5 snapshot. Graph recording is opt-in for source; snapshots use their "
            "saved graph."
        );
        m.def(
            "reload_artifact",
            [](dip::Environment& env, const std::filesystem::path& path, bool record_dependency_graph) {
                dip::reload_artifact(env, path, record_dependency_graph);
            },
            py::arg("env"),
            py::arg("path"),
            py::arg("record_dependency_graph") = false,
            "Replace an Environment after successful load; request graph recording again for parsed source."
        );
        m.def(
            "inspect_value",
            [](const dip::Environment& env, std::string_view path) { return dip::Inspector{env}.value(path); },
            py::arg("env"),
            py::arg("path"),
            "Return an owned snapshot of an evaluated value and its provenance."
        );
        m.def(
            "inspect_values",
            [](const dip::Environment& env) {
                py::list result;
                for (auto& value : dip::Inspector{env}.values())
                    result.append(py::cast(std::move(value)));
                return result;
            },
            py::arg("env"),
            "Return value snapshots in environment order."
        );
        m.def(
            "inspect_capabilities",
            [](const dip::Environment& env, std::string_view path) { return dip::Inspector{env}.capabilities(path); },
            py::arg("env"),
            py::arg("path"),
            "Return supported inspection operations and retained facts at a path."
        );
        m.def(
            "inspect_dependency_graph",
            [](const dip::Environment& env) { return dip::Inspector{env}.graph(); },
            py::arg("env"),
            "Return an owned graph of evaluated DIP reads and operation trees."
        );
        m.def(
            "inspect_table",
            [](const dip::Environment& env, std::string_view path) { return dip::Inspector{env}.table(path); },
            py::arg("env"),
            py::arg("path"),
            "Return table metadata with columns in DIPL header order."
        );
        m.def(
            "inspect_tables",
            [](const dip::Environment& env) { return dip::Inspector{env}.tables(); },
            py::arg("env"),
            "Return all evaluated tables in environment order."
        );
        m.def(
            "records",
            [](const dip::Environment& env, const dip::RecordQuery& query) {
                return dip::Inspector{env}.records(query);
            },
            py::arg("env"),
            py::arg("query"),
            "Query fields of map or list collection items in declaration order."
        );
        m.def(
            "records_text",
            [](const dip::Environment& env,
               const dip::RecordQuery& query,
               dip::RecordFormat format,
               bool header) {
                return dip::Inspector{env}.records_text(query, format, header);
            },
            py::arg("env"),
            py::arg("query"),
            py::arg("format") = dip::RecordFormat::Tsv,
            py::arg("header") = false,
            "Format selected scalar record fields as escaped TSV or raw NUL-separated cells."
        );
        m.def(
            "format_source",
            [](std::string_view source, const dip::tools::FormatOptions& options) {
                return dip::tools::format(source, options);
            },
            py::arg("source"),
            py::arg("options") = dip::tools::FormatOptions{},
            "Format DIPL source without evaluating values or changing node order."
        );
        m.def(
            "validate_text",
            [](std::string_view source,
               const std::string& source_name,
               const dip::tools::ValidationOptions& options) {
                return dip::tools::validate_text(source, source_name, options);
            },
            py::arg("source"),
            py::arg("source_name") = "<memory>",
            py::arg("options") = dip::tools::ValidationOptions{},
            "Validate in-memory DIPL with the native parser and evaluator."
        );
        m.def(
            "validate_file",
            [](const std::filesystem::path& path, bool project) {
                return dip::tools::validate_file(path, project);
            },
            py::arg("path"),
            py::arg("project") = false,
            "Validate a DIPL file or DIPfile project without writing output."
        );
        m.def(
            "lint_text",
            [](std::string_view source,
               const std::string& source_name,
               const dip::tools::LintOptions& options) {
                return dip::tools::lint_text(source, source_name, options);
            },
            py::arg("source"),
            py::arg("source_name") = "<memory>",
            py::arg("options") = dip::tools::LintOptions{},
            "Validate and lint in-memory DIPL. Invalid input reports validation errors only."
        );
        m.def(
            "lint_file",
            [](const std::filesystem::path& path, bool project) {
                return dip::tools::lint_file(path, project);
            },
            py::arg("path"),
            py::arg("project") = false,
            "Validate and lint a DIPL file or DIPfile project."
        );
        m.def(
            "lint_environment",
            [](const dip::Environment& env, const dip::tools::LintOptions& options) {
                return dip::tools::lint_environment(env, options);
            },
            py::arg("env"),
            py::arg("options") = dip::tools::LintOptions{},
            "Lint an already evaluated environment without reparsing or modifying it."
        );
        m.def(
            "read_value_slice",
            [](const dip::Environment& env,
               const std::string& path,
               const std::vector<std::pair<size_t, size_t>>& ranges,
               bool as_numpy) {
                val::Array::RangeType native_ranges;
                native_ranges.reserve(ranges.size());
                for (const auto& [first, last] : ranges)
                    native_ranges.push_back({first, last});
                auto value = dip::Inspector{env}.value_slice(path, native_ranges);
                return as_numpy ? to_numpy_value(value) : to_python_value(value);
            },
            py::arg("env"),
            py::arg("path"),
            py::arg("ranges"),
            py::kw_only(),
            py::arg("as_numpy") = false,
            "Read inclusive, zero-based ranges from an evaluated in-memory array."
        );
    }

} // namespace snt::bind::python
