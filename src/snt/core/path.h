#ifndef SNT_CORE_PATH_H
#define SNT_CORE_PATH_H

#include <filesystem>
#include <string>

namespace snt::core {

    // Store filesystem paths as UTF-8 text at text boundaries. On Windows,
    // path::string() converts through the active ANSI code page and throws for
    // names that cannot be represented in that code page.
    inline std::string path_to_utf8(const std::filesystem::path& path) {
        return path.u8string();
    }

    inline std::string generic_path_to_utf8(const std::filesystem::path& path) {
        return path.generic_u8string();
    }

    // Path text from DIPL, JSON, HDF5 attributes, and the C ABI is UTF-8.
    // Avoid the implicit narrow-path constructor on Windows because it applies
    // the active ANSI code page instead.
    inline std::filesystem::path path_from_utf8(const std::string& path) {
        return std::filesystem::u8path(path);
    }

} // namespace snt::core

#endif
