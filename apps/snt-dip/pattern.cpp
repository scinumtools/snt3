#include "../snt/help.h"
#include "../snt/main.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <snt/core/path.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

int module_dip_pattern(int argc, char* argv[]) {
    namespace pattern = snt::dip::pattern;
    using snt::core::path_from_utf8;
    bool help = argc == 1;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--help" || std::string(argv[i]) == "-h")
            help = true;
    if (help) {
        snt::cli::HelpPage page;
        page.module = "Dimensional Input Parameters (DIP)";
        page.command = "pattern";
        page.usage = "snt dip pattern extract INPUT [--format auto|hdf5|netcdf4] [--output FILE]\n"
                     "snt dip pattern check INPUT --pattern FILE [--json] [--max-differences N]\n"
                     "snt dip pattern formats";
        page.description = "Extract a scientific file's logical structure as a DIPL data pattern.";
        page.commands = "extract  Extract a DIPL pattern from an existing file.\ncheck    Validate a file against a "
                        "saved DIPL data pattern.\nformats  List available readers.";
        page.options =
            R"(--format FORMAT           Select a reader; auto detects HDF5 or NetCDF-4. netcdf is an alias for netcdf4.
--output FILE             Write a new UTF-8 DIPL file; otherwise use stdout.
--include-values          Include primitive, compound and fixed-array dataset values.
--no-attributes           Omit native attributes.
--no-attribute-values     Retain attribute types/shapes while omitting their values.
--no-dimensions           Omit NetCDF named dimensions and axis links.
--unlimited-dimensions    Include NetCDF unlimited-dimension flags.
--max-values N            Maximum values per dataset (default: 100000).
--max-attribute-values N  Maximum values per attribute (default: 100000).
--max-objects N           Maximum objects/attributes (default: 100000).
--max-depth N             Maximum nested groups (default: 64; ceiling: 256).
--max-bytes N             Extraction memory budget in bytes (default: 16777216).
--pattern FILE            Saved DIPL pattern for check.
--json                    Print check results as JSON.
--max-differences N       Maximum reported check differences (default: 200).
-h, --help                Show this help.)";
        page.examples = "snt dip pattern extract results.h5 --output results.dip\n"
                        "snt dip pattern extract observations.nc --format netcdf --include-values";
        page.notes =
            "Uses the existing HDF5 library for both readers. Classic NetCDF is unsupported.\n"
            "Compound and fixed-array payloads use profile 3; numeric variable-length payloads are metadata-only.\n"
            "The output follows H5Jive's DIPL data-pattern profile, including __attrs and __dims.";
        std::cout << snt::cli::render_help(page);
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "formats") {
        for (const auto& format : pattern::Extractor({}).formats())
            std::cout << format << '\n';
        return 0;
    }
    const bool checking = argc > 1 && std::string(argv[1]) == "check";
    if (argc < 3 || (!checking && std::string(argv[1]) != "extract"))
        throw std::invalid_argument("Use 'snt dip pattern extract INPUT' or 'snt dip pattern formats'.");
    std::string input, output, format = "auto", pattern_file;
    bool json = false, limits_given = false;
    std::size_t max_differences = 200;
    pattern::Options options;
    const auto size = [](const std::string& text) {
        if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
            throw std::invalid_argument("Pattern limits require a positive integer");
        const auto value = std::stoull(text);
        if (!value || value > (std::numeric_limits<std::size_t>::max)())
            throw std::invalid_argument("Pattern limit exceeds this platform's size range");
        return static_cast<std::size_t>(value);
    };
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (checking &&
            (arg == "--include-values" || arg == "--no-attributes" || arg == "--no-attribute-values" ||
             arg == "--no-dimensions" || arg == "--unlimited-dimensions" || arg == "--format" || arg == "--output"))
            throw std::invalid_argument("Check uses matching categories from its pattern; invalid option: " + arg);
        if (!checking && (arg == "--pattern" || arg == "--json" || arg == "--max-differences"))
            throw std::invalid_argument(arg + " requires check");
        if (arg == "--json") {
            json = true;
            continue;
        }
        if (arg == "--pattern" || arg == "--max-differences") {
            if (++i == argc)
                throw std::invalid_argument(arg + " requires a value");
            if (arg == "--pattern")
                pattern_file = argv[i];
            else
                max_differences = size(argv[i]);
            continue;
        }
        if (arg == "--include-values")
            options.include_dataset_values = true;
        else if (arg == "--no-attributes")
            options.include_attributes = false;
        else if (arg == "--no-attribute-values")
            options.include_attribute_values = false;
        else if (arg == "--no-dimensions")
            options.include_dimensions = false;
        else if (arg == "--unlimited-dimensions")
            options.include_unlimited_dimensions = true;
        else if (
            arg == "--format" || arg == "--output" || arg == "--max-values" || arg == "--max-attribute-values" ||
            arg == "--max-objects" || arg == "--max-depth" || arg == "--max-bytes"
        ) {
            if (++i == argc)
                throw std::invalid_argument(arg + " requires a value");
            const std::string value = argv[i];
            if (arg.rfind("--max-", 0) == 0)
                limits_given = true;
            if (arg == "--format")
                format = value;
            else if (arg == "--output")
                output = value;
            else if (arg == "--max-values")
                options.max_dataset_values = size(value);
            else if (arg == "--max-attribute-values")
                options.max_attribute_values = size(value);
            else if (arg == "--max-objects")
                options.max_objects = size(value);
            else if (arg == "--max-depth")
                options.max_depth = size(value);
            else
                options.max_bytes = size(value);
        } else if (arg.empty() || arg.front() == '-')
            throw std::invalid_argument("Unknown pattern option: " + arg);
        else if (input.empty())
            input = arg;
        else
            throw std::invalid_argument("Specify one pattern input file");
    }
    if (input.empty())
        throw std::invalid_argument("Specify one pattern input file");
    if (checking) {
        if (pattern_file.empty())
            throw std::invalid_argument("check requires --pattern FILE");
        pattern::Checker command(path_from_utf8(input), path_from_utf8(pattern_file));
        command.argument_max_differences(max_differences);
        if (limits_given)
            command.argument_options(options);
        const auto result = command.execute();
        if (json)
            std::cout << result.to_json() << '\n';
        else if (result.matches())
            std::cout << "File matches the pattern.\n";
        else {
            for (const auto& difference : result.differences)
                std::cout << difference.path << ": " << difference.message << '\n';
            if (result.truncated)
                std::cout << "Further differences were omitted.\n";
        }
        return result.matches() ? 0 : 1;
    }
    pattern::Extractor command(path_from_utf8(input));
    command.argument_format(format);
    command.argument_options(options);
    const auto result = command.execute().to_dipl();
    if (output.empty()) {
#ifdef _WIN32
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        std::cout << result;
    } else {
        const auto path = path_from_utf8(output);
        if (std::filesystem::exists(path) || std::filesystem::is_symlink(path))
            throw std::invalid_argument("Pattern output already exists: " + output);
        std::ofstream file(path, std::ios::binary);
        file << result;
        file.close();
        if (!file)
            throw std::runtime_error("Cannot write pattern output: " + output);
    }
    return 0;
}
