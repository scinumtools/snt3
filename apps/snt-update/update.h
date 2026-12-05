#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace snt::cli::update {
    // Keep transport and executable discovery separate so offline tests exercise
    // the same installation checks and installer invocation as the real CLI.
    using Fetch = std::function<std::string(const std::string&)>;
    int command(int argc, char* argv[], const std::filesystem::path& executable, const Fetch& fetch);
} // namespace snt::cli::update
