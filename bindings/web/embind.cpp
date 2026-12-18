#include "runtime.h"
#include "../../src/snt/core/path.h"
#include <snt/dip/edit_session.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/inspect/diagnostic.h>

#include <emscripten/bind.h>
#include <snt/api/mat_eval.h>
#include <snt/api/mat_json.h>
#include <snt/api/puq_convert.h>
#include <snt/core/exceptions.h>

#include <algorithm>
#include <stdexcept>

namespace {
using emscripten::val;

val strings(const std::vector<std::string>& values) {
    val result = val::array();
    for (const auto& value : values) result.call<void>("push", value);
    return result;
}

val optional_string(const std::optional<std::string>& value) {
    return value ? val(*value) : val::null();
}

val location(const std::optional<snt::core::SourceLocation>& value) {
    if (!value) return val::null();
    val result = val::object();
    result.set("source", value->source);
    result.set("line", value->line);
    return result;
}

val metadata(const snt::dip::ValueMetadata& value) {
    val result = val::object();
    result.set("description", value.description);
    result.set("category", value.category);
    result.set("visibility", value.visibility);
    result.set("rationale", value.rationale);
    result.set("recommendedRange", value.recommended_range);
    result.set("scientificImpact", value.scientific_impact);
    result.set("performanceImpact", value.performance_impact);
    result.set("deprecated", value.deprecated);
    result.set("replacement", value.replacement);
    result.set("since", value.since);
    result.set("native", strings(value.native));
    result.set("requires", strings(value.requires));
    result.set("conflicts", strings(value.conflicts));
    result.set("implies", strings(value.implies));
    result.set("see", strings(value.see));
    result.set("example", strings(value.example));
    return result;
}

val description_value(const snt::dip::SemanticDescription& item) {
    val result = val::object();
    result.set("path", item.path);
    result.set("kind", item.kind);
    result.set("declaredType", item.declared_type);
    result.set("storedType", item.stored_type);
    val shape = val::array();
    for (const auto dimension : item.shape) shape.call<void>("push", dimension);
    result.set("shape", shape);
    result.set("elements", item.elements);
    result.set("valueText", optional_string(item.value_text));
    result.set("valueUnavailableReason", item.value_unavailable_reason);
    result.set("units", optional_string(item.units));
    result.set("metadata", metadata(item.metadata));
    result.set("tags", strings(item.tags));
    result.set("overridden", item.overridden);
    result.set("options", strings(item.enforced_options));
    result.set("optionLabels", strings(item.option_labels));
    result.set("condition", item.enforced_condition.empty() ? val::null() : val(item.enforced_condition));
    result.set("declaration", location(item.declaration));
    result.set("overrideLocation", location(item.override_location));
    result.set("dependenciesRecorded", item.dependencies_recorded);
    val dependencies = val::array();
    for (const auto& edge : item.dependencies) {
        val entry = val::object();
        entry.set("target", edge.target);
        entry.set("request", edge.request);
        dependencies.call<void>("push", entry);
    }
    result.set("dependencies", dependencies);
    return result;
}

val description(const snt::web::Model& model, const std::string& path, std::size_t max_elements) {
    return description_value(model.describe(path, max_elements));
}

val descriptions(const snt::web::Model& model, const val& paths, std::size_t max_elements) {
    const unsigned count = paths["length"].as<unsigned>();
    std::vector<std::string> requested_paths;
    requested_paths.reserve(count);
    for (unsigned index = 0; index < count; ++index)
        requested_paths.push_back(paths[index].as<std::string>());

    const auto inspected = model.describe_many(requested_paths, max_elements);
    val result = val::array();
    for (const auto& item : inspected)
        result.call<void>("push", description_value(item));
    return result;
}

val paths(const snt::web::Model& model) { return strings(model.paths()); }

val convert_puq(const std::string& expression, const std::string& output_units,
                const std::string& input_system, const std::string& output_system,
                const std::string& output_quantity) {
    val result = val::object();
    try {
        snt::api::PUQConvert command(expression, output_units);
        if (!input_system.empty()) command.argument_input_system(input_system);
        if (!output_system.empty()) command.argument_output_system(output_system);
        if (!output_quantity.empty()) command.argument_output_quantity(output_quantity);
        result.set("value", command.execute());
    } catch (const snt::core::Exception& error) {
        const auto& info = error.info();
        val diagnostic = val::object();
        diagnostic.set("message", info.message);
        diagnostic.set("details", info.details);
        diagnostic.set("suggestion", info.suggestion);
        result.set("error", diagnostic);
    } catch (const std::exception& error) {
        val diagnostic = val::object();
        diagnostic.set("message", error.what());
        result.set("error", diagnostic);
    }
    return result;
}

val puq_systems() {
    std::vector<std::string> names;
    for (const auto& [type, data] : snt::puq::SystemMap) {
        (void)type;
        names.push_back(data->SystemAbbrev);
    }
    std::sort(names.begin(), names.end());
    return strings(names);
}

val evaluate_mat(
    const std::string& operation,
    const std::string& expression,
    const std::string& normalization,
    const bool natural,
    const std::string& number_density,
    const std::string& mass_density,
    const std::string& volume,
    const std::string& mass
) {
    val result = val::object();
    try {
        snt::mat::MatterSpec matter;
        if (!number_density.empty()) matter.number_density = snt::puq::Quantity(number_density);
        if (!mass_density.empty()) matter.mass_density = snt::puq::Quantity(mass_density);
        if (!volume.empty()) matter.volume = snt::puq::Quantity(volume);
        if (!mass.empty()) matter.mass = snt::puq::Quantity(mass);
        std::string json;
        if (operation == "element") {
            snt::api::MATElement command(expression);
            command.argument_natural(natural);
            command.argument_matter(matter);
            json = snt::api::mat_element_json(command.execute());
        } else if (operation == "substance") {
            snt::api::MATSubstance command(expression);
            command.argument_natural(natural);
            command.argument_matter(matter);
            json = snt::api::mat_substance_json(command.execute());
        } else if (operation == "material") {
            snt::api::MATMaterial command(expression);
            command.argument_normalization(normalization);
            command.argument_natural(natural);
            command.argument_matter(matter);
            json = snt::api::mat_material_json(command.execute());
        } else {
            throw std::invalid_argument("operation must be element, substance, or material");
        }
        result.set("value", json);
    } catch (const snt::core::Exception& error) {
        const auto& info = error.info();
        val diagnostic = val::object();
        diagnostic.set("message", info.message);
        diagnostic.set("details", info.details);
        diagnostic.set("suggestion", info.suggestion);
        result.set("error", diagnostic);
    } catch (const std::exception& error) {
        val diagnostic = val::object();
        diagnostic.set("message", error.what());
        result.set("error", diagnostic);
    }
    return result;
}

val member(const snt::dip::SchemaMemberInspection& item) {
    val result = val::object();
    result.set("name", item.name);
    result.set("relativePath", item.relative_path);
    result.set("kind", item.kind);
    result.set("type", item.type.empty() ? val::null() : val(item.type));
    result.set("units", item.units.empty() ? val::null() : val(item.units));
    result.set("schemaRefs", strings(item.schema_refs));
    result.set("options", strings(item.options));
    result.set("optionLabels", strings(item.option_labels));
    result.set("condition", item.condition.empty() ? val::null() : val(item.condition));
    result.set("metadata", metadata(item.metadata));
    result.set("origin", location(item.origin));
    val dimensions = val::array();
    for (const auto& dimension : item.dimensions) {
        val range = val::object();
        range.set("min", dimension.dmin);
        range.set("max", dimension.dmax == snt::val::Array::max_range
            ? val::null() : val(dimension.dmax));
        dimensions.call<void>("push", range);
    }
    result.set("dimensions", dimensions);
    val children = val::array();
    for (const auto& child : item.members) children.call<void>("push", member(child));
    result.set("members", children);
    return result;
}

val schemas(const snt::web::Model& model) {
    const auto inspected = model.schemas();
    val result = val::object();
    result.set("schema", "snt-schema-hierarchy/1");
    result.set("definitionsAvailable", inspected.definitions_available);
    result.set("applicationsComplete", inspected.applications_complete);
    val definitions = val::array();
    for (const auto& definition : inspected.definitions) {
        val entry = val::object();
        entry.set("id", definition.id);
        entry.set("name", definition.name);
        entry.set("metadata", metadata(definition.metadata));
        entry.set("origin", location(definition.origin));
        val members = val::array();
        for (const auto& item : definition.members) members.call<void>("push", member(item));
        entry.set("members", members);
        definitions.call<void>("push", entry);
    }
    result.set("definitions", definitions);
    val applications = val::array();
    for (const auto& application : inspected.applications) {
        val entry = val::object();
        entry.set("path", application.path);
        entry.set("kind", application.kind);
        entry.set("schemaIds", strings(application.schema_ids));
        entry.set("inheritedFromCollection", application.inherited_from_collection
            ? val(*application.inherited_from_collection) : val::null());
        entry.set("origin", location(application.origin));
        applications.call<void>("push", entry);
    }
    result.set("applications", applications);
    val values = val::array();
    for (const auto& item : inspected.values) {
        val entry = val::object();
        entry.set("path", item.path);
        entry.set("appliedSchemaIds", strings(item.applied_schema_ids));
        entry.set("contributingSchemaId", optional_string(item.contributing_schema_id));
        values.call<void>("push", entry);
    }
    result.set("values", values);
    return result;
}

std::vector<snt::dip::ProjectText> named_texts(const val& project, const char* field) {
    const val entries = project[field];
    if (entries.isUndefined() || entries.isNull()) return {};
    const auto count = entries["length"].as<unsigned>();
    std::vector<snt::dip::ProjectText> result;
    result.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        const val item = entries[i];
        result.push_back({item["name"].as<std::string>(), item["text"].as<std::string>()});
    }
    return result;
}

snt::dip::ProjectInput project_input(const val& project) {
    snt::dip::ProjectInput result;
    result.units = named_texts(project, "units");
    result.schemas = named_texts(project, "schemas");
    result.code = named_texts(project, "code");
    result.overrides = named_texts(project, "overrides");
    return result;
}

snt::dip::ProjectBundle project_bundle(const val& input) {
    const val format = input["format"];
    if (format.isUndefined() || format.isNull() ||
        format.as<std::string>() != "snt-dipl-project-bundle/1")
        throw snt::dip::IOException(
            "Invalid project bundle", "Unsupported or missing project bundle format.",
            "Use a bundle produced by `snt dip package`.", __FILE__, __LINE__);
    snt::dip::ProjectBundle bundle;
    const val entry = input["entry"];
    const val files = input["files"];
    if (entry.isUndefined() || entry.isNull() || files.isUndefined() || files.isNull())
        throw snt::dip::IOException(
            "Invalid project bundle", "The bundle requires `entry` and `files`.",
            "Include the DIPfile and its local source files.", __FILE__, __LINE__);
    bundle.entry = entry.as<std::string>();
    const unsigned count = files["length"].as<unsigned>();
    bundle.files.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        const val item = files[i];
        if (item["path"].isUndefined() || item["text"].isUndefined())
            throw snt::dip::IOException(
                "Invalid project bundle", "Every bundled file requires `path` and `text`.",
                "Provide the path and text for each local file.", __FILE__, __LINE__);
        bundle.files.push_back({item["path"].as<std::string>(), item["text"].as<std::string>()});
    }
    return bundle;
}

std::vector<std::string> function_modules(const val& modules) {
    return emscripten::vecFromJSArray<std::string>(modules);
}

snt::web::Model parse(const std::string& source, const std::string& override_body, const val& modules) {
    return snt::web::Model(source, override_body, function_modules(modules));
}

snt::web::Model parse_project(const val& project, const std::string& override_body, const val& modules) {
    return snt::web::Model(project_input(project), override_body, function_modules(modules));
}

snt::web::Model parse_bundle(const val& bundle, const std::string& override_body, const val& modules) {
    return snt::web::Model(project_bundle(bundle), override_body, function_modules(modules));
}

val validation_result(const snt::web::Validation& result) {
    val output = val::object();
    output.set("valid", result.valid);
    if (result.diagnostic) {
        val diagnostic = val::object();
        diagnostic.set("code", result.diagnostic->code);
        diagnostic.set("message", result.diagnostic->message);
        diagnostic.set("details", result.diagnostic->details);
        diagnostic.set("suggestion", result.diagnostic->suggestion);
        diagnostic.set("path", optional_string(result.diagnostic->node_path));
        diagnostic.set("location", location(result.diagnostic->location));
        output.set("diagnostic", diagnostic);
    } else output.set("diagnostic", val::null());
    return output;
}

val validate(const std::string& source, const std::string& override_body, const val& modules) {
    return validation_result(snt::web::validate(source, override_body, function_modules(modules)));
}

val validate_project(const val& project, const std::string& override_body, const val& modules) {
    return validation_result(snt::web::validate(project_input(project), override_body, function_modules(modules)));
}

val validate_bundle(const val& bundle, const std::string& override_body, const val& modules) {
    try {
        return validation_result(snt::web::validate(project_bundle(bundle), override_body, function_modules(modules)));
    } catch (const std::exception& error) {
        return validation_result({false, snt::dip::diagnostic_from_exception(error)});
    }
}

snt::dip::ValueEditPolicy edit_policy(const std::string& policy) {
    if (policy == "LiteralOnly") return snt::dip::ValueEditPolicy::LiteralOnly;
    if (policy == "ReplaceExpression") return snt::dip::ValueEditPolicy::ReplaceExpression;
    throw std::invalid_argument("Unknown value edit policy");
}

std::uint64_t edit_id(const std::string& id) {
    if (id.empty() || !std::all_of(id.begin(), id.end(), [](unsigned char ch) { return ch >= '0' && ch <= '9'; }))
        throw std::invalid_argument("Invalid value edit target ID");
    return std::stoull(id);
}

val edit_diagnostics(const std::vector<snt::core::Diagnostic>& diagnostics) {
    val result = val::array();
    for (const auto& d : diagnostics) {
        val item = val::object();
        item.set("severity", static_cast<int>(d.severity));
        item.set("code", d.code);
        item.set("message", d.message);
        item.set("details", d.details);
        item.set("suggestion", d.suggestion);
        item.set("path", optional_string(d.node_path));
        item.set("location", location(d.location));
        item.set("origin", location(d.origin));
        result.call<void>("push", item);
    }
    return result;
}

struct WebEditSession {
    snt::dip::EditSession session;
    WebEditSession(const std::string& path, bool allow_unset)
        : session(snt::core::path_from_utf8(path), allow_unset) {}

    val targets(const std::string& path) {
        val result = val::array();
        for (const auto& t : session.value_edit_targets(path)) {
            val item = val::object();
            // IDs must survive JavaScript's 53-bit Number precision limit.
            item.set("id", std::to_string(t.id));
            item.set("path", t.path);
            item.set("document", t.document);
            val range = val::object();
            range.set("begin", t.range.begin);
            range.set("end", t.range.end);
            item.set("range", range);
            item.set("valueText", t.value_text);
            item.set("literal", t.literal);
            item.set("unavailableReason", t.unavailable_reason);
            item.set("editable", t.editable());
            val source = val::object();
            source.set("name", t.location.source.name);
            source.set("path", t.location.source.path);
            val loc = val::object();
            loc.set("source", source);
            loc.set("role", static_cast<int>(t.location.role));
            loc.set("line", t.location.line);
            loc.set("logicalSourceName", t.location.logical_source_name);
            loc.set("logicalLine", t.location.logical_line);
            loc.set("modificationIndex", t.location.modification_index);
            loc.set("embeddedRegistration", t.location.embedded_registration);
            loc.set("sourceTextAvailable", t.location.source_text_available);
            item.set("location", loc);
            result.call<void>("push", item);
        }
        return result;
    }
    val preview(const std::string& id, const std::string& value, const std::string& policy) const {
        const auto preview = session.preview_value(edit_id(id), value, edit_policy(policy));
        val result = val::object();
        result.set("baselineValid", preview.baseline_valid);
        result.set("candidateValid", preview.candidate_valid);
        result.set("baselineDiagnostics", edit_diagnostics(preview.baseline_diagnostics));
        result.set("candidateDiagnostics", edit_diagnostics(preview.candidate_diagnostics));
        val comparison = val::object();
        comparison.set("added", preview.comparison.added);
        comparison.set("removed", preview.comparison.removed);
        comparison.set("changed", preview.comparison.changed);
        val differences = val::array();
        for (const auto& d : preview.comparison.differences) {
            val item = val::object();
            item.set("path", d.path);
            item.set("category", d.category);
            item.set("kind", static_cast<int>(d.kind));
            item.set("fields", strings(d.fields));
            item.set("before", d.before);
            item.set("after", d.after);
            item.set("changedElements", d.changed_elements);
            val indices = val::array();
            for (const auto index : d.example_indices) indices.call<void>("push", index);
            item.set("exampleIndices", indices);
            differences.call<void>("push", item);
        }
        comparison.set("differences", differences);
        result.set("comparison", comparison);
        return result;
    }
    val save(const std::string& id, const std::string& value, const std::string& policy) {
        try {
            session.save_value(edit_id(id), value, edit_policy(policy));
            return val::null();
        } catch (const std::exception& error) {
            return val(std::string(error.what()));
        }
    }
    std::string document_text(const std::string& path) const { return session.document_text(path); }
    bool contains_document(const std::string& path) const { return session.contains_document(path); }
};
} // namespace

EMSCRIPTEN_BINDINGS(snt_dipl_web) {
    emscripten::class_<WebEditSession>("NativeEditSession")
        .constructor<std::string, bool>()
        .function("valueEditTargets", &WebEditSession::targets)
        .function("previewValue", &WebEditSession::preview)
        .function("saveValue", &WebEditSession::save)
        .function("documentText", &WebEditSession::document_text)
        .function("containsDocument", &WebEditSession::contains_document);
    emscripten::class_<snt::web::Model>("NativeModel")
        .constructor<std::string, std::string>()
        .function("paths", &paths)
        .function("describe", &description)
        .function("describeMany", &descriptions)
        .function("schemas", &schemas)
        .function("withOverride", &snt::web::Model::with_override);
    emscripten::function("validateDIPL", &validate);
    emscripten::function("parseDIPL", &parse);
    emscripten::function("parseProjectDIPL", &parse_project);
    emscripten::function("parseBundleDIPL", &parse_bundle);
    emscripten::function("validateProjectDIPL", &validate_project);
    emscripten::function("validateBundleDIPL", &validate_bundle);
    emscripten::function("convertPUQ", &convert_puq);
    emscripten::function("puqSystems", &puq_systems);
    emscripten::function("evaluateMAT", &evaluate_mat);
}
