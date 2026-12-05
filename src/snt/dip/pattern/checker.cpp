#include <algorithm>
#include <fstream>
#include <snt/core/path.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <utility>

namespace snt::dip::pattern {
    Checker::Checker(std::filesystem::path input, std::filesystem::path pattern)
        : input_(std::move(input)), pattern_(std::move(pattern)) {}
    void Checker::argument_max_differences(std::size_t count) {
        if (!count)
            throw std::invalid_argument("max_differences must be positive");
        max_differences_ = count;
    }
    void Checker::argument_options(Options limits) {
        Extractor validate(input_);
        validate.argument_options(limits);
        limits_ = limits;
        limits_given_ = true;
    }
    void Checker::argument_reader(std::shared_ptr<const Reader> reader) {
        Extractor validate(input_);
        for (const auto& existing : readers_)
            validate.argument_reader(existing);
        validate.argument_reader(reader);
        readers_.push_back(std::move(reader));
    }
    CheckResult Checker::execute() const {
        std::ifstream input(pattern_, std::ios::binary);
        if (!input)
            throw std::invalid_argument("Cannot open pattern: " + core::path_to_utf8(pattern_));
        std::string source;
        char buffer[8192];
        while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
            const auto size = static_cast<std::size_t>(input.gcount());
            if (size > limits_.max_bytes - source.size())
                throw std::invalid_argument("Pattern source exceeds max_bytes");
            source.append(buffer, size);
        }
        if (!input.eof())
            throw std::runtime_error("Cannot read pattern source");
        const auto expected = Pattern::from_dipl(source);
        auto options = expected.options;
        if (limits_given_) {
            options.max_dataset_values = (std::min)(options.max_dataset_values, limits_.max_dataset_values);
            options.max_attribute_values = (std::min)(options.max_attribute_values, limits_.max_attribute_values);
            options.max_objects = limits_.max_objects;
            options.max_depth = limits_.max_depth;
            options.max_bytes = limits_.max_bytes;
        }
        Extractor actual(input_);
        for (const auto& reader : readers_)
            actual.argument_reader(reader);
        actual.argument_format(expected.format);
        actual.argument_options(options);
        return compare(expected, actual.execute(), max_differences_);
    }
} // namespace snt::dip::pattern
