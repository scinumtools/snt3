#include "../helpers.h"
#include "../input/artifact_input.h"

#include <snt/dip/artifact.h>
#include <snt/dip/dip.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip {

    Environment open_artifact(
        const std::filesystem::path& path, bool record_dependency_graph, bool retain_block_inputs
    ) {
        switch (detect_artifact(path)) {
        case ArtifactKind::Project:
        case ArtifactKind::DIPL: {
            DIP parser;
            detail::register_parse_input(parser, path);
            return parser.parse(record_dependency_graph, retain_block_inputs);
        }
        case ArtifactKind::DIPH5: {
            Environment env;
            env.load(path);
            return env;
        }
        case ArtifactKind::TableText:
            throw std::invalid_argument("A .dipt file requires a DIPL table declaration; it cannot be loaded alone.");
        case ArtifactKind::Unknown:
            throw std::invalid_argument("Unknown DIP artifact: " + path_to_utf8(path));
        }
        throw std::invalid_argument("Unknown DIP artifact.");
    }

    void reload_artifact(
        Environment& current, const std::filesystem::path& path, bool record_dependency_graph, bool retain_block_inputs
    ) {
        Environment fresh = open_artifact(path, record_dependency_graph, retain_block_inputs);
        current = std::move(fresh);
    }

    Environment DIP::load(
        const std::filesystem::path& path,
        bool record_dependency_graph,
        bool retain_block_inputs,
        const std::vector<std::string>& functions
    ) {
        if (!functions.empty()) {
            if (detect_artifact(path) == ArtifactKind::DIPH5)
                throw std::invalid_argument(
                    "Function modules apply to DIPL inputs; DIPH5 snapshots do not evaluate functions."
                );
            DIP parser;
            for (const auto& module : functions)
                parser.load_functions(module);
            detail::register_parse_input(parser, path);
            return parser.parse(record_dependency_graph, retain_block_inputs);
        }
        return open_artifact(path, record_dependency_graph, retain_block_inputs);
    }

} // namespace snt::dip
