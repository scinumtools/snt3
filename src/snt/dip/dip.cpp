#include "functions/functions.h"
#include "helpers.h"
#include "nodes/metadata_fields.h"
#include "nodes/node_group.h"
#include "nodes/node_schema.h"
#include "parsers.h"

#include <algorithm>
#include <map>
#include <regex>
#include <set>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_case.h>
#include <snt/dip/nodes/node_property.h>
#include <snt/dip/nodes/node_value.h>
#include <snt/dip/settings.h>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>

namespace snt::dip {

    namespace {
        std::string metadata_name(PropertyType property) {
            const auto name = ValueMetadata::property_name(property);
            return name.empty() ? "unknown" : name;
        }

        void validate_metadata_constraints(
            const std::string& path, const ValueMetadata& metadata,
            const std::vector<MetadataConstraint>& constraints, const Line* declaration = nullptr
        ) {
            for (const auto& constraint : constraints) {
                const bool present = metadata.has_property(constraint.property);
                const bool valid = constraint.rule == MetadataRule::Required ? present
                                                                              : metadata.has_nonempty_value(constraint.property);
                if (valid)
                    continue;
                const std::string rule = constraint.rule == MetadataRule::Required ? "required" : "nonempty";
                const std::string property = metadata_name(constraint.property);
                std::string detail = "The metadata property `?" + property + "` on `" + path + "` is " + rule +
                                     " by schema `" + constraint.schema_name + "`";
                if (present && constraint.rule == MetadataRule::Nonempty)
                    detail += ", but its effective value is empty or whitespace-only";
                else
                    detail += ", but it is missing";
                detail += ".";
                if (!constraint.source_name.empty())
                    detail += " Constraint declared at " + constraint.source_name + ":" +
                              std::to_string(constraint.source_line) + ".";
                throw dip::SyntaxException(
                    "Schema metadata constraint failed", detail,
                    "Add a valid metadata annotation or update the schema constraint.",
                    __FILE__, __LINE__, declaration ? *declaration : Line{}
                );
            }
        }
    } // namespace

    namespace {

        constexpr std::string_view project_preamble = R"DIPL($schema snt_project_unit
  name str
  unit str
$schema snt_project_source
  name str
  filepath str
$schema snt_project_schema
  name str
  file str = none
  string str = none
$schema snt_project_code
  file str = none
  string str = none
$schema snt_project_override
  file str
$schema snt_project_diplfile
  file str
$schema snt_project_format
  blank_lines_between_nodes int = 1
  final_newline bool = true
$schema snt_project_validate
  max_syntax_errors int = 100
$schema snt_project_lint
  require_public_descriptions bool = true
  warn_deprecated_values bool = true
  warn_duplicate_options bool = true
  require_public_option_labels bool = true
  warn_broken_metadata_references bool = false
  warn_unused_schemas bool = false
units list : snt_project_unit
diplfile list : snt_project_diplfile
sources list : snt_project_source
schemas list : snt_project_schema
code list : snt_project_code
overrides list : snt_project_override
format : snt_project_format
validate : snt_project_validate
lint : snt_project_lint
)DIPL";

        std::string top_level_name(const std::string& path) {
            const size_t end = path.find_first_of(".[");
            return path.substr(0, end);
        }

        void validate_project_manifest(const Environment& manifest) {
            const std::set<std::string> collections = {"diplfile", "units", "sources", "schemas", "code", "overrides"};
            const std::map<std::string, std::set<std::string>> fields = {
                {"diplfile", {"file"}},
                {"units", {"name", "unit"}},
                {"sources", {"name", "filepath"}},
                {"schemas", {"name", "file", "string"}},
                {"code", {"file", "string"}},
                {"overrides", {"file"}},
            };

            for (const auto& [path, collection] : manifest.hierarchy.get_collections()) {
                (void)collection;
                if (collections.find(top_level_name(path)) == collections.end() && top_level_name(path) != "format" &&
                    top_level_name(path) != "validate" && top_level_name(path) != "lint") {
                    throw SyntaxException(
                        "Invalid DIP project manifest",
                        "The manifest contains the unsupported top-level collection `" + top_level_name(path) + "`.",
                        "Use the declared project collections, format, validate, or lint group.",
                        __FILE__,
                        __LINE__
                    );
                }
            }

            for (size_t index = 0; index < manifest.nodes.size(); ++index) {
                const auto& node = manifest.nodes.at(index);
                const std::string& path = node->path.name;
                const std::string top = top_level_name(path);
                const size_t item_end = path.find(']');
                const size_t field_start = (item_end == std::string::npos) ? std::string::npos : item_end + 2;
                const bool valid_format =
                    path == "format" || path == "format.blank_lines_between_nodes" || path == "format.final_newline";
                const bool valid_validate = path == "validate" || path == "validate.max_syntax_errors";
                const bool valid_lint = path == "lint" || path == "lint.require_public_descriptions" ||
                                        path == "lint.warn_deprecated_values" || path == "lint.warn_duplicate_options" ||
                                        path == "lint.require_public_option_labels" ||
                                        path == "lint.warn_broken_metadata_references" || path == "lint.warn_unused_schemas";
                const bool valid_item = collections.find(top) != collections.end() && item_end != std::string::npos &&
                                        field_start != std::string::npos && field_start < path.size() &&
                                        path.find('.', field_start) == std::string::npos &&
                                        fields.at(top).find(path.substr(field_start)) != fields.at(top).end();
                if (!valid_item && !valid_format && !valid_validate && !valid_lint) {
                    throw SyntaxException(
                        "Invalid DIP project manifest",
                        "The manifest node `" + path + "` is not part of the DIPfile schema.",
                        "Use only the declared project fields, format, validate, and lint settings.",
                        __FILE__,
                        __LINE__,
                        node->line
                    );
                }
            }
        }

        std::filesystem::path project_path(const std::filesystem::path& base, const std::string& value) {
            const std::filesystem::path path = path_from_utf8(value);
            return path.is_absolute() ? path : base / path;
        }

        const Line& project_field_line(const ValueNode::PointerType& node) {
            // Manifest fields are members of the built-in project schema. Their
            // declaration line is in the preamble; the assignment is in DIPfile.
            return node->modification_lines.empty() ? node->line : node->modification_lines.back();
        }

    } // namespace

    std::optional<std::filesystem::path> nearest_project_manifest(const std::filesystem::path& input) {
        auto directory = std::filesystem::absolute(input).lexically_normal().parent_path();
        while (!directory.empty()) {
            const auto manifest = directory / "DIPfile";
            if (std::filesystem::is_regular_file(manifest))
                return manifest;
            const auto parent = directory.parent_path();
            if (parent == directory)
                break;
            directory = parent;
        }
        return std::nullopt;
    }

    Environment parse_project_manifest(
        const std::filesystem::path& project_file, ProjectFileReader reader, std::string source_name
    ) {
        DIP manifest;
        if (reader)
            manifest.set_project_file_reader(std::move(reader));
        manifest.add_string(std::string(project_preamble));
        // The manifest gets a backstage pass: its schema is already in place here.
        manifest.add_file_input(
            std::filesystem::absolute(project_file), std::move(source_name), true,
            {manifest.source.name, manifest.source.line_number}
        );
        Environment project = manifest.parse();
        validate_project_manifest(project);
        const int max_syntax_errors = project["validate.max_syntax_errors"].as<int>();
        if (max_syntax_errors < 1 || max_syntax_errors > 1000)
            throw SyntaxException(
                "Invalid validation setting",
                "validate.max_syntax_errors must be between 1 and 1000.",
                "Set max_syntax_errors to a positive value no greater than 1000.",
                __FILE__, __LINE__, project_field_line(project.get_node("validate.max_syntax_errors"))
            );
        return project;
    }

    int DIP::num_instances = 0;

    DIP::DIP() : DIP(Source{"DIP" + std::to_string(num_instances), 0}) {}

    DIP::DIP(const Source& src) : instance_number(num_instances++), source(src) {
        env.sources.append(source.name, "", "", {"", 0});

        // populate node lists
        nodes_nohierarchy.insert(nodes_nohierarchy.end(), nodes_special.begin(), nodes_special.end());
        nodes_nohierarchy.insert(nodes_nohierarchy.end(), nodes_properties.begin(), nodes_properties.end());
        nodes_notypes.insert(nodes_notypes.end(), nodes_special.begin(), nodes_special.end());
        nodes_notypes.insert(nodes_notypes.end(), nodes_properties.begin(), nodes_properties.end());
        nodes_notypes.insert(nodes_notypes.end(), nodes_hierarchy.begin(), nodes_hierarchy.end());
    }

    void DIP::add_string(const std::string& source_code) {
        add_string_input(source_code, env.sources.at(source.name).path, {source.name, source.line_number});
    }

    void DIP::add_string(const std::string& source_code, const std::string& source_name) {
        add_string_input(source_code, env.sources.at(source.name).path, {source.name, source.line_number}, source_name);
    }

    void DIP::add_file(const std::filesystem::path& source_file, std::string source_name, bool absolute) {
        // A DIPfile is the guest list, not another guest in the code queue.
        if (source_file.filename() == "DIPfile")
            throw dip::ParserException(
                "DIPfile passed as code input",
                "The file `" + path_to_utf8(source_file) +
                    "` is a project manifest. add_file() registers only one DIPL source and does not load its "
                    "schemas, units, sources, or overrides.",
                "Use add_project() instead. In the CLI, use `snt dip parse --project DIPfile`.",
                __FILE__, __LINE__
            );
        add_file_input(source_file, std::move(source_name), absolute, {source.name, source.line_number});
    }

    void DIP::register_code_source(
        const std::string& source_code,
        const std::filesystem::path& source_file,
        const Source& parent,
        const std::string& source_name,
        bool embedded
    ) {
        env.sources.append(source_name, source_file, source_code, parent);
        env.sources.at(source_name).embedded = embedded;
        parse_lines(lines, source_code, source_name);
    }

    void DIP::add_string_input(
        const std::string& source_code,
        const std::filesystem::path& source_file,
        const Source& parent,
        std::string source_name
    ) {
        if (source_name.empty()) {
            source_name = source.name + "_" + std::string(STRING_SOURCE) + std::to_string(num_strings);
            num_strings++;
        }
        register_code_source(source_code, source_file, parent, source_name, true);
    }

    void DIP::add_file_input(
        const std::filesystem::path& source_file, std::string source_name, bool absolute, const Source& parent
    ) {

        // prepare source data
        const std::string source_code = env.read_project_file(source_file);
        if (source_name.empty()) {
            // TODO: implement 'absolute' switch
            source_name = source.name + "_" + std::string(FILE_SOURCE) + std::to_string(num_files);
            num_files++;
        }

        (void)absolute;
        register_code_source(source_code, source_file, parent, source_name, false);
    }

    void DIP::add_source(const std::string& sname, const std::string& spath) {
        add_source_input(sname, spath, {source.name, source.line_number});
    }

    void DIP::add_source_input(const std::string& sname, const std::string& spath, const Source& parent) {
        std::string source_name = source.name + "_" + std::string(DIRECT_SOURCE) + std::to_string(num_sources);
        num_sources++;
        Source sparent = {source_name, parent.line_number};
        EnvSource senv = parse_source(sname, path_from_utf8(spath), sparent, env.project_file_reader());
        senv.parent = parent;
        senv.named_source = true;
        env.sources.append(sname, senv);
    }

    void DIP::add_unit(const std::string& uname, const std::string& uexpr) {
        env.units.append(uname, uexpr, source.name);
    }

    void DIP::add_override_string(const std::string& source_code) {
        add_override_input(source_code, env.sources.at(source.name).path, {source.name, source.line_number});
    }

    void DIP::add_override_string(const std::string& source_code, const std::string& source_name) {
        add_override_input(
            source_code, env.sources.at(source.name).path, {source.name, source.line_number}, source_name
        );
    }

    void DIP::add_override_input(
        const std::string& source_code,
        const std::filesystem::path& source_file,
        const Source& parent,
        std::string source_name,
        std::string origin
    ) {
        if (source_name.empty())
            source_name = source.name + "_OVERRIDE" + std::to_string(num_overrides);
        std::queue<Line> override_lines;
        parse_lines(override_lines, source_code, source_name);
        const auto nodes = parse_code_nodes(override_lines);
        if (std::all_of(nodes.begin(), nodes.end(), [](const auto& node) { return node->dtype == NodeDtype::Empty; }))
            return;
        auto overrides = env.overrides;
        overrides.append(nodes, 0);
        env.sources.append(source_name, source_file, source_code, parent);
        // Keep the exact parsed text: evaluated nodes cannot reconstruct comments or whitespace.
        env.record_applied_override_source(
            {source_name, generic_path_to_utf8(source_file), source_code, std::move(origin), source_name}
        );
        env.overrides = std::move(overrides);
        ++num_overrides;
    }

    void DIP::add_override_file(const std::filesystem::path& source_file) {
        add_override_file_input(source_file, {source.name, source.line_number});
    }

    void DIP::add_override_file_input(const std::filesystem::path& source_file, const Source& parent) {
        add_override_input(env.read_project_file(source_file), source_file, parent, {}, "file");
    }

    void DIP::add_project(const std::filesystem::path& project_file) {
        std::vector<std::filesystem::path> include_stack;
        add_project_file(project_file, include_stack, {source.name, source.line_number});
    }

    void DIP::add_project_file(
        const std::filesystem::path& project_file, std::vector<std::filesystem::path>& include_stack,
        const Source& parent
    ) {
        const std::filesystem::path absolute_project = std::filesystem::absolute(project_file).lexically_normal();
        std::error_code path_error;
        const auto canonical_project = std::filesystem::weakly_canonical(absolute_project, path_error);
        const auto identity = path_error ? absolute_project : canonical_project;
        if (std::find(include_stack.begin(), include_stack.end(), identity) != include_stack.end()) {
            throw SyntaxException(
                "Cyclic DIPfile include",
                "The project includes `" + path_to_utf8(absolute_project) + "` more than once in one include chain.",
                "Remove the recursive diplfile[] entry.", __FILE__, __LINE__, Line{"", parent}
            );
        }
        include_stack.push_back(identity);
        const std::string project_source = source.name + "_project" + std::to_string(num_projects++);

        const Environment project = parse_project_manifest(absolute_project, env.project_file_reader(), project_source);

        const EnvSource& project_definition = project.sources.at(project_source);
        env.sources.append(
            project_source, absolute_project, project_definition.code, parent
        );
        const std::filesystem::path project_directory = absolute_project.parent_path();

        if (project.hierarchy.has_collection("diplfile")) {
            const Collection& collection = project.hierarchy.get_collection("diplfile");
            for (const std::string& index : collection.items) {
                const std::string item = "diplfile[" + index + "]";
                const auto node = project.get_node(item + ".file");
                const auto declared_file = project[item + ".file"].as<std::string>();
                if (declared_file.empty())
                    throw SyntaxException(
                        "Invalid DIPfile entry", "A diplfile[] item needs a nonempty file path.",
                        "Set file to a DIPfile path relative to this manifest.", __FILE__, __LINE__, project_field_line(node)
                    );
                const auto included_file = project_path(project_directory, declared_file).lexically_normal();
                const auto include_line = project_field_line(node).source.line_number;
                env.record_project_entry(
                    {ProjectEntry::Kind::Include,
                     {},
                     declared_file,
                     generic_path_to_utf8(included_file),
                     project_source,
                     include_line}
                );
                add_project_file(included_file, include_stack, {project_source, include_line});
            }
        }

        if (project.hierarchy.has_collection("units")) {
            const Collection& collection = project.hierarchy.get_collection("units");
            for (const std::string& index : collection.items) {
                const std::string item = "units[" + index + "]";
                const std::string name = project[item + ".name"].as<std::string>();
                add_unit(name, project[item + ".unit"].as<std::string>());
                auto& unit = env.units.at(name);
                unit.source_name = project_source;
                unit.source_line = project_field_line(project.get_node(item + ".unit")).source.line_number;
                env.record_project_entry(
                    {ProjectEntry::Kind::Unit,
                     name,
                     project[item + ".unit"].as<std::string>(),
                     {},
                     project_source,
                     unit.source_line}
                );
            }
        }
        if (project.hierarchy.has_collection("sources")) {
            const Collection& collection = project.hierarchy.get_collection("sources");
            for (const std::string& index : collection.items) {
                const std::string item = "sources[" + index + "]";
                const auto filepath = project_path(project_directory, project[item + ".filepath"].as<std::string>());
                const auto node = project.get_node(item + ".filepath");
                add_source_input(
                    project[item + ".name"].as<std::string>(),
                    generic_path_to_utf8(filepath),
                    {project_source, project_field_line(node).source.line_number}
                );
                env.record_project_entry(
                    {ProjectEntry::Kind::Source,
                     project[item + ".name"].as<std::string>(),
                     project[item + ".filepath"].as<std::string>(),
                     generic_path_to_utf8(filepath),
                     project_source,
                     project_field_line(node).source.line_number}
                );
            }
        }
        if (project.hierarchy.has_collection("schemas")) {
            const Collection& collection = project.hierarchy.get_collection("schemas");
            for (const std::string& index : collection.items) {
                const std::string item = "schemas[" + index + "]";
                const std::string name = project[item + ".name"].as<std::string>();
                const auto file = project.get_node(item + ".file");
                const auto string = project.get_node(item + ".string");
                const bool has_file = file->value != nullptr;
                const bool has_string = string->value != nullptr;
                if (has_file == has_string) {
                    throw SyntaxException(
                        "Invalid DIP project schema entry",
                        "Each schemas[] item must define exactly one of `file` or `string`.",
                        "Set one field and leave the other as none.",
                        __FILE__,
                        __LINE__,
                        project_field_line(file)
                    );
                }
                const auto location_node = has_file ? file : string;
                const Source parent = {project_source, project_field_line(location_node).source.line_number};
                if (has_file) {
                    add_schema_file_input(
                        name, project_path(project_directory, project[item + ".file"].as<std::string>()), parent
                    );
                } else {
                    add_schema_string_input(
                        name, project[item + ".string"].as<std::string>(), absolute_project, parent
                    );
                }
                env.record_project_entry(
                    {ProjectEntry::Kind::Schema,
                     name,
                     has_file ? project[item + ".file"].as<std::string>() : project[item + ".string"].as<std::string>(),
                     has_file ? generic_path_to_utf8(
                                    project_path(project_directory, project[item + ".file"].as<std::string>())
                                )
                              : std::string{},
                     project_source,
                     parent.line_number}
                );
            }
        }
        if (project.hierarchy.has_collection("overrides")) {
            const Collection& collection = project.hierarchy.get_collection("overrides");
            for (const std::string& index : collection.items) {
                const std::string item = "overrides[" + index + "]";
                const auto node = project.get_node(item + ".file");
                add_override_file_input(
                    project_path(project_directory, project[item + ".file"].as<std::string>()),
                    {project_source, project_field_line(node).source.line_number}
                );
                env.record_project_entry(
                    {ProjectEntry::Kind::Override,
                     {},
                     project[item + ".file"].as<std::string>(),
                     generic_path_to_utf8(
                         project_path(project_directory, project[item + ".file"].as<std::string>())
                     ),
                     project_source,
                     project_field_line(node).source.line_number}
                );
            }
        }
        if (project.hierarchy.has_collection("code")) {
            const Collection& collection = project.hierarchy.get_collection("code");
            for (const std::string& index : collection.items) {
                const std::string item = "code[" + index + "]";
                const auto file = project.get_node(item + ".file");
                const auto string = project.get_node(item + ".string");
                const bool has_file = file->value != nullptr;
                const bool has_string = string->value != nullptr;
                if (has_file == has_string) {
                    throw SyntaxException(
                        "Invalid DIP project code entry",
                        "Each code[] item must define exactly one of `file` or `string`.",
                        "Set one field and leave the other as none.",
                        __FILE__,
                        __LINE__,
                        project_field_line(file)
                    );
                }
                const auto location_node = has_file ? file : string;
                const Source parent = {project_source, project_field_line(location_node).source.line_number};
                if (has_file) {
                    add_file_input(
                        project_path(project_directory, project[item + ".file"].as<std::string>()), {}, true, parent
                    );
                } else {
                    add_string_input(project[item + ".string"].as<std::string>(), absolute_project, parent);
                }
                env.record_project_entry(
                    {ProjectEntry::Kind::Code,
                     {},
                     has_file ? project[item + ".file"].as<std::string>() : project[item + ".string"].as<std::string>(),
                     has_file ? generic_path_to_utf8(
                                    project_path(project_directory, project[item + ".file"].as<std::string>())
                                )
                              : std::string{},
                     project_source,
                     parent.line_number}
                );
            }
        }
        include_stack.pop_back();
    }

    void DIP::add_project(const ProjectInput& project) {
        for (const auto& unit : project.units)
            add_unit(unit.name, unit.text);
        for (const auto& schema : project.schemas)
            add_schema_string(schema.name, schema.text);
        for (const auto& entry : project.overrides)
            add_override_string(entry.text, entry.name);
        for (const auto& entry : project.code)
            add_string(entry.text, entry.name);
    }

    void DIP::load_functions(const std::string& module) {
        if (function_modules.count(module))
            return;
        auto functions = env.functions;
        register_function_module(functions, module);
        // Nobody gets half a chemistry set if registration hits a name collision.
        auto modules = function_modules;
        modules.insert(module);
        env.functions = std::move(functions);
        function_modules = std::move(modules);
    }

    void DIP::add_function_value(const std::string& name, FunctionList::DataFunctionType func) {
        env.functions.append_value(name, std::move(func), source.name);
    }

    void DIP::add_function_nodes(const std::string& name, FunctionList::NodesFunctionType func) {
        env.functions.append_nodes(name, std::move(func), source.name);
    }

    void DIP::add_function_value(const std::string& name, FunctionList::ArgumentDataFunctionType func) {
        env.functions.append_value(name, std::move(func), source.name);
    }

    void DIP::add_function_nodes(const std::string& name, FunctionList::ArgumentNodesFunctionType func) {
        env.functions.append_nodes(name, std::move(func), source.name);
    }

    std::string DIP::to_string() {
        return "DIP";
    }

    // Set nodes that can preceeding an option
    static constexpr std::array<NodeDtype, 5> preceeding_nodes = {
        NodeDtype::Boolean, NodeDtype::Integer, NodeDtype::Float, NodeDtype::String, NodeDtype::Table
    };

    inline void set_node_property(
        const BaseNode::PointerType& current_node, const BaseNode::PointerType& previous_node
    ) {
        // assign properties to the previous value node
        PropertyNode::PointerType pnode = std::dynamic_pointer_cast<PropertyNode>(current_node);
        const bool is_metadata =
            (pnode->ptype >= PropertyType::Description && pnode->ptype < PropertyType::Delimiter) ||
            pnode->ptype == PropertyType::MetadataConstraint;
        if (!previous_node ||
            (!is_metadata && std::find(preceeding_nodes.begin(), preceeding_nodes.end(), previous_node->dtype) ==
                                 preceeding_nodes.end())) {
            std::stringstream ss;
            for (size_t i = 0; i < preceeding_nodes.size(); i++) {
                if (i == preceeding_nodes.size() - 1)
                    ss << " and ";
                else if (i > 0)
                    ss << ", ";
                ss << NodeDtypeNames.at(preceeding_nodes[i]);
            }
            throw dip::SyntaxException(
                "Cannot set a property on a non-value node",
                "Only value nodes (" + ss.str() + ") can have properties, but the node type is `" +
                    (previous_node ? NodeDtypeNames.at(previous_node->dtype) : "none") + "`.",
                "Remove the property or move it behind a value node.",
                __FILE__,
                __LINE__,
                pnode->line
            );
        }
        if (previous_node->indent >= pnode->indent || (pnode->indent - previous_node->indent) != INDENT_STEP)
            throw dip::SyntaxException(
                "Node property has an invalid indent",
                "The property is indented " + std::to_string(pnode->indent) + " spaces, but it should be " +
                    std::to_string(previous_node->indent + INDENT_STEP) + " spaces.",
                "Indent the property " + std::to_string(INDENT_STEP) + " spaces more than the preceding node.",
                __FILE__,
                __LINE__,
                pnode->line
            );
        if (!previous_node->set_property(pnode->ptype, pnode->value_raw, pnode->units_raw)) {
            if (pnode->ptype == PropertyType::MetadataConstraint)
                throw dip::SyntaxException(
                    "Invalid metadata constraint",
                    "The metadata name or constraint rule is not supported.",
                    "Use a supported metadata name followed by `required` or `nonempty`.",
                    __FILE__, __LINE__, pnode->line
                );
            throw dip::SyntaxException(
                "Node property could not be set",
                "The property could not be assigned to the preceding value node `" + previous_node->path.name + "`.",
                "Check the property and the preceding node.",
                __FILE__,
                __LINE__,
                pnode->line
            );
        }
    }

    inline void set_schema_property(
        const BaseNode::PointerType& schema_node, const BaseNode::PointerType& current_node
    ) {
        auto property = std::dynamic_pointer_cast<PropertyNode>(current_node);
        if (property->indent - schema_node->indent != INDENT_STEP)
            throw dip::SyntaxException(
                "Schema metadata has an invalid indent",
                "A schema metadata property must be indented one level beneath its declaration.",
                "Indent the property " + std::to_string(INDENT_STEP) + " spaces more than the schema declaration.",
                __FILE__,
                __LINE__,
                property->line
            );
        if (property->ptype == PropertyType::MetadataConstraint) {
            if (!schema_node->set_property(property->ptype, property->value_raw, property->units_raw))
                throw dip::SyntaxException(
                    "Invalid schema metadata constraint",
                    "The metadata name or constraint rule is not supported.",
                    "Use a supported metadata name followed by `required` or `nonempty`.",
                    __FILE__, __LINE__, property->line
                );
            return;
        }
        if (!schema_node->set_property(property->ptype, property->value_raw, property->units_raw))
            throw dip::SyntaxException(
                "Invalid schema property",
                "Only metadata properties can describe a schema.",
                "Use a ? metadata property before the first schema value node.",
                __FILE__,
                __LINE__,
                property->line
            );
    }

    void DIP::add_schema_string(const std::string& name, const std::string& source_code) {
        add_schema_string_input(name, source_code, env.sources.at(source.name).path, {source.name, source.line_number});
    }

    void DIP::add_schema_string_input(
        const std::string& name,
        const std::string& source_code,
        const std::filesystem::path& source_file,
        const Source& parent
    ) {
        const std::string source_name = source.name + "_" + std::string(STRING_SOURCE) + std::to_string(num_strings++);
        add_schema_input(name, source_code, source_file, source_name, parent);
        env.sources.at(source_name).embedded = true;
        auto& schema = env.schemas.at(name);
        schema.registration_source_name = parent.name;
        schema.registration_line = parent.line_number;
    }

    void DIP::add_schema_file(const std::string& name, const std::filesystem::path& source_file) {
        add_schema_file_input(name, source_file, {source.name, source.line_number});
    }

    void DIP::add_schema_file_input(
        const std::string& name, const std::filesystem::path& source_file, const Source& parent
    ) {
        const std::string source_name = source.name + "_" + std::string(FILE_SOURCE) + std::to_string(num_files++);
        add_schema_input(name, env.read_project_file(source_file), source_file, source_name, parent);
        auto& schema = env.schemas.at(name);
        schema.registration_source_name = parent.name;
        schema.registration_line = parent.line_number;
    }

    void DIP::add_schema_input(
        const std::string& name,
        const std::string& source_code,
        const std::filesystem::path& source_file,
        const std::string& source_name,
        const Source& parent
    ) {
        if (!std::regex_match(name, std::regex(std::string(PATTERN_KEYWORD) + "+")))
            throw dip::SyntaxException(
                "Invalid schema name",
                "The schema name `" + name + "` is not a DIPL keyword.",
                "Use a nonempty name containing only letters, digits, underscores, and hyphens.",
                __FILE__,
                __LINE__
            );
        std::queue<Line> schema_lines;
        parse_lines(schema_lines, source_code, source_name);
        auto body = parse_code_nodes(schema_lines);
        BaseNode::ListType schema_nodes;
        BaseNode::PointerType previous = nullptr;
        ValueMetadata schema_metadata;
        std::vector<MetadataConstraint> instance_constraints;
        for (const auto& node : body) {
            if (node->dtype == NodeDtype::Empty)
                continue;
            if (node->dtype == NodeDtype::Schema)
                throw dip::SyntaxException(
                    "Unexpected schema declaration",
                    "A schema body cannot contain a $schema declaration.",
                    "Pass the body without its $schema wrapper.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
            if (node->dtype == NodeDtype::Override)
                throw dip::SyntaxException(
                    "Invalid override region",
                    "An $override directive cannot be declared inside a schema.",
                    "Use a top-level region with fully qualified target paths.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
            check_indent(previous, node);
            if (!previous && node->indent != 0)
                throw dip::SyntaxException(
                    "Schema body has an invalid indent",
                    "The first node must start at indentation zero.",
                    "Remove the extra indentation from the schema body.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
            if (node->dtype == NodeDtype::Property) {
                if (!previous) {
                    auto property = std::dynamic_pointer_cast<PropertyNode>(node);
                    if (property->ptype == PropertyType::MetadataConstraint) {
                        BaseNode holder;
                        holder.line = node->line;
                        if (!holder.set_property(property->ptype, property->value_raw, property->units_raw))
                            throw dip::SyntaxException(
                                "Invalid schema metadata constraint",
                                "The metadata name or constraint rule is not supported.",
                                "Use a supported metadata name followed by `required` or `nonempty`.",
                                __FILE__, __LINE__, node->line
                            );
                        for (auto constraint : holder.metadata_constraints) {
                            constraint.schema_name = name;
                            instance_constraints.push_back(std::move(constraint));
                        }
                        continue;
                    }
                    if (!schema_metadata.set_property(property->ptype, property->value_raw))
                        throw dip::SyntaxException(
                            "Invalid schema property",
                            "Only metadata properties can describe a schema.",
                            "Use a ? metadata property before the first schema value node.",
                            __FILE__,
                            __LINE__,
                            node->line
                        );
                } else {
                    set_node_property(node, previous);
                }
            } else {
                schema_nodes.push_back(node);
                previous = node;
            }
        }
        if (schema_nodes.empty())
            throw dip::SyntaxException(
                "Schema does not contain any value nodes",
                "The schema is empty and does not contain any value nodes.",
                "Declare or define value nodes in the schema.",
                __FILE__,
                __LINE__
            );
        // Schema nodes are stored one level beneath their application point.
        for (const auto& node : schema_nodes)
            node->indent += INDENT_STEP;
        for (const auto& node : schema_nodes)
            for (auto& constraint : node->metadata_constraints)
                constraint.schema_name = name;
        env.schemas.append(
            name, schema_nodes, source_name, schema_metadata, schema_nodes.front()->line.source.line_number,
            instance_constraints
        );
        env.sources.append(source_name, source_file, source_code, parent);
    }

    std::vector<core::Diagnostic> DIP::collect_syntax_diagnostics(std::size_t max_diagnostics) const {
        std::vector<core::Diagnostic> diagnostics;
        if (max_diagnostics == 0)
            return diagnostics;
        auto remaining = lines;
        (void)parse_code_nodes(remaining, &diagnostics, max_diagnostics);
        for (auto& diagnostic : diagnostics) {
            if (!diagnostic.location)
                continue;
            const auto source_entry = env.sources.entries().find(diagnostic.location->source);
            if (source_entry != env.sources.entries().end() && !source_entry->second.embedded &&
                !source_entry->second.path.empty())
                diagnostic.location->source = source_entry->second.path;
        }
        return diagnostics;
    }

    Environment DIP::parse(
        bool record_dependency_graph, bool retain_block_inputs, bool allow_unset_setup_values
    ) {
        NodeList<BaseNode> queue = parse_code_nodes(lines);
        NodeList<BaseNode> queue_filtered;

        // set properties to nodes and aggregate schemas
        BaseNode::PointerType previous_node = nullptr;
        std::set<std::string> sources_with_nodes;
        for (size_t i = 0; i < queue.size(); ++i) {
            BaseNode::PointerType current_node = queue.at(i);
            if (current_node->dtype != NodeDtype::Property && current_node->dtype != NodeDtype::Empty)
                sources_with_nodes.insert(current_node->line.source.name);
            if (current_node->dtype == NodeDtype::Property) {
                const auto property = std::dynamic_pointer_cast<PropertyNode>(current_node);
                if (property->ptype == PropertyType::MetadataConstraint)
                    throw dip::SyntaxException(
                        "Metadata constraints require a schema",
                        "The !metadata directive can only be declared inside a schema.",
                        "Place it in a $schema definition, on the schema itself or beneath a schema member.",
                        __FILE__, __LINE__, current_node->line
                    );
                const bool is_metadata =
                    property->ptype >= PropertyType::Description && property->ptype < PropertyType::Delimiter;
                const std::string& source_name = current_node->line.source.name;
                if (is_metadata && current_node->indent == 0 && !sources_with_nodes.count(source_name)) {
                    const auto source = env.sources.entries().find(source_name);
                    if (source == env.sources.entries().end() ||
                        !env.sources.at(source_name).metadata.set_property(property->ptype, property->value_raw))
                        throw dip::SyntaxException(
                            "Invalid source metadata",
                            "The metadata property could not be assigned to its source.",
                            "Place a supported ? metadata property at indentation zero before the source's first node.",
                            __FILE__,
                            __LINE__,
                            current_node->line
                        );
                } else {
                    set_node_property(current_node, previous_node);
                }
            } else if (current_node->dtype == NodeDtype::Schema) {
                // create a schema and aggregate all child nodes
                check_indent(previous_node, current_node);
                BaseNode::ListType schema_nodes;
                BaseNode::PointerType schema_previous = current_node;
                while (i + 1 < queue.size()) {
                    BaseNode::PointerType schema_node = queue.at(i + 1);
                    check_indent(schema_previous, schema_node);
                    if (schema_node->indent <= current_node->indent)
                        break;
                    if (schema_node->dtype == NodeDtype::Override)
                        throw dip::SyntaxException(
                            "Invalid override region",
                            "An $override directive cannot be declared inside a schema.",
                            "Use a top-level region with fully qualified target paths.",
                            __FILE__,
                            __LINE__,
                            schema_node->line
                        );
                    if (schema_node->dtype == NodeDtype::Property && schema_previous == current_node) {
                        set_schema_property(schema_previous, schema_node);
                        ++i;
                        continue;
                    }
                    schema_node->indent -= current_node->indent; // strip schema indent from aggregated nodest
                    if (schema_node->dtype == NodeDtype::Property) {
                        set_node_property(schema_node, schema_previous);
                    } else {
                        schema_nodes.push_back(schema_node);
                        schema_previous = schema_node;
                    }
                    i++;
                }
                previous_node = schema_previous;
                if (schema_nodes.size() > 0) {
                    auto schema = std::dynamic_pointer_cast<SchemaNode>(current_node);
                    const std::string schema_name = current_node->value_raw.at(0);
                    for (const auto& schema_member : schema_nodes)
                        for (auto& constraint : schema_member->metadata_constraints)
                            constraint.schema_name = schema_name;
                    env.schemas.append(
                        schema_name,
                        schema_nodes,
                        current_node->line.source.name,
                        schema->metadata,
                        current_node->line.source.line_number,
                        schema->instance_metadata_constraints
                    );
                } else {
                    throw dip::SyntaxException(
                        "Schema does not contain any value nodes",
                        "The schema is empty and does not contain any value nodes.",
                        "Declare or define value nodes in the schema.",
                        __FILE__,
                        __LINE__,
                        current_node->line
                    );
                }
            } else if (current_node->dtype == NodeDtype::Override) {
                if (current_node->indent != 0)
                    throw dip::SyntaxException(
                        "Invalid override region",
                        "An $override directive must be at the top level.",
                        "Move the directive to indentation zero.",
                        __FILE__,
                        __LINE__,
                        current_node->line
                    );
                BaseNode::ListType body;
                while (i + 1 < queue.size() &&
                       (queue.at(i + 1)->dtype == NodeDtype::Empty || queue.at(i + 1)->indent > current_node->indent))
                    body.push_back(queue.at(++i));
                if (!body.empty()) {
                    // Slice the original source by line rather than rebuilding the directive
                    // from parsed nodes; that preserves the bytes actually supplied by the user.
                    const auto& code = env.sources.at(current_node->line.source.name).code;
                    const auto start_line = current_node->line.source.line_number;
                    const auto last_line = body.back()->line.source.line_number;
                    size_t begin = 0;
                    for (size_t line = 1; line < start_line && begin < code.size(); ++line) {
                        const auto newline = code.find('\n', begin);
                        begin = newline == std::string::npos ? code.size() : newline + 1;
                    }
                    size_t end = begin;
                    for (size_t line = start_line; line <= last_line && end < code.size(); ++line) {
                        const auto newline = code.find('\n', end);
                        end = newline == std::string::npos ? code.size() : newline + 1;
                    }
                    env.record_applied_override_source(
                        {current_node->line.source.name + "_OVERRIDE_LINE" + std::to_string(start_line),
                         env.sources.at(current_node->line.source.name).path,
                         code.substr(begin, end - begin), "inline", {}}
                    );
                }
                env.overrides.append(body, INDENT_STEP);
                previous_node = nullptr;
            } else {
                // push rest of the nodes to the filtered node queue
                if (previous_node)
                    check_indent(previous_node, current_node);
                if (current_node->dtype != NodeDtype::Empty)
                    previous_node = current_node;
                queue_filtered.push_back(current_node);
            }
        }
        queue = std::move(queue_filtered);

        // parse other nodes
        Environment target = env;
        target.set_dependency_recording(record_dependency_graph);
        target.set_block_input_recording(retain_block_inputs);
        std::unordered_map<std::string, ValueNode::PointerType> node_index;
        node_index.reserve(target.nodes.size() + queue.size());
        // Both flags are monotonic: a removed deferred node may cause an extra scan, never a missed one.
        bool has_local_links = false;
        bool has_deferred_nodes = false;
        for (const auto& existing : target.nodes.get_nodes())
            if (existing) {
                node_index.try_emplace(existing->path.name, existing);
                has_local_links |= existing->dtype == NodeDtype::Link;
                has_deferred_nodes |= existing->dtype == NodeDtype::Deferred;
            }
        size_t next_item_group = 0;
        while (queue.size() > 0 || next_item_group < target.overrides.item_group_count()) {
            if (queue.size() == 0) {
                auto group = target.overrides.materialize_item_group(next_item_group++, target.hierarchy);
                if (!group)
                    continue;
                queue.push_back(group);
            }
            BaseNode::PointerType node = queue.pop_front();
            BaseNode::PointerType replacement;
            ExceptionLocationScope request_scope(node->line);
            ValueNode::PointerType declared;
            bool suppress_value = false;
            bool already_defined = false;
            bool graph_value_evaluated = false;
            const bool value_node = node->dtype == NodeDtype::Boolean || node->dtype == NodeDtype::Integer ||
                                    node->dtype == NodeDtype::Float || node->dtype == NodeDtype::String ||
                                    node->dtype == NodeDtype::Link;
            std::string graph_path;
            if (!target.branching.false_case() && (value_node || node->dtype == NodeDtype::Modification))
                graph_path = target.branching.clean_name(target.hierarchy.resolve_list_selectors(
                    target.hierarchy.get_current_path(node->indent, node->path.name).name
                ));
            if (!target.branching.false_case() &&
                (node->dtype == NodeDtype::Boolean || node->dtype == NodeDtype::Integer ||
                 node->dtype == NodeDtype::Float || node->dtype == NodeDtype::String ||
                 node->dtype == NodeDtype::Link ||
                 node->dtype == NodeDtype::Modification)) {
                const std::string& path = graph_path;
                if (node->dtype == NodeDtype::Modification && has_local_links)
                    target.validate_write_path(path);
                const auto existing = node_index.find(path);
                if (existing != node_index.end()) {
                    already_defined = true;
                    suppress_value = existing->second->override;
                }
                if (!already_defined && node->dtype != NodeDtype::Modification) {
                    replacement = target.overrides.find(path, &target.hierarchy);
                    if (replacement)
                        declared = std::dynamic_pointer_cast<ValueNode>(node);
                }
            }
            // Perform specific node parsing outside of a condition block or inside of a valid condition block
            if (!target.branching.false_case() || node->dtype == NodeDtype::Case) {
                BaseNode::ListType parsed;
                if (replacement && declared) {
                    std::optional<Environment::DependencyScope> graph_scope;
                    if (record_dependency_graph)
                        graph_scope.emplace(
                            target,
                            "?" + graph_path,
                            DependencyEventKind::Value,
                            core::SourceLocation{
                                replacement->line.source.name,
                                replacement->line.source.line_number,
                                replacement->line.code
                            }
                        );
                    {
                        ExceptionLocationScope override_scope(replacement->line);
                        declared->apply_override(replacement, target, Path(graph_path));
                        target.record_block_input(*declared, *replacement, graph_path);
                    }
                    graph_value_evaluated = record_dependency_graph;
                    target.overrides.consume(replacement->path.name);
                } else if (!suppress_value) {
                    if (value_node && !already_defined &&
                        !(node->value_origin == ValueOrigin::Empty && node->value_raw.empty())) {
                        std::optional<Environment::DependencyScope> graph_scope;
                        if (record_dependency_graph) {
                            graph_scope.emplace(
                                target,
                                "?" + graph_path,
                                DependencyEventKind::Value,
                                core::SourceLocation{
                                    node->line.source.name, node->line.source.line_number, node->line.code
                                }
                            );
                            const auto imported = std::dynamic_pointer_cast<ValueNode>(node);
                            if (imported && !imported->copied_from.empty())
                                target.record_import_origin(imported->copied_from);
                        }
                        parsed = node->parse(target);
                        graph_value_evaluated = record_dependency_graph;
                    } else if (node->dtype == NodeDtype::Case) {
                        std::optional<Environment::DependencyScope> graph_scope;
                        if (record_dependency_graph)
                            graph_scope.emplace(
                                target,
                                "#case:pending",
                                DependencyEventKind::Decision,
                                core::SourceLocation{
                                    node->line.source.name, node->line.source.line_number, node->line.code
                                }
                            );
                        parsed = node->parse(target);
                        if (record_dependency_graph) {
                            const auto case_node = std::dynamic_pointer_cast<CaseNode>(node);
                            if (case_node)
                                target.set_active_dependency_owner("#case:" + std::to_string(case_node->case_id));
                        }
                    } else {
                        if (node->dtype != NodeDtype::Modification || has_deferred_nodes)
                            parsed = node->parse(target);
                    }
                }
                if (parsed.size() > 0) {
                    while (parsed.size() > 0) {
                        queue.push_front(parsed.back());
                        parsed.pop_back();
                    }
                    continue;
                }
                if (value_node && !replacement && !suppress_value && !already_defined)
                    target.record_block_input(*node, *node, graph_path);
            }
            // Create hierarchical names
            // Keep case-qualified paths for branch bookkeeping, while active nodes
            // register their collections under the final semantic paths.
            const bool active_hierarchy = node->dtype != NodeDtype::Case && !target.branching.false_case();
            if (active_hierarchy)
                target.hierarchy.record(node, nodes_nohierarchy, [&](const std::string& path) {
                    return target.branching.clean_name(path);
                });
            else
                target.hierarchy.record(node, nodes_nohierarchy);
            if (active_hierarchy && node->dtype == NodeDtype::Group && !node->metadata.present.empty())
                target.hierarchy.merge_metadata(target.branching.clean_name(node->path.name), node->metadata);
            if (active_hierarchy && node->dtype == NodeDtype::Group)
                target.record_declaration(target.branching.clean_name(node->path.name), node->line);
            if (active_hierarchy && node->dtype == NodeDtype::Group) {
                const auto group = std::dynamic_pointer_cast<GroupNode>(node);
                const std::string path = target.branching.clean_name(node->path.name);
                if (node->dtype_raw[1] == KEYWORD_MAP || node->dtype_raw[1] == KEYWORD_LIST) {
                    for (const auto& schema : node->value_raw)
                        target.record_schema_application(path, schema, false, node->line);
                } else if (group) {
                    for (const auto& [schema, inherited] : group->new_schema_applications)
                        target.record_schema_application(path, schema, inherited, node->line);
                }
            }
            if (node->dtype == NodeDtype::Group && !node->schemas.empty()) {
                const std::string path =
                    active_hierarchy ? target.branching.clean_name(node->path.name) : node->path.name;
                target.hierarchy.set_schemas(path, node->schemas);
            }
            // Add nodes to the node list
            if (std::find(nodes_notypes.begin(), nodes_notypes.end(), node->dtype) != nodes_notypes.end()) {
                continue;
            } else if (node->dtype == NodeDtype::Case) {
                target.branching.solve_case(node);
            } else if (target.branching.false_case()) {
                continue;
            } else {
                target.branching.prepare_node(node);
                // Clean node name from cases
                node->path = Path(target.branching.clean_name(node->path.name));
                //  If node was previously defined, modify its value
                bool new_node = true;
                const auto existing = node_index.find(node->path.name);
                if (existing != node_index.end()) {
                    ValueNode::PointerType mnode = existing->second;
                    if (mnode->override) {
                        mnode->validate_modification(node);
                    } else {
                        mnode->validate_constant();
                        if (node->dtype != NodeDtype::Modification && node->value_origin == ValueOrigin::Empty &&
                            node->value_raw.empty()) {
                            mnode->modify_value(node, target);
                        } else {
                            std::optional<Environment::DependencyScope> graph_scope;
                            if (record_dependency_graph)
                                graph_scope.emplace(
                                    target,
                                    "?" + node->path.name,
                                    DependencyEventKind::Value,
                                    core::SourceLocation{
                                        node->line.source.name, node->line.source.line_number, node->line.code
                                    }
                                );
                            mnode->modify_value(node, target);
                            graph_value_evaluated = record_dependency_graph;
                        }
                    }
                    new_node = false;
                }
                if (new_node) {
                    if (node->dtype == NodeDtype::Modification) {
                        std::string prefix = source.name + "_" + std::string(STRING_SOURCE);
                        if (node->line.source.name.compare(0, prefix.size(), prefix) == 0)
                            throw dip::SyntaxException(
                                "Modifying undefined node",
                                "The node type has not been defined and no previous node definition was found.",
                                "Specify a type such as `bool` or `float`, or add a declaration before this node.",
                                __FILE__,
                                __LINE__,
                                node->line
                            );
                    }
                    ValueNode::PointerType vnode = std::dynamic_pointer_cast<ValueNode>(node);
                    if (!vnode)
                        throw dip::ParserException(
                            "Cannot insert a node without a value into an environment",
                            "The node value is undefined and must be set before insertion into the environment.",
                            "Check why the node value was not set correctly.",
                            __FILE__,
                            __LINE__,
                            node->line
                        );
                    target.nodes.push_back(vnode);
                    node_index.try_emplace(vnode->path.name, vnode);
                    has_local_links |= vnode->dtype == NodeDtype::Link;
                    has_deferred_nodes |= vnode->dtype == NodeDtype::Deferred;
                }
                if (record_dependency_graph && graph_value_evaluated)
                    target.set_value_controls("?" + node->path.name, target.branching.active_case_ids());
            }
        }
        // Case-qualified collection keys are needed while parsing descendants,
        // but the returned environment exposes only evaluated semantic paths.
        std::vector<std::string> internal_collections;
        for (const auto& entry : target.hierarchy.get_collections()) {
            const std::string& path = entry.first;
            if (target.branching.is_internal_path(path))
                internal_collections.push_back(path);
        }
        for (const auto& path : internal_collections)
            target.hierarchy.erase_collection(path);
        target.hierarchy.finalize_collections();
        for (const auto& node : target.nodes.get_nodes()) {
            if (node && !target.hierarchy.has_collection(node->path.name))
                throw dip::ParserException(
                    "Missing evaluated collection",
                    "The evaluated node `" + node->path.name + "` has no hierarchy collection.",
                    "Check the branch and collection declarations that produced this node.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
        }
        const auto unresolved = target.overrides.unresolved();
        if (!unresolved.empty()) {
            const auto entry = target.overrides.find(unresolved.front());
            target.validate_write_path(unresolved.front());
            throw dip::EnvironmentException(
                "Unresolved override",
                "The override target `" + unresolved.front() + "` was not defined.",
                "Define the node outside $override or remove the override.",
                __FILE__,
                __LINE__,
                entry->line
            );
        }
        // Validate nodes
        target.validate_links();
        for (size_t i = 0; i < target.nodes.size(); i++) {
            ValueNode::PointerType vnode = target.nodes.at(i);
            if (vnode) {
                ExceptionLocationScope validation_scope(vnode->override ? vnode->override_line : vnode->line);
                if (!vnode->schemas.empty())
                    throw dip::SyntaxException(
                        "Invalid value-node schema",
                        "The value node `" + vnode->path.name + "` has applied schemas.",
                        "Apply schemas to a group, map item, or list item rather than to a value node.",
                        __FILE__,
                        __LINE__,
                        vnode->line
                    );
                try {
                    const bool deferred_setup_value = allow_unset_setup_values && vnode->setup && !vnode->value;
                    if (!deferred_setup_value)
                        vnode->validate_definition();
                    if (!deferred_setup_value)
                        vnode->validate_options();
                    if (!deferred_setup_value && !vnode->condition.empty()) {
                        std::optional<Environment::DependencyScope> graph_scope;
                        if (record_dependency_graph)
                            graph_scope.emplace(
                                target,
                                "?" + vnode->path.name,
                                DependencyEventKind::Condition,
                                core::SourceLocation{
                                    vnode->line.source.name, vnode->line.source.line_number, vnode->line.code
                                }
                            );
                        vnode->validate_condition(target);
                    }
                    if (!deferred_setup_value)
                        vnode->validate_format();
                } catch (const dip::SyntaxException& exception) {
                    if (!vnode->override)
                        throw;
                    auto info = exception.info();
                    info.details += "\nDeclaration: " + vnode->line.source.name + ":" +
                                    std::to_string(vnode->line.source.line_number) + " | " + vnode->line.code;
                    const auto& sources = target.sources.entries();
                    const auto declaration_source = sources.find(vnode->line.source.name);
                    if (declaration_source != sources.end() && !declaration_source->second.path.empty())
                        info.details += "\nDeclaration file: " + declaration_source->second.path;
                    const auto override_source = sources.find(vnode->override_line.source.name);
                    if (override_source != sources.end() && !override_source->second.path.empty())
                        info.details += "\nOverride file: " + override_source->second.path;
                    info.location = core::SourceLocation{
                        vnode->override_line.source.name,
                        vnode->override_line.source.line_number,
                        vnode->override_line.code
                    };
                    throw dip::SyntaxException(std::move(info));
                }
            } else {
                throw dip::ParserException(
                    "Node in a node list has undefined value",
                    "The node value is undefined and must be set before adding it to the node list.",
                    "Check why the node value was not set correctly.",
                    __FILE__,
                    __LINE__,
                    target.nodes.at(i)->line
                );
            }
        }
        for (const auto& vnode : target.nodes.get_nodes())
            if (vnode && !vnode->metadata_constraints.empty())
                validate_metadata_constraints(vnode->path.name, vnode->metadata, vnode->metadata_constraints, &vnode->line);
        for (const auto& [path, collection] : target.hierarchy.get_collections())
            if (!collection.metadata_constraints.empty())
                validate_metadata_constraints(path, collection.metadata, collection.metadata_constraints);
        // Retain the identity of the bytes actually parsed. Inspection and
        // provenance queries can then reuse these fingerprints without hashing
        // every source again for every requested value.
        target.set_source_manifest(target.get_source_manifest());
        return target;
    }

} // namespace snt::dip
