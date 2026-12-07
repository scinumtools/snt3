#ifndef DIP_DIP_H
#define DIP_DIP_H

#include "environment.h"

#include <array>
#include <filesystem>
#include <iostream>
#include <optional>
#include <queue>
#include <set>
#include <snt/core/diagnostic.h>
#include <string>
#include <vector>

namespace snt::dip {

    /**
     * Find the nearest parent DIPfile for a source or project path.
     */
    std::optional<std::filesystem::path> nearest_project_manifest(const std::filesystem::path& input);

    /**
     * Parse and validate a DIPfile without loading its referenced model files.
     */
    Environment parse_project_manifest(
        const std::filesystem::path& project_file, ProjectFileReader reader = {}, std::string source_name = "DIPfile"
    );

    struct ProjectText {
        std::string name; ///< Registration name or source identity.
        std::string text; ///< Exact text supplied for that registration.
    };

    /**
     * Text-backed project registrations, processed in DIPfile phase order.
     */
    struct ProjectInput {
        std::vector<ProjectText> units;     ///< Unit definitions in declaration order.
        std::vector<ProjectText> schemas;   ///< Schema definitions in declaration order.
        std::vector<ProjectText> code;      ///< Model source texts in declaration order.
        std::vector<ProjectText> overrides; ///< Applied override texts in declaration order.
    };

    class DIP {
      private:
        friend Environment parse_project_manifest(
            const std::filesystem::path& project_file, ProjectFileReader reader, std::string source_name
        );

        static int num_instances; ///< counter of DIP class instances
        int instance_number;      ///< instance number of the current class object
        Environment env;          ///< node environment object
        std::set<std::string> function_modules; ///< Explicitly loaded optional function modules.
        std::queue<Line> lines;   ///< list of code lines that are being processed

        Source source; ///< source information of this class

        static constexpr std::array<NodeDtype, 4> nodes_special = {
            NodeDtype::Empty, NodeDtype::Unit, NodeDtype::Source, NodeDtype::Schema
        }; ///< list of nodes that define some environmental constants or denote empty line
        static constexpr std::array<NodeDtype, 6> nodes_properties = {NodeDtype::Property}; ///< property nodes
        static constexpr std::array<NodeDtype, 1> nodes_hierarchy = {
            NodeDtype::Group
        }; ///< additional nodes that enter node path
        std::vector<NodeDtype> nodes_nohierarchy; ///< list of nodes that do not enter node path
        std::vector<NodeDtype> nodes_notypes;     ///< list of nodes that don't have types

        size_t num_strings = 0;   ///< counter of code inputs from a string
        size_t num_files = 0;     ///< counter of code inputs from a file
        size_t num_sources = 0;   ///< number of explicitely added sources
        size_t num_projects = 0;  ///< number of project manifests added to this parser
        size_t num_overrides = 0; ///< number of host-provided override sources

        void add_project_file(
            const std::filesystem::path& project_file, std::vector<std::filesystem::path>& include_stack,
            const Source& parent
        );

        void register_code_source(
            const std::string& source_code,
            const std::filesystem::path& source_file,
            const Source& parent,
            const std::string& source_name,
            bool embedded
        );
        void add_override_input(
            const std::string& source_code,
            const std::filesystem::path& source_file,
            const Source& parent,
            std::string source_name = {},
            std::string origin = "inline"
        );
        void add_override_file_input(const std::filesystem::path& source_file, const Source& parent);

        void add_schema_input(
            const std::string& name,
            const std::string& source_code,
            const std::filesystem::path& source_file,
            const std::string& source_name,
            const Source& parent
        );
        void add_schema_string_input(
            const std::string& name,
            const std::string& source_code,
            const std::filesystem::path& source_file,
            const Source& parent
        );
        void add_schema_file_input(
            const std::string& name, const std::filesystem::path& source_file, const Source& parent
        );
        void add_string_input(
            const std::string& source_code,
            const std::filesystem::path& source_file,
            const Source& parent,
            std::string source_name = {}
        );
        void add_file_input(
            const std::filesystem::path& source_file, std::string source_name, bool absolute, const Source& parent
        );
        void add_source_input(const std::string& source_name, const std::string& source_file, const Source& parent);

      public:
        /**
         * Load one DIPL file, DIPfile project, or DIPH5 snapshot into a new environment.
         *
         * The filename selects the input kind: .dip/.dipl are parsed as source,
         * DIPfile loads its project registrations, and .diph5 restores a snapshot.
         * The optional flags apply to source and project parsing; snapshots keep
         * the graph state saved in the file.
         *
         * @param path Path to the input artifact.
         * @param record_dependency_graph Record evaluation dependencies when parsing source.
         * @param retain_block_inputs Retain parsed string blocks in a live environment.
         * @param functions Optional function collections, e.g. {"materials"}; rejected for snapshots.
         * @return The evaluated or restored environment.
         */
        static Environment load(
            const std::filesystem::path& path,
            bool record_dependency_graph = false,
            bool retain_block_inputs = false,
            const std::vector<std::string>& functions = {}
        );

        /**
         * * Empty class constructor
         */
        DIP();

        /**
         * Class constructor with a specified source
         * @param src Source of the parent DIP class
         */
        DIP(const Source& src);

        /**
         * Add DIPL code from a string
         * @param source_code Text with a DIPL code
         */
        void add_string(const std::string& source_code);
        /**
         * Add in-memory DIPL code with a stable source name for diagnostics.
         */
        void add_string(const std::string& source_code, const std::string& source_name);

        /**
         * Register a named schema body without a $schema wrapper.
         * Leading ? metadata properties describe the schema definition; properties
         * beneath a value node describe that value in every instance.
         * The schema is available in the Environment::schemas registry after parse().
         */
        void add_schema_string(const std::string& name, const std::string& source_code);
        /**
         * Register a named schema body from a file, with the same rules as add_schema_string().
         */
        void add_schema_file(const std::string& name, const std::filesystem::path& source_file);

        /** Atomically register an unwrapped $override body.
         * Value paths resolve to existing targets; terminal collection item groups may create schema-backed items.
         * An empty or comment-only body makes no changes. */
        void add_override_string(const std::string& source_code);
        /**
         * Add an override body with a stable source name for diagnostics.
         */
        void add_override_string(const std::string& source_code, const std::string& source_name);
        /** Register an unwrapped override body from a file, retaining its source path.
         * An empty or comment-only file makes no changes. */
        void add_override_file(const std::filesystem::path& source_file);

        /**
         * Add DIPL code from a file. Use add_project() for a DIPfile manifest.
         * @param source_file File name of a DIPL code file
         * @param source_name Specific source name of the nodes
         * @param absolute
         */
        void add_file(const std::filesystem::path& source_file, std::string source_name = {}, bool absolute = false);

        /**
         * Add DIPL source
         * @param source_name Name of the new source
         * @param source_file File name of a DIPL source file
         */
        void add_source(const std::string& source_name, const std::string& source_file);

        /**
         * Add unit definition
         * @param unit_name Name of the new units
         * @param unit_expression Unit definition
         */
        void add_unit(const std::string& unit_name, const std::string& unit_expression);

        /**
         * Add a DIP project manifest.
         *
         * The manifest is ordinary DIPL containing diplfile[], units[], sources[], schemas[],
         * overrides[], and ordered code[] records. Included DIPfiles are loaded first
         * in declaration order, with paths relative to the including manifest.
         * Each schemas[] item has a name and exactly one file or string body, without a $schema wrapper. Each
         * overrides[] item has a file containing an unwrapped $override body.
         * Schemas and overrides are registered before model evaluation. Relative
         * paths are resolved from the manifest's directory.
         *
         * @param project_file Path to the DIPfile manifest.
         */
        void add_project(const std::filesystem::path& project_file);
        /**
         * Evaluate a self-contained text bundle with the normal DIPfile rules.
         */
        void add_project(const ProjectBundle& bundle);
        /**
         * Register a project entirely from memory, without filesystem access.
         */
        void add_project(const ProjectInput& project);
        void set_project_file_reader(ProjectFileReader reader) { env.set_project_file_reader(std::move(reader)); }

        /** Load an optional function module, such as "materials" or "hdf5".
         * No optional modules are loaded by default. Repeated loads are harmless.
         * Unknown/unavailable modules and name collisions throw without changing the registry.
         */
        void load_functions(const std::string& module);

        /**
         * Add function that returns a value
         * @param name Name of the function
         * @param func Function pointer
         */
        void add_function_value(const std::string& name, FunctionList::DataFunctionType func);

        /**
         * Add function that returns list of nodes
         * @param name Name of the function
         * @param func Function pointer
         */
        void add_function_nodes(const std::string& name, FunctionList::NodesFunctionType func);

        /** Register a value callback receiving evaluated positional arguments. */
        void add_function_value(const std::string& name, FunctionList::ArgumentDataFunctionType func);
        /** Register a node callback receiving evaluated positional arguments. */
        void add_function_nodes(const std::string& name, FunctionList::ArgumentNodesFunctionType func);

        /**
         * Parse DIPL code lines and return an environment with registered schemas.
         * Dependency recording and retention of parsed string blocks are opt-in.
         */
        Environment parse(
            bool record_dependency_graph = false,
            bool retain_block_inputs = false,
            bool allow_unset_setup_values = false
        );

        /** Collect recoverable statement syntax errors without evaluating the model.
         * Normal parse() remains fail-fast. A malformed multiline statement may
         * consume following lines, so diagnostics are limited to safe boundaries.
         */
        std::vector<core::Diagnostic> collect_syntax_diagnostics(std::size_t max_diagnostics = 100) const;

        /**
         * Get a string representation of the current DIPL instance
         * @return String representation of this class
         */
        std::string to_string();
    };

} // namespace snt::dip

#endif // DIP_DIP_H
