#include <cmath>
#include <cstddef>
#include <cstring>
#include <iomanip>
#include <map>
#include <snt/dip/pattern/pattern.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip::pattern {
    namespace {
        std::string quote(const std::string& value) {
            std::ostringstream out;
            out << '"';
            for (const unsigned char c : value) {
                if (c == '"' || c == '\\')
                    out << '\\' << c;
                else if (c < 32)
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << unsigned(c) << std::dec;
                else
                    out << c;
            }
            return out.str() + '"';
        }
        std::string path(const std::string& parent, const std::string& name) {
            return parent.empty() ? name : parent + '.' + name;
        }
        template <class T> std::map<std::string, const T*> named(const std::vector<T>& values) {
            std::map<std::string, const T*> result;
            for (const auto& value : values)
                if (!result.emplace(value.name, &value).second)
                    throw std::invalid_argument("Duplicate pattern name: " + value.name);
            return result;
        }
        template <class T> bool floating(T left, T right) {
            return (std::isnan(left) && std::isnan(right)) || std::memcmp(&left, &right, sizeof(T)) == 0;
        }
        bool equal(const Value& left, const Value& right) {
            if (left.index() != right.index())
                return false;
            if (const auto value = std::get_if<float>(&left))
                return floating(*value, std::get<float>(right));
            if (const auto value = std::get_if<double>(&left))
                return floating(*value, std::get<double>(right));
            return left == right;
        }
        bool equal(
            const ComplexValue& left,
            const Datatype& left_type,
            const ComplexValue& right,
            const Datatype& right_type,
            std::size_t depth = 0
        ) {
            if (depth > 64)
                throw std::invalid_argument("Pattern payload comparison nesting exceeds 64 levels");
            if (left.data.index() != right.data.index())
                return false;
            if (const auto value = std::get_if<Value>(&left.data))
                return equal(*value, std::get<Value>(right.data));
            if (left_type.kind != right_type.kind)
                return false;
            const auto& before = std::get<ComplexValue::Sequence>(left.data);
            const auto& after = std::get<ComplexValue::Sequence>(right.data);
            if (before.size() != after.size())
                return false;
            if (left_type.kind == "compound") {
                if (before.size() != left_type.members.size() || after.size() != right_type.members.size())
                    throw std::invalid_argument("Compound payload member count differs from its layout");
                const auto members = named(right_type.members);
                for (std::size_t i = 0; i < before.size(); ++i) {
                    const auto found = members.find(left_type.members[i].name);
                    if (found == members.end())
                        return false;
                    const auto index = static_cast<std::size_t>(found->second - right_type.members.data());
                    if (!equal(before[i], left_type.members[i], after[index], *found->second, depth + 1))
                        return false;
                }
                return true;
            }
            if (left_type.kind != "array" || !left_type.element || !right_type.element ||
                left_type.shape != right_type.shape)
                return false;
            for (std::size_t i = 0; i < before.size(); ++i)
                if (!equal(before[i], *left_type.element, after[i], *right_type.element, depth + 1))
                    return false;
            return true;
        }
        struct Comparison {
            const Options& options;
            std::size_t limit;
            CheckResult result;
            void difference(const std::string& path, const std::string& category, const std::string& message) {
                if (result.differences.size() < limit)
                    result.differences.push_back({path.empty() ? "/" : path, category, message});
                else
                    result.truncated = true;
            }
            void datatype(
                const Datatype& expected, const Datatype& actual, const std::string& location, std::size_t depth = 0
            ) {
                if (depth > 64)
                    throw std::invalid_argument("Pattern datatype comparison nesting exceeds 64 levels");
                if (expected.kind != actual.kind) {
                    difference(
                        location,
                        "datatype",
                        "member/element datatype differs: pattern has " + expected.kind + ", file has " + actual.kind
                    );
                    return;
                }
                if (expected.shape != actual.shape)
                    difference(location, "datatype", "fixed-array datatype shape differs from the pattern");
                if (static_cast<bool>(expected.element) != static_cast<bool>(actual.element))
                    difference(location, "datatype", "array element type is missing");
                else if (expected.element)
                    datatype(*expected.element, *actual.element, path(location, "__element"), depth + 1);
                const auto before = named(expected.members), after = named(actual.members);
                for (const auto& member : before) {
                    const auto found = after.find(member.first);
                    const auto key = path(path(location, "__members"), member.first);
                    if (found == after.end())
                        difference(key, "datatype", "compound member is missing from the file");
                    else
                        datatype(*member.second, *found->second, key, depth + 1);
                }
                for (const auto& member : after)
                    if (!before.count(member.first))
                        difference(
                            path(path(location, "__members"), member.first),
                            "datatype",
                            "extra compound member is not in the pattern"
                        );
            }
            void field(const Field& expected, const Field& actual, const std::string& location, bool values_enabled) {
                if (expected.dtype != actual.dtype)
                    difference(
                        location,
                        "datatype",
                        "datatype differs: pattern has " + expected.dtype + ", file has " + actual.dtype
                    );
                if (expected.layout && actual.layout)
                    datatype(*expected.layout, *actual.layout, location);
                else if (static_cast<bool>(expected.layout) != static_cast<bool>(actual.layout))
                    difference(location, "datatype", "compound/array datatype layout differs from the pattern");
                if (expected.shape != actual.shape)
                    difference(location, "shape", "shape differs from the pattern");
                if (!values_enabled || expected.flags.ignore_value)
                    return;
                if (expected.complex_values) {
                    if (!actual.complex_values || !actual.layout || !expected.layout) {
                        difference(location, "value", "expected complex value is missing from the extracted file");
                        return;
                    }
                    if (expected.complex_values->size() != actual.complex_values->size()) {
                        difference(location, "value", "complex value length differs from the pattern");
                        return;
                    }
                    for (std::size_t i = 0; i < expected.complex_values->size(); ++i)
                        if (!equal(
                                (*expected.complex_values)[i],
                                *expected.layout,
                                (*actual.complex_values)[i],
                                *actual.layout
                            )) {
                            difference(location, "value", "complex value differs at element " + std::to_string(i));
                            break;
                        }
                    return;
                }
                if (!expected.values)
                    return;
                if (!actual.values) {
                    difference(location, "value", "expected value is missing from the extracted file");
                    return;
                }
                if (expected.values->size() != actual.values->size()) {
                    difference(location, "value", "value length differs from the pattern");
                    return;
                }
                for (std::size_t i = 0; i < expected.values->size(); ++i)
                    if (!equal((*expected.values)[i], (*actual.values)[i])) {
                        difference(location, "value", "value differs at element " + std::to_string(i));
                        break;
                    }
            }
            void attributes(
                const std::vector<Field>& expected, const std::vector<Field>& actual, const std::string& location
            ) {
                const auto before = named(expected), after = named(actual);
                for (const auto& item : before) {
                    const auto found = after.find(item.first);
                    const auto key = path(location, item.first);
                    if (found == after.end()) {
                        if (!item.second->flags.optional)
                            difference(key, "missing", "attribute is missing from the file");
                    } else
                        field(*item.second, *found->second, key, options.include_attribute_values);
                }
                for (const auto& item : after)
                    if (!before.count(item.first))
                        difference(path(location, item.first), "extra", "extra attribute is not in the pattern");
            }
            void dimensions(
                const std::vector<Dimension>& expected,
                const std::vector<Dimension>& actual,
                const std::string& location
            ) {
                const auto before = named(expected), after = named(actual);
                for (const auto& item : before) {
                    const auto found = after.find(item.first);
                    const auto key = path(location, item.first);
                    if (found == after.end())
                        difference(key, "missing", "dimension is missing from the file");
                    else {
                        if (item.second->size != found->second->size)
                            difference(key, "dimension", "dimension length differs from the pattern");
                        if (options.include_unlimited_dimensions && item.second->unlimited != found->second->unlimited)
                            difference(key, "dimension", "dimension unlimited flag differs from the pattern");
                    }
                }
                for (const auto& item : after)
                    if (!before.count(item.first))
                        difference(path(location, item.first), "extra", "extra dimension is not in the pattern");
            }
            void group(const Group& expected, const Group& actual, const std::string& location, std::size_t depth) {
                if (depth > 256)
                    throw std::invalid_argument("Pattern comparison nesting exceeds 256 levels");
                if (options.include_attributes && !expected.flags.ignore_attributes)
                    attributes(expected.attributes, actual.attributes, path(location, "__attrs"));
                if (options.include_dimensions && !expected.flags.ignore_dimensions)
                    dimensions(expected.dimensions, actual.dimensions, path(location, "__dims"));
                const auto groups_before = named(expected.groups), groups_after = named(actual.groups);
                for (const auto& item : groups_before) {
                    const auto found = groups_after.find(item.first);
                    const auto key = path(location, item.first);
                    if (found == groups_after.end()) {
                        if (!item.second->flags.optional)
                            difference(key, "missing", "group is missing from the file");
                    } else
                        group(*item.second, *found->second, key, depth + 1);
                }
                if (!expected.flags.allow_extra)
                    for (const auto& item : groups_after)
                        if (!groups_before.count(item.first))
                            difference(path(location, item.first), "extra", "extra group is not in the pattern");
                const auto before = named(expected.datasets), after = named(actual.datasets);
                for (const auto& item : before) {
                    const auto found = after.find(item.first);
                    const auto key = path(location, item.first);
                    if (found == after.end()) {
                        if (!item.second->flags.optional)
                            difference(key, "missing", "dataset is missing from the file");
                        continue;
                    }
                    const auto& wanted = *item.second;
                    const auto& got = *found->second;
                    field(wanted, got, key, options.include_dataset_values);
                    if (options.include_attributes && !wanted.flags.ignore_attributes)
                        attributes(wanted.attributes, got.attributes, path(key, "__attrs"));
                    if (options.include_dimensions && !wanted.flags.ignore_dimensions &&
                        wanted.dimensions != got.dimensions)
                        difference(key, "dimension", "NetCDF dimension associations differ from the pattern");
                }
                if (!expected.flags.allow_extra)
                    for (const auto& item : after)
                        if (!before.count(item.first))
                            difference(path(location, item.first), "extra", "extra dataset is not in the pattern");
            }
        };
    } // namespace

    CheckResult compare(const Pattern& expected, const Pattern& actual, std::size_t max_differences) {
        if (!max_differences)
            throw std::invalid_argument("max_differences must be positive");
        Comparison comparison{expected.options, max_differences, {}};
        if (expected.format != actual.format)
            comparison.difference(
                "/", "format", "format differs: pattern has " + expected.format + ", file has " + actual.format
            );
        comparison.group(expected.root, actual.root, "", 0);
        return std::move(comparison.result);
    }
    std::string CheckResult::to_json() const {
        std::ostringstream out;
        out << "{\"matches\":" << (matches() ? "true" : "false") << ",\"truncated\":" << (truncated ? "true" : "false")
            << ",\"differences\":[";
        for (std::size_t i = 0; i < differences.size(); ++i) {
            if (i)
                out << ',';
            const auto& value = differences[i];
            out << "{\"path\":" << quote(value.path) << ",\"category\":" << quote(value.category)
                << ",\"message\":" << quote(value.message) << '}';
        }
        return out.str() + "]}";
    }
} // namespace snt::dip::pattern
