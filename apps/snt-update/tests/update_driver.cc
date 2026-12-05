// Offline transport for the production updater. This executable is never installed.
#include "../update.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <snt/core/path.h>
#include <stdexcept>
#include <string>

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << CODE_VERSION << '\n';
        return 0;
    }
    try {
        std::ifstream config_file("config.json", std::ios::binary);
        const auto config = nlohmann::json::parse(config_file);
        return snt::cli::update::command(
            argc,
            argv,
            snt::core::path_from_utf8(config.at("executable").get<std::string>()),
            [](const std::string& url) {
                std::ofstream("requests.txt", std::ios::app) << url << '\n';
                std::ifstream stream(
                    url.find("api.github.com/") != std::string::npos ? "release.json" : "installer", std::ios::binary
                );
                if (!stream)
                    throw std::runtime_error("Fixture download failed");
                return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
            }
        );
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
