#ifndef SNT_DIP_DATA_PATTERN_H
#define SNT_DIP_DATA_PATTERN_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace snt::dip::pattern {
    /** Bounded extraction of a file's logical structure and optional payloads. */
    struct Options {
        bool include_dataset_values = false; ///< Primitive, compound and fixed-array datasets; numeric vlen raises.
        bool include_attributes = true;
        bool include_attribute_values = true; ///< Primitive and compound attributes; numeric vlen stays metadata-only.
        bool include_dimensions = true;
        bool include_unlimited_dimensions = false;
        std::size_t max_dataset_values = 100000;
        std::size_t max_attribute_values = 100000;
        std::size_t max_objects = 100000;
        std::size_t max_depth = 64;
        std::size_t max_bytes = 16 * 1024 * 1024;
    };

    using Value = std::variant<bool, std::int64_t, std::uint64_t, float, double, std::string>;

    /**
     * Recursively typed payload used by compound records and fixed-array
     * datatypes. A scalar holds one primitive Value. A sequence holds either
     * compound members (in layout order) or fixed-array elements (row-major),
     * depending on the field's Datatype layout.
     */
    struct ComplexValue {
        using Sequence = std::vector<ComplexValue>;
        std::variant<Value, Sequence> data;
        ComplexValue() = default;
        ComplexValue(Value value) : data(std::move(value)) {}
        ComplexValue(Sequence value) : data(std::move(value)) {}
        bool operator==(const ComplexValue& other) const { return data == other.data; }
        bool operator!=(const ComplexValue& other) const { return !(*this == other); }
    };

    /** Logical type metadata; byte order, padding and record offsets are excluded. */
    struct Datatype {
        std::string kind; ///< Primitive dtype, compound, vlen, or array.
        std::string name; ///< Native field name when this type is a compound member.
        std::vector<Datatype> members;
        std::shared_ptr<Datatype> element; ///< Element type for vlen/array.
        std::vector<std::uint64_t> shape;  ///< Fixed array type extents, independent of dataset shape.
    };

    /** Version-1 matching controls, shared with H5Jive. */
    struct Flags {
        bool optional = false;
        bool required = false;
        bool allow_extra = false;
        bool ignore_value = false;
        bool ignore_attributes = false;
        bool ignore_dimensions = false;
    };

    /** Typed values shared by readers. An absent payload preserves type and shape. */
    struct Field {
        std::string name;
        std::string dtype;
        std::vector<std::uint64_t> shape; ///< Empty means scalar; zero extents are retained.
        std::optional<std::vector<Value>> values;
        std::optional<std::vector<ComplexValue>> complex_values; ///< Payload for a compound/array layout.
        Flags flags;
        std::optional<Datatype> layout; ///< Compound, vlen and fixed-array type metadata.
    };

    struct Dataset : Field {
        std::vector<Field> attributes;
        std::vector<std::vector<std::string>> dimensions; ///< Absolute logical paths through __dims.
    };

    struct Dimension {
        std::string name;
        std::uint64_t size = 0;
        bool unlimited = false;
    };

    struct Group {
        std::string name;
        std::vector<Field> attributes;
        std::vector<Dimension> dimensions;
        std::vector<Group> groups;
        std::vector<Dataset> datasets;
        Flags flags;
    };

    /** A format-neutral logical description, serialized with the DIPL pattern profile. */
    struct Pattern {
        std::string format;
        std::filesystem::path source;
        Options options;
        Group root;
        std::string to_dipl() const;
        /** Parse profiles 1, 2 and 3 with native DIPL declarations and literal nodes. */
        static Pattern from_dipl(const std::string& source);
    };

    struct Difference {
        std::string path;
        std::string category;
        std::string message;
    };
    struct CheckResult {
        std::vector<Difference> differences;
        bool truncated = false;
        bool matches() const { return differences.empty() && !truncated; }
        std::string to_json() const;
    };

    /** Compare logical models; provenance is excluded and floating values are exact. */
    CheckResult compare(const Pattern& expected, const Pattern& actual, std::size_t max_differences = 200);

    /** Implement another scientific file reader without changing the DIPL language. */
    class Reader {
      public:
        virtual ~Reader() = default;
        virtual std::string format() const = 0;
        virtual bool accepts(const std::filesystem::path& input) const = 0;
        virtual Pattern extract(const std::filesystem::path& input, const Options& options) const = 0;
    };

    /** Configure an extraction; execute() opens the input and returns an owned result. */
    class Extractor {
      public:
        explicit Extractor(std::filesystem::path input);
        void argument_format(std::string format);
        void argument_options(Options options);
        /** Add a reader to this command only; there is no mutable global registry. */
        void argument_reader(std::shared_ptr<const Reader> reader);
        std::vector<std::string> formats() const;
        Pattern execute() const;

      private:
        std::filesystem::path input_;
        std::string format_ = "auto";
        Options options_;
        std::vector<std::shared_ptr<const Reader>> readers_;
    };

    /** Validate one scientific file against a saved DIPL data pattern. */
    class Checker {
      public:
        Checker(std::filesystem::path input, std::filesystem::path pattern);
        void argument_max_differences(std::size_t count);
        /** Resource limits only; matching categories come from the pattern header. */
        void argument_options(Options limits);
        void argument_reader(std::shared_ptr<const Reader> reader);
        CheckResult execute() const;

      private:
        std::filesystem::path input_, pattern_;
        Options limits_;
        bool limits_given_ = false;
        std::size_t max_differences_ = 200;
        std::vector<std::shared_ptr<const Reader>> readers_;
    };
} // namespace snt::dip::pattern

#endif
