#include "artifact_input.h"
#include "../helpers.h"

#include <snt/dip/artifact.h>
#include <snt/dip/dip.h>
#include <stdexcept>

namespace snt::dip {

    ArtifactKind detect_artifact(const std::filesystem::path& path) {
        if (path.filename() == "DIPfile")
            return ArtifactKind::Project;
        const auto extension = path_to_utf8(path.extension());
        if (extension == ".dip" || extension == ".dipl")
            return ArtifactKind::DIPL;
        if (extension == ".dipt")
            return ArtifactKind::TableText;
        if (extension == ".diph5")
            return ArtifactKind::DIPH5;
        return ArtifactKind::Unknown;
    }

    void detail::register_parse_input(DIP& parser, const std::filesystem::path& path) {
        switch (detect_artifact(path)) {
        case ArtifactKind::Project:
            parser.add_project(path);
            return;
        case ArtifactKind::DIPL:
            parser.add_file(path);
            return;
        case ArtifactKind::TableText:
            throw std::invalid_argument("A .dipt file requires a DIPL table declaration; it cannot be loaded alone.");
        case ArtifactKind::DIPH5:
            throw std::invalid_argument("A .diph5 snapshot cannot be registered as parser input.");
        case ArtifactKind::Unknown:
            throw std::invalid_argument("Unknown DIP artifact: " + path_to_utf8(path));
        }
        throw std::invalid_argument("Unknown DIP artifact.");
    }

} // namespace snt::dip
