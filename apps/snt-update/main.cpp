#include "../snt/main.h"

#include "../snt/help.h"
#include "update.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <curl/curl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <regex>
#include <snt/core/path.h>
#include <snt/core/process.h>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace snt::cli::update {
    namespace {
        namespace fs = std::filesystem;
        using snt::core::path_from_utf8;
        using snt::core::path_to_utf8;
        constexpr const char* release_url = "https://api.github.com/repos/scinumtools/snt3/releases/latest";
        constexpr std::size_t download_limit = 1024 * 1024;

        std::array<unsigned long long, 3> version(const std::string& tag) {
            std::smatch match;
            if (!std::regex_match(tag, match, std::regex("v([0-9]{1,9})\\.([0-9]{1,9})\\.([0-9]{1,9})")))
                throw std::runtime_error("Invalid release tag: " + tag);
            return {std::stoull(match[1]), std::stoull(match[2]), std::stoull(match[3])};
        }

        std::string read(const fs::path& file) {
            std::ifstream stream(file, std::ios::binary);
            if (!stream)
                throw std::runtime_error("Cannot read " + path_to_utf8(file));
            return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        }

        fs::path managed_prefix(const fs::path& executable) {
            const auto directory = executable.parent_path();
            const auto tag = path_to_utf8(directory.filename());
            version(tag);
#ifdef _WIN32
            const auto prefix = directory.parent_path().parent_path();
            const auto shim = prefix / "bin" / "snt.cmd";
            if (executable.filename() == "snt.exe" && directory.parent_path().filename() == "versions" &&
                fs::is_regular_file(shim)) {
                auto content = read(shim);
                content.erase(std::remove(content.begin(), content.end(), '\r'), content.end());
                const auto expected = "@REM Managed by scinumtools3 install-cli.ps1\n@echo off\n"
                                      "\"%~dp0..\\versions\\" +
                                      tag + "\\snt.exe\" %*\n";
                if (content == expected)
                    return prefix;
            }
#else
            const auto root = directory.parent_path();
            const auto prefix = root.parent_path().parent_path();
            const auto link = prefix / "bin" / "snt";
            if (executable.filename() == "snt" && root.filename() == "snt" && root.parent_path().filename() == "opt" &&
                fs::is_symlink(link) && fs::equivalent(link, executable))
                return prefix;
#endif
            throw std::runtime_error(
                "This snt installation is not managed by the CLI installer. "
                "Update it with its package manager or rebuild it from source."
            );
        }

        fs::path current_executable() {
#ifdef _WIN32
            std::vector<wchar_t> buffer(32768);
            const auto size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (!size || size >= buffer.size())
                throw std::runtime_error("Cannot locate the running snt executable");
            return fs::canonical(fs::path(std::wstring(buffer.data(), size)));
#elif defined(__APPLE__)
            std::uint32_t size = 0;
            _NSGetExecutablePath(nullptr, &size);
            std::vector<char> buffer(size);
            if (_NSGetExecutablePath(buffer.data(), &size) != 0)
                throw std::runtime_error("Cannot locate the running snt executable");
            return fs::canonical(path_from_utf8(buffer.data()));
#elif defined(__linux__)
            return fs::canonical("/proc/self/exe");
#else
            throw std::runtime_error("Self-update is not supported on this platform");
#endif
        }

        std::size_t receive(char* data, std::size_t width, std::size_t count, void* context) noexcept {
            if (width && count > (std::numeric_limits<std::size_t>::max)() / width)
                return 0;
            const auto size = width * count;
            auto& body = *static_cast<std::string*>(context);
            if (size > download_limit - body.size())
                return 0;
            try {
                body.append(data, size);
                return size;
            } catch (...) {
                return 0;
            }
        }

        std::string https_get(const std::string& url) {
            std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
            if (!curl)
                throw std::runtime_error("Cannot initialize HTTPS");
            std::string body;
            char error[CURL_ERROR_SIZE] = {};
            curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, "snt/" CODE_VERSION);
            curl_easy_setopt(curl.get(), CURLOPT_ERRORBUFFER, error);
            curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, receive);
            curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &body);
            curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 15L);
            curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 60L);
            curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl.get(), CURLOPT_MAXREDIRS, 3L);
            curl_easy_setopt(curl.get(), CURLOPT_FAILONERROR, 1L);
#if LIBCURL_VERSION_NUM >= 0x075500
            const auto protocols = curl_easy_setopt(curl.get(), CURLOPT_PROTOCOLS_STR, "https");
            const auto redirects = curl_easy_setopt(curl.get(), CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
            const auto protocols = curl_easy_setopt(curl.get(), CURLOPT_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
            const auto redirects =
                curl_easy_setopt(curl.get(), CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
#endif
            if (protocols != CURLE_OK || redirects != CURLE_OK)
                throw std::runtime_error("Cannot restrict update downloads to HTTPS");
            const auto status = curl_easy_perform(curl.get());
            if (status != CURLE_OK)
                throw std::runtime_error(
                    "Could not download " + url + ": " + (error[0] ? error : curl_easy_strerror(status))
                );
            return body;
        }

        // A single updater owns this directory. Keep downloads inside the user's
        // installation, and never remove any installed release during an update.
        struct Stage {
            fs::path path;
            explicit Stage(const fs::path& prefix) : path(prefix / ".snt-update") {
                if (!fs::create_directory(path))
                    throw std::runtime_error(
                        "Another update may be running. If it was interrupted, remove " + path_to_utf8(path) +
                        " and retry."
                    );
            }
            ~Stage() {
                std::error_code ignored;
                fs::remove_all(path, ignored);
            }
            Stage(const Stage&) = delete;
            Stage& operator=(const Stage&) = delete;
        };

#ifdef _WIN32
        // CreateProcessW requires a command line, using the Windows CRT quoting
        // rules even for arguments containing quotes or trailing backslashes.
        std::wstring quote(const std::wstring& argument) {
            std::wstring output = L"\"";
            std::size_t slashes = 0;
            for (const auto c : argument) {
                if (c == L'\\') {
                    ++slashes;
                    continue;
                }
                output.append(c == L'\"' ? 2 * slashes + 1 : slashes, L'\\');
                slashes = 0;
                output += c;
            }
            output.append(2 * slashes, L'\\');
            return output + L'\"';
        }
#endif

        int install(const fs::path& script, const fs::path& prefix, const std::string& tag) {
#ifdef _WIN32
            wchar_t system[MAX_PATH];
            const auto size = GetSystemDirectoryW(system, MAX_PATH);
            if (!size || size >= MAX_PATH)
                throw std::runtime_error("Cannot locate Windows PowerShell");
            const auto powershell = fs::path(system) / "WindowsPowerShell" / "v1.0" / "powershell.exe";
            std::wstring command;
            for (const auto& arg : std::vector<std::wstring>{
                     powershell.native(),
                     L"-NoProfile",
                     L"-NonInteractive",
                     L"-ExecutionPolicy",
                     L"Bypass",
                     L"-File",
                     script.native(),
                     L"-Version",
                     path_from_utf8(tag).native(),
                     L"-Prefix",
                     prefix.native()
                 })
                command += quote(arg) + L' ';
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION child{};
            if (!CreateProcessW(
                    powershell.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child
                ))
                throw std::runtime_error("Cannot start Windows PowerShell: " + std::to_string(GetLastError()));
            CloseHandle(child.hThread);
            const auto waited = WaitForSingleObject(child.hProcess, INFINITE);
            DWORD status = 1;
            const auto got_status = GetExitCodeProcess(child.hProcess, &status);
            CloseHandle(child.hProcess);
            if (waited != WAIT_OBJECT_0 || !got_status)
                throw std::runtime_error("Cannot wait for the installer");
            return status == 0 ? 0 : 1;
#else
            return snt::core::process(
                       {"/bin/sh", path_to_utf8(script), "--version", tag, "--prefix", path_to_utf8(prefix)}, false
            )
                .status;
#endif
        }
    } // namespace

    int command(int argc, char* argv[], const fs::path& executable, const Fetch& fetch) {
        try {
            bool check = false, help = false;
            for (int i = 1; i < argc; ++i) {
                const std::string arg = argv[i];
                if (arg == "--check")
                    check = true;
                else if (arg == "--help" || arg == "-h")
                    help = true;
                else
                    throw std::runtime_error("Unknown update argument: " + arg);
            }
            if (help) {
                HelpPage page;
                page.command = "update";
                page.usage = "snt update [--check]";
                page.description = "Check for the latest stable release and update an installer-managed CLI.";
                page.options =
                    "--check     Show the available version without installing.\n-h, --help  Show this help.";
                page.examples = "snt update\nsnt update --check";
                page.notes = "Uses the latest release's installer in the existing installation prefix.\n"
                             "For package-manager and source installations, use their normal update procedure.";
                std::cout << render_help(page);
                return 0;
            }
            fs::path prefix;
            if (!check) {
                try {
                    prefix = managed_prefix(fs::canonical(executable));
                } catch (const std::exception&) {
                    throw std::runtime_error(
                        "This snt installation is not managed by the CLI installer. "
                        "Update it with its package manager or rebuild it from source. "
                        "Use 'snt update --check' to check releases."
                    );
                }
            }
            const auto release = nlohmann::json::parse(fetch(release_url));
            const auto tag = release.at("tag_name").get<std::string>();
            const auto latest = version(tag);
            if (release.value("draft", false) || release.value("prerelease", false))
                throw std::runtime_error("The latest release is not a published stable release");
            std::cout << "Installed: v" CODE_VERSION "\nLatest:    " << tag << '\n';
            if (latest <= version("v" CODE_VERSION)) {
                std::cout << "snt is up to date.\n";
                return 0;
            }
            if (check) {
                std::cout << "An update is available.\n";
                return 0;
            }
            Stage stage(prefix);
#ifdef _WIN32
            const std::string name = "install-cli.ps1";
#else
            const std::string name = "install-cli.sh";
#endif
            // This path and the --version/--prefix (-Version/-Prefix) interface
            // are the bootstrap contract. Installer internals may change freely.
            auto body =
                fetch("https://raw.githubusercontent.com/scinumtools/snt3/" + tag + "/packaging/installers/" + name);
            if (body.empty() || body.size() > download_limit)
                throw std::runtime_error("The release installer is empty or too large");
            const auto script = stage.path / name;
            {
                std::ofstream stream(script, std::ios::binary | std::ios::trunc);
#ifdef _WIN32
                if (body.compare(0, 3, "\xef\xbb\xbf") != 0)
                    stream << "\xef\xbb\xbf"; // Windows PowerShell 5.1 UTF-8 source encoding.
#endif
                stream << body;
                stream.close();
                if (!stream)
                    throw std::runtime_error("Cannot save the release installer");
            }
            std::cout << "Updating to " << tag << "...\n" << std::flush;
            if (install(script, prefix, tag) != 0)
                throw std::runtime_error(
                    "The release installer failed. Retry 'snt update' after fixing the reported error."
                );
            std::cout << "Updated snt to " << tag << ".\n";
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "snt update: " << error.what() << '\n';
            return 2;
        }
    }
} // namespace snt::cli::update

int module_update(int argc, char* argv[]) {
    try {
        return snt::cli::update::command(
            argc, argv, snt::cli::update::current_executable(), snt::cli::update::https_get
        );
    } catch (const std::exception& error) {
        std::cerr << "snt update: " << error.what() << '\n';
        return 2;
    }
}
