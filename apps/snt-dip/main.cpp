#include "../snt/main.h"

#include "../snt/argparser.h"
#include "../snt/help.h"
#include "snt/api/dip_compare.h"
#include "snt/api/dip_parse.h"

#include <cstddef>
#include <deque>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <snt/dip/inspect/inspector.h>
#include <snt/dip/nodes/parser.h>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace snt;

std::string help_dip() {
    return snt::cli::format_help(R"(
Scientific Numerical Tools v3 (SNT)
Module: Dimensional Input Parameters (DIP)

Usage:
  snt dip init
  snt dip docs [--list | CHAPTER [--list] | CHAPTER#HEADING]
  snt dip format [--check | --write] <file> [<file> ...]
  snt dip validate [--project] [--json] <file> [<file> ...]
  snt dip lint [--project] [--json] <file> [<file> ...]
  snt dip setup <DIPfile> [--output FILE]
  snt dip parse [options]
  snt dip compare <before.diph5> <after.diph5> [options]
  snt dip describe --project DIPfile --path PATH [--format json]
  snt dip schemas --project DIPfile [--format json]
  snt dip sources --project DIPfile [--format json]
  snt dip override-contract --project DIPfile --path PATH [--format json]
  snt dip list --project DIPfile [--query QUERY] [--limit N] [--format json]
  snt dip entries --project DIPfile --path PATH [--format lines|json]
  snt dip records --input FILE --collection MAP [--where-eq FIELD=VALUE] [--field FIELD] [--limit N]
  snt dip preview --project DIPfile --override-file FILE [--format json]
  snt dip package --project DIPfile [--output project.bundle.json] [--include FILE ...]
  snt dip experiment <command> [options]
  snt dip pattern extract INPUT [--format auto|hdf5|netcdf4] [--output FILE]
  snt dip pattern check INPUT --pattern FILE [--json]

Description:
  Evaluate, inspect, compare, and package DIPL projects and DIPH5 snapshots.

Commands:
  init               Initialize a DIP project in the current directory.
  docs               Read the embedded DIPL specification and syntax chapters.
  format             Format DIPL source files.
  validate           Validate DIPL files and DIPfile projects.
  lint               Check evaluated DIPL for advisory issues.
  setup              Create a validated override through guided prompts.
  parse              Evaluate input; print values, save DIPH5, or generate code.
  compare            Compare two saved DIPH5 environments.
  describe           Inspect one evaluated node as JSON.
  schemas            List schema definitions, applications, and associations.
  sources            List the project's registered sources.
  override-contract  Inspect constraints for an override target.
  list               Select evaluated nodes by path and tags.
  entries            List direct group children, map keys, or list indices.
  records            Query selected fields of keyed collection items.
  preview            Validate proposed overrides and show their effect.
  package            Bundle project source files for browser use.
  experiment         Record a DIPH5 v3 execution lifecycle.
  pattern            Extract or validate scientific files using DIPL data patterns.

Options:
  The following options apply to parse. Run 'snt dip <command> --help'
  for options specific to another command.
  -h, --help
      Show help.
  -v, --version
      Show version information.
  -i,--input <type> [<name>] <value>
      Add input (file/string/override_string/override_file/unit/source/schema_string/schema_file).
      override_string takes an unwrapped body of path = value modifications
      and collection item groups. override_file reads such a body from a file.
      Unit, source, and schema inputs require name and value.
  --project <file>
      Load a DIPfile project; override_string/override_file inputs may tune its values.
  --load <file>
      Load an evaluated DIPH5 environment instead of --input.
  --save <file>
      Save the full environment as DIPH5, overwriting the file.
      Report the saved file's absolute path on stderr.
      Request and tag filters affect printed output only.
  --record-graph
      Record evaluation dependencies for inspection and include them in --save output.
  --functions <module> ...
      Explicitly load optional function collections (available: materials). None load by default.
  --generate <cpp|c|fortran|rust|julia|json|json-metadata|yaml> <file>
      Generate static parameters in the selected format, overwriting the file.
      json-metadata writes versioned value records with metadata and provenance.
      Request and tag filters affect printed output only.
  -r,--request <query>
      Request specific nodes (e.g. "family.father").
  --print
      Print nodes with their names and units.
  --value
      Print exactly one defined, unitless scalar without a name or quotes.
      Requires --request. Errors are written to stderr with a nonzero exit status.
  --exists
      Check one exact --request path without printing a value.
      Exit 0 when present (including none), 1 when absent, or 2 on error.
  --type <bool|integer|float|string>
      Require this DIPL type with --value (no implicit conversion).

Examples:
  snt dip parse -i file parameters.dip --print

  snt dip docs expressions#templates

  snt dip parse --project DIPfile --print

  snt dip parse -i file parameters.dip --save parameters.diph5
  snt dip parse --load parameters.diph5 --print
  snt dip parse -i file parameters.dip --generate cpp parameters.hpp
  snt dip compare before.diph5 after.diph5 --scope full
  snt dip describe --project DIPfile --path simulation.cooling --format json
  snt dip list --project DIPfile --query '?simulation.' --limit 50 --format json
  snt dip entries --project DIPfile --path materials
  snt dip records --input findings.dip --collection findings --where-eq category=warning --field quote
  snt dip preview --project DIPfile --override-file candidate.dip --format json
  snt dip package --project DIPfile --output project.bundle.json
  snt dip experiment --help

  snt dip parse \
      -i file parameters.dip \
      -i string "age int = 23 yr" \
      -r "family.father" \
      --print
)");
}

std::string help_dip_parse() {
    return snt::cli::format_help(R"(
Scientific Numerical Tools v3 (SNT)
Module: Dimensional Input Parameters (DIP)
Command: parse

Usage:
  snt dip parse [options]

Description:
  Evaluate DIPL input or load a DIPH5 snapshot, then print, save, or export values.

Options:
  -h, --help
      Show help.
  -v, --version
      Show version information.
  -i,--input <type> [<name>] <value>
      Add input (file/string/override_string/override_file/unit/source/schema_string/schema_file).
      override_string takes an unwrapped body of path = value modifications
      and collection item groups. override_file reads such a body from a file.
      Unit, source, and schema inputs require name and value.
  --project <file>
      Load a DIPfile project; override_string/override_file inputs may tune its values.
  --load <file>
      Load an evaluated DIPH5 environment instead of --input.
  --save <file>
      Save the full environment as DIPH5, overwriting the file.
      Report the saved file's absolute path on stderr.
      Request and tag filters affect printed output only.
  --record-graph
      Record evaluation dependencies for inspection and include them in --save output.
  --functions <module> ...
      Explicitly load optional function collections (available: materials). None load by default.
  --generate <cpp|c|fortran|rust|julia|json|json-metadata|yaml> <file>
      Generate static parameters in the selected format, overwriting the file.
      json-metadata writes versioned value records with metadata and provenance.
      Request and tag filters affect printed output only.
  -r,--request <query>
      Request specific nodes (e.g. "family.father").
  --print
      Print nodes with their names and units.
  --value
      Print exactly one defined, unitless scalar without a name or quotes.
      Requires --request. Errors are written to stderr with a nonzero exit status.
  --exists
      Check one exact --request path without printing a value.
      Exit 0 when present (including none), 1 when absent, or 2 on error.
  --type <bool|integer|float|string>
      Require this DIPL type with --value (no implicit conversion).

Examples:
  snt dip parse -i file parameters.dip --print
  snt dip parse --project DIPfile --print
  snt dip parse -i file parameters.dip --save parameters.diph5
  snt dip parse --load parameters.diph5 --print
  snt dip parse -i file parameters.dip --generate cpp parameters.hpp

  snt dip parse \
      -i file parameters.dip \
      -i string "age int = 23 yr" \
      -r "family.father" \
      --print
)");
}

int module_dip_compare(int argc, char* argv[]) {
    if (argc == 1 || (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h"))) {
        snt::cli::HelpPage page;
        page.module = "Dimensional Input Parameters (DIP)";
        page.command = "compare";
        page.usage = "snt dip compare <before.diph5> <after.diph5> [options]";
        page.description = "Compare two saved environments; exit 0 if equal or 1 if different.";
        page.arguments = "<before.diph5>  Baseline snapshot.\n<after.diph5>   Snapshot to compare.";
        page.options = R"(-h, --help              Show this help.
--scope effective|full   Compare effective values (default) or full saved state
--max-details N         Maximum reported differences (default 50)
--max-array-examples N  Maximum differing indices shown per array (default 3))";
        page.examples =
            "snt dip compare before.diph5 after.diph5\nsnt dip compare before.diph5 after.diph5 --scope full";
        std::cout << snt::cli::render_help(page);
        return 0;
    }
    std::vector<std::string> paths;
    dip::ComparisonOptions options;
    std::size_t max_details = 50;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--scope" || argument == "--max-details" || argument == "--max-array-examples") {
            if (++index >= argc)
                throw std::invalid_argument(argument + " requires a value.");
            const std::string value = argv[index];
            if (argument == "--scope") {
                if (value == "full")
                    options.scope = dip::ComparisonScope::Full;
                else if (value != "effective")
                    throw std::invalid_argument("Scope must be effective or full.");
            } else {
                if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                    throw std::invalid_argument(argument + " requires a nonnegative integer.");
                const auto count = static_cast<std::size_t>(std::stoull(value));
                if (argument == "--max-details")
                    max_details = count;
                else
                    options.max_array_examples = count;
            }
        } else if (!argument.empty() && argument[0] == '-') {
            throw std::invalid_argument("Unknown comparison option: " + argument);
        } else {
            paths.push_back(argument);
        }
    }
    if (paths.size() != 2)
        throw std::invalid_argument("Compare requires exactly two DIPH5 file paths.");
    api::DIPCompare command(paths[0], paths[1]);
    command.set_options(options);
    command.set_max_details(max_details);
    const auto result = command.compare();
    std::cout << api::render_dip_comparison(result, max_details);
    return result.equal() ? 0 : 1;
}

namespace {
    std::string existence_request(const std::string& request) {
        // Validate through the normal reference parser, including collection selectors.
        const auto query = request.find('?') == std::string::npos ? "?" + request : request;
        dip::Parser parser({"{" + query + "}", {}});
        if (!parser.part_reference() || !parser.code.empty() || !parser.value_slice.empty() ||
            parser.value_origin != dip::ValueOrigin::Reference)
            throw std::runtime_error("--exists requires one exact path with --request.");
        const auto& reference = parser.value_raw.front();
        const auto path = reference.substr(reference.find('?') + 1);
        const dip::Path parsed(path);
        if (path.empty() || path.back() == '.' || parsed.kind == dip::Path::Kind::Root)
            throw std::runtime_error("--exists requires one exact path, not a root or subtree query.");
        for (const auto& selector : parsed.collections)
            if (selector.kind == dip::Path::Kind::List)
                throw std::runtime_error("--exists requires an explicit collection item index or key.");
        return reference.front() == '?' ? reference.substr(1) : reference;
    }
} // namespace

int module_dip(ArgParser& argpar) {
    if (argpar.hasKeyword("-h") || argpar.hasKeyword("--help") || argpar.numPositional() < 2 ||
        (argpar.numPositional() == 2 && argpar.getPositionalValue(1) == "parse" && !argpar.hasKeywords())) {
        std::cout
            << (argpar.numPositional() >= 2 && argpar.getPositionalValue(1) == "parse" ? help_dip_parse() : help_dip());
        return 0;
    }
    if (argpar.getPositionalValue(1) != "parse" || argpar.numPositional() != 2) {
        throw std::runtime_error("Unknown DIP command. Use 'snt dip parse --help'.");
    }

    api::DIPParse cmd;
    bool has_input = false;
    bool has_project = false;
    bool has_load = false;
    bool has_save = false;
    std::string save_file;
    bool has_generate = false;
    bool record_graph = false;
    bool has_request = false;
    bool print = false;
    bool value = false;
    bool exists = false;
    bool has_tags = false;
    std::string request;
    std::string type;
    for (const auto& argument : argpar.getAllKeywords()) {
        const auto& key = argument.key;
        const auto& values = argument.values;
        if (key == "-i" || key == "--input") {
            if (values.empty())
                throw std::runtime_error(key + " requires an input type and value.");
            for (size_t i = 0; i < values.size();) {
                const auto& kind = values[i];
                size_t count =
                    (kind == "file" || kind == "string" || kind == "override_string" || kind == "override_file") ? 1
                                                                                                                 : 2;
                if (i + count >= values.size())
                    throw std::runtime_error("Incomplete DIP input: " + kind);
                cmd.argument_add(
                    kind,
                    std::vector<std::string>(
                        values.begin() + static_cast<std::ptrdiff_t>(i + 1),
                        values.begin() + static_cast<std::ptrdiff_t>(i + count + 1)
                    )
                );
                i += count + 1;
            }
            has_input = true;
        } else if (key == "--functions") {
            if (values.empty())
                throw std::runtime_error("--functions requires at least one module name.");
            cmd.argument_functions(values);
        } else if (key == "--project") {
            if (values.size() != 1 || has_project)
                throw std::runtime_error("Specify exactly one --project file.");
            cmd.argument_add("project", {values.front()});
            has_project = true;
        } else if (key == "--load") {
            if (values.size() != 1 || has_load)
                throw std::runtime_error("Specify exactly one --load file.");
            cmd.argument_load(values.front());
            has_load = true;
        } else if (key == "--save") {
            if (values.size() != 1 || has_save)
                throw std::runtime_error("Specify exactly one --save file.");
            save_file = values.front();
            cmd.argument_save(save_file);
            has_save = true;
        } else if (key == "--record-graph") {
            if (!values.empty())
                throw std::runtime_error(key + " does not take arguments.");
            record_graph = true;
        } else if (key == "--generate") {
            if (values.size() != 2 || has_generate)
                throw std::runtime_error("Specify one export format and one output file with --generate.");
            cmd.argument_generate(values[0], values[1]);
            has_generate = true;
        } else if (key == "-r" || key == "--request") {
            if (values.size() != 1 || has_request)
                throw std::runtime_error("Specify exactly one request.");
            cmd.argument_request(values.front());
            request = values.front();
            has_request = true;
        } else if (key == "-t" || key == "--tags") {
            if (values.empty())
                throw std::runtime_error(key + " requires tags.");
            cmd.argument_tags(values);
            has_tags = true;
        } else if (key == "--print" || key == "--value" || key == "--exists") {
            if (!values.empty())
                throw std::runtime_error(key + " does not take arguments.");
            if (key == "--print")
                print = true;
            else if (key == "--value")
                value = true;
            else
                exists = true;
        } else if (key == "--type") {
            if (values.size() != 1)
                throw std::runtime_error("--type requires one scalar type.");
            type = values.front();
        } else {
            throw std::runtime_error("Unknown DIP option: " + key);
        }
    }
    if (!has_input && !has_project && !has_load)
        throw std::runtime_error("Specify a DIP input with --input, --project, or --load.");
    if (record_graph && has_load)
        throw std::runtime_error("--record-graph requires DIPL input, not --load.");
    if (print && value)
        throw std::runtime_error("Use either --print or --value.");
    if (!type.empty() && !value)
        throw std::runtime_error("--type requires --value.");
    if (value && !has_request)
        throw std::runtime_error("--value requires --request.");
    if (exists) {
        if (!has_request)
            throw std::runtime_error("--exists requires --request.");
        if (print || value || has_tags || has_save || has_generate || argpar.hasKeyword("--type"))
            throw std::runtime_error(
                "--exists cannot be combined with --print, --value, --type, --tags, --save, or --generate."
            );
        const auto path = existence_request(request);
        const auto env = cmd.evaluate(record_graph);
        try {
            dip::Inspector(env).capabilities(path);
            return 0;
        } catch (const std::out_of_range&) {
            // Only native inspection's missing-path result is a negative check.
            // Input, evaluation, and link-resolution errors still propagate.
            return 1;
        }
    }
    if (print)
        cmd.argument_print();
    if (value)
        cmd.argument_value(type);
    cmd.argument_record_dependency_graph(record_graph);
    const auto saved_path =
        has_save ? std::filesystem::absolute(save_file).lexically_normal() : std::filesystem::path{};
    const auto output = cmd.execute();
    std::cout << output;
    if (has_save)
        std::cerr << "Saved DIPH5: " << saved_path.string() << '\n';
    return 0;
}
