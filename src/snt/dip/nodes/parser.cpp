#include "../helpers.h"
#include "../parsers.h"

#include <cctype>
#include <iostream>
#include <regex>
#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/parser.h>
#include <sstream>
#include <stdexcept>
#include <utility>

// TODO: Using of regular expressions is not efficient, but fast to implement.
//       In the future, this should be optimised!

namespace snt::dip {

    namespace {
        void skip_space(std::string& text) {
            const auto first = text.find_first_not_of(" \t\r\n");
            text.erase(0, first == std::string::npos ? text.size() : first);
        }
    } // namespace

    // constexpr std::array<std::string, 2> Parser::ESCAPE_SYMBOLS = {"\\\"", "\\n"};

    void Parser::strip(const std::string& text) {
        consumed_ += text.length();
        code = code.substr(text.length(), code.length());
    }

    bool Parser::do_continue() {
        return code.length();
    }

    /*
     * Escape symbol handling
     */

    void Parser::encode_escape_symbols(std::string& str, std::vector<SourceRange>* ranges) {
        std::string output;
        output.reserve(str.size());
        std::vector<SourceRange> encoded_ranges;
        if (ranges)
            encoded_ranges.reserve(str.size());
        const std::string escaped = "\"n\\rt";
        for (size_t i = 0; i < str.size(); ++i) {
            const auto first = i;
            const auto output_begin = output.size();
            if (str.compare(i, 2, "Z@") == 0) {
                output += "Z@5;";
                ++i;
            } else if (str[i] == '\\' && i + 1 < str.size()) {
                const auto kind = escaped.find(str[i + 1]);
                if (kind != std::string::npos) {
                    output += "Z@" + std::to_string(kind) + ';';
                    ++i;
                } else if (
                    str[i + 1] == 'u' && i + 5 < str.size() &&
                    str.find_first_not_of("0123456789abcdefABCDEF", i + 2) >= i + 6
                ) {
                    output += "Z@u" + str.substr(i + 2, 4) + ';';
                    i += 5;
                } else
                    output += str[i];
            } else
                output += str[i];
            if (ranges)
                encoded_ranges.insert(
                    encoded_ranges.end(),
                    output.size() - output_begin,
                    SourceRange{ranges->at(first).begin, ranges->at(i).end}
                );
        }
        str = std::move(output);
        if (ranges)
            *ranges = std::move(encoded_ranges);
    }

    void Parser::decode_escape_symbols(std::string& str) {
        std::string output;
        output.reserve(str.size());
        const std::string decoded = "\"\n\\\r\t";
        const auto append_unicode = [&output](unsigned code) {
            if (code <= 0x7f)
                output += static_cast<char>(code);
            else if (code <= 0x7ff) {
                output += static_cast<char>(0xc0 | (code >> 6));
                output += static_cast<char>(0x80 | (code & 0x3f));
            } else if (code <= 0xffff) {
                output += static_cast<char>(0xe0 | (code >> 12));
                output += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
                output += static_cast<char>(0x80 | (code & 0x3f));
            } else {
                output += static_cast<char>(0xf0 | (code >> 18));
                output += static_cast<char>(0x80 | ((code >> 12) & 0x3f));
                output += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
                output += static_cast<char>(0x80 | (code & 0x3f));
            }
        };
        for (size_t i = 0; i < str.size();) {
            if (str.compare(i, 2, "Z@") == 0 && i + 3 < str.size() && str[i + 3] == ';' && str[i + 2] >= '0' &&
                str[i + 2] <= '5') {
                const auto kind = static_cast<size_t>(str[i + 2] - '0');
                if (kind == 5)
                    output += "Z@";
                else
                    output += decoded[kind];
                i += 4;
            } else if (str.compare(i, 3, "Z@u") == 0 && i + 7 < str.size() && str[i + 7] == ';') {
                auto code = static_cast<unsigned>(std::stoul(str.substr(i + 3, 4), nullptr, 16));
                i += 8;
                if (code >= 0xd800 && code <= 0xdbff) {
                    if (str.compare(i, 3, "Z@u") != 0 || i + 7 >= str.size() || str[i + 7] != ';')
                        throw std::invalid_argument("A Unicode high surrogate requires a low surrogate");
                    const auto low = static_cast<unsigned>(std::stoul(str.substr(i + 3, 4), nullptr, 16));
                    if (low < 0xdc00 || low > 0xdfff)
                        throw std::invalid_argument("Invalid Unicode low surrogate");
                    code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
                    i += 8;
                } else if (code >= 0xdc00 && code <= 0xdfff)
                    throw std::invalid_argument("Unexpected Unicode low surrogate");
                append_unicode(code);
            } else
                output += str[i++];
        }
        str = std::move(output);
    }

    /*
     * Directive keywords
     */

    bool Parser::kwd_case() {
        if (code.find(SIGN_CONDITION) == std::string::npos)
            return false;
        constexpr auto pstr =
            ce_concat<50>("^(", PATTERN_PATH, "*[", SIGN_CONDITION, "](", KEYWORD_IF, "|", KEYWORD_ELIF, "))[ ]*");
        static const std::regex pattern(pstr.data());
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            path = Path(matchResult[1].str());
            strip(matchResult[0].str());
            return true;
        } else {
            constexpr auto pstr = ce_concat<50>(
                "^",
                PATTERN_PATH,
                "*(",
                "[",
                SIGN_CONDITION,
                "]",
                KEYWORD_ELSE,
                "|"
                "[",
                SIGN_CONDITION,
                "]",
                KEYWORD_END,
                ")"
            );
            static const std::regex end_pattern(pstr.data());
            if (std::regex_search(code, matchResult, end_pattern)) {
                path = Path(matchResult[0].str());
                strip(matchResult[0].str());
                return true;
            }
        }
        return false;
    }

    bool Parser::kwd_unit() {
        constexpr std::string_view keyword = KEYWORD_UNIT;
        if (code.compare(0, keyword.size(), keyword) != 0)
            return false;
        std::size_t pos = keyword.size();
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::kwd_source() {
        constexpr std::string_view keyword = KEYWORD_SOURCE;
        if (code.compare(0, keyword.size(), keyword) != 0)
            return false;
        std::size_t pos = keyword.size();
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::kwd_override() {
        constexpr std::string_view keyword = KEYWORD_OVERRIDE;
        if (code.compare(0, keyword.size(), keyword) != 0 ||
            (code.size() > keyword.size() && code[keyword.size()] != ' ' && code[keyword.size()] != '#'))
            return false;
        std::size_t pos = keyword.size();
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::kwd_schema() {
        constexpr std::string_view keyword = KEYWORD_SCHEMA;
        if (code.compare(0, keyword.size(), keyword) != 0)
            return false;
        std::size_t pos = keyword.size();
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::kwd_property(PropertyType& ptype) {
        if (code.empty() || (code[0] != '!' && code[0] != '?'))
            return false;
        struct Keyword {
            std::string_view text;
            PropertyType type;
        };
        static constexpr Keyword keywords[] = {
            // directives
            {KEYWORD_OPTIONS, PropertyType::Options},
            {KEYWORD_LABELS, PropertyType::Labels},
            {KEYWORD_SETUP, PropertyType::Setup},
            {KEYWORD_CONSTANT, PropertyType::Constant},
            {KEYWORD_FORMAT, PropertyType::Format},
            {KEYWORD_TAGS, PropertyType::Tags},
            {KEYWORD_CONDITION, PropertyType::Condition},
            {KEYWORD_DELIMITER, PropertyType::Delimiter},
            {KEYWORD_METADATA, PropertyType::MetadataConstraint},
            // metadata
            {KEYWORD_DESCRIPTION, PropertyType::Description},
            {KEYWORD_AUTHORS, PropertyType::Authors},
            {KEYWORD_TITLE, PropertyType::Title},
            {KEYWORD_JOURNAL, PropertyType::Journal},
            {KEYWORD_YEAR, PropertyType::Year},
            {KEYWORD_VOLUME, PropertyType::Volume},
            {KEYWORD_ISSUE, PropertyType::Issue},
            {KEYWORD_PAGES, PropertyType::Pages},
            {KEYWORD_DOI, PropertyType::DOI},
            {KEYWORD_URL, PropertyType::URL},
            {KEYWORD_VERSION, PropertyType::Version},
            {KEYWORD_CREATED, PropertyType::Created},
            {KEYWORD_MODIFIED, PropertyType::Modified},
            {KEYWORD_LICENSE, PropertyType::License},
            {KEYWORD_RATIONALE, PropertyType::Rationale},
            {KEYWORD_NATIVE, PropertyType::Native},
            {KEYWORD_REQUIRES, PropertyType::Requires},
            {KEYWORD_CONFLICTS, PropertyType::Conflicts},
            {KEYWORD_IMPLIES, PropertyType::Implies},
            {KEYWORD_SEE, PropertyType::See},
            {KEYWORD_EXAMPLE, PropertyType::Example},
            {KEYWORD_RECOMMENDED_RANGE, PropertyType::RecommendedRange},
            {KEYWORD_PERFORMANCE_IMPACT, PropertyType::PerformanceImpact},
            {KEYWORD_SCIENTIFIC_IMPACT, PropertyType::ScientificImpact},
            {KEYWORD_DEPRECATED, PropertyType::Deprecated},
            {KEYWORD_REPLACEMENT, PropertyType::Replacement},
            {KEYWORD_SINCE, PropertyType::Since},
            {KEYWORD_CATEGORY, PropertyType::Category},
            {KEYWORD_VISIBILITY, PropertyType::Visibility},
        };
        for (const auto& kw : keywords) {
            if (code.compare(0, kw.text.size(), kw.text) != 0)
                continue;
            std::size_t pos = kw.text.size();
            while (pos < code.size() && code[pos] == ' ')
                ++pos;
            ptype = kw.type;
            dimension.push_back({0, val::Array::max_range});
            strip(std::string(code.substr(0, pos)));
            return true;
        }
        return false;
    }

    /*
     * Node Parts
     */

    bool Parser::part_trim() {
        std::size_t pos = 0;
        while (pos < code.size() && (code[pos] == ' ' || code[pos] == '\t'))
            ++pos;
        if (pos == 0)
            return false;
        if (pos < code.size() && code[pos] != '\n')
            return false;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::part_indent() {
        std::size_t pos = 0;
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        if (pos == 0)
            return false;
        indent = pos;
        strip(std::string(code.substr(0, pos)));
        return true;
    }

    bool Parser::part_path(const bool required) {
        size_t pos = code.find(' ');
        path = Path(code.substr(0, pos));
        strip(path.name);
        return true;
    }

    bool Parser::part_schema() {
        std::size_t pos = 0;
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        if (pos >= code.size() || code[pos] != ':')
            return false;
        ++pos;
        // parse multiple schema names separated by a comma
        while (true) {
            while (pos < code.size() && code[pos] == ' ')
                ++pos;
            const std::size_t start = pos;
            while (pos < code.size() &&
                   (std::isalnum(static_cast<unsigned char>(code[pos])) || code[pos] == '_' || code[pos] == '-')) {
                ++pos;
            }
            if (start == pos)
                return false;
            value_raw.push_back(code.substr(start, pos - start));
            while (pos < code.size() && code[pos] == ' ')
                ++pos;
            if (pos >= code.size() || code[pos] != ',')
                break;
            ++pos;
        }
        // register value origin remove from the code line
        value_origin = ValueOrigin::Schema;
        strip(code.substr(0, pos));
        return true;
    }

    bool Parser::part_type(const bool required) {
        constexpr std::string_view types[] = {
            KEYWORD_BOOLEAN,
            KEYWORD_INTEGER,
            KEYWORD_FLOAT,
            KEYWORD_STRING,
            KEYWORD_LINK,
            KEYWORD_TABLE,
            KEYWORD_MAP,
            KEYWORD_LIST
        };
        constexpr std::string_view precisions[] = {"128", "64", "32", "16", "8"};
        const auto fail = [&] {
            if (required)
                throw dip::SyntaxException(
                    "Could not determine the node type",
                    "No valid node type or type precision could be determined from the current line.",
                    "Specify a node type such as boolean, integer, float, string, table, map, or list, optionally with "
                    "a supported precision such as 128, 64, 32, 16, or 8.",
                    __FILE__,
                    __LINE__,
                    line
                );
            return false;
        };
        // stripping empty characters at the beginning
        std::size_t n = code.find_first_not_of(' ');
        if (n == std::string::npos)
            return fail();
        // match types
        const auto match = [&](auto const& values) -> std::string {
            for (auto v : values)
                if (code.compare(n, v.size(), v) == 0) {
                    n += v.size();
                    return std::string(v);
                }
            return {};
        };
        std::string sign, type, precision;
        type = match(types);
        if (type == KEYWORD_MAP || type == KEYWORD_LIST || type == KEYWORD_TABLE) {
            // nothing else
        } else {
            // match signess
            if (type.empty() && n < code.size() && code[n] == 'u') {
                sign = "u";
                ++n;
                type = match(types);
            }
            if (type.empty())
                return fail();
            // match precision
            precision = match(precisions);
            if ((type == KEYWORD_INTEGER || type == KEYWORD_FLOAT) && n < code.size() && code[n] == 'x')
                throw dip::SyntaxException(
                    "Unsupported type precision",
                    "Variable precision `x` is not supported for numeric DIPL nodes.",
                    "Use an explicit supported type such as `int32`, `uint64`, or `float64`.",
                    __FILE__,
                    __LINE__,
                    line
                );
        }
        // commit type
        dtype_raw = {sign, type, precision};
        strip(code.substr(0, n));
        return true;
    }

    bool Parser::part_literal_boolean(const std::string& str) {
        if (str == core::KEYWORD_TRUE || str == core::KEYWORD_FALSE) {
            dtype_raw = {"", std::string(KEYWORD_BOOLEAN), ""};
            value_raw.push_back(str);
            value_origin = ValueOrigin::Boolean;
            return true;
        }
        return false;
    }

    bool Parser::part_literal_string(const std::string& str) {
        if ((str.front() == '"' && str.back() == '"')) {
            dtype_raw = {"", std::string(KEYWORD_STRING), ""};
            value_raw.push_back(str.substr(1, str.length() - 2));
            value_origin = ValueOrigin::String;
            return true;
        }
        return false;
    }

    bool Parser::part_literal_integer(const std::string& str) {
        size_t i = 0;
        if (str[i] == '+' || str[i] == '-')
            ++i;
        std::string::difference_type i_signed = static_cast<std::string::difference_type>(i);
        if (i < str.size() && std::all_of(str.begin() + i_signed, str.end(), ::isdigit)) {
            dtype_raw = {"", std::string(KEYWORD_INTEGER), ""};
            value_raw.push_back(str);
            value_origin = ValueOrigin::Number;
            return true;
        }
        return false;
    }

    bool Parser::part_literal_float(const std::string& str) {
        size_t i = 0;
        if (str[i] == '+' || str[i] == '-')
            ++i;
        bool has_digits = false;
        while (i < str.size() && std::isdigit(str[i])) {
            ++i;
            has_digits = true;
        }
        bool is_float = false;
        if (i < str.size() && str[i] == '.') {
            ++i;
            is_float = true;
            while (i < str.size() && std::isdigit(str[i])) {
                ++i;
                has_digits = true;
            }
        }
        if (has_digits && i < str.size() && (str[i] == 'e' || str[i] == 'E')) {
            ++i;
            if (str[i] == '+' || str[i] == '-')
                ++i;
            bool exp_digits = false;
            while (i < str.size() && std::isdigit(str[i])) {
                ++i;
                exp_digits = true;
            }
            if (exp_digits && i == str.size()) {
                dtype_raw = {"", std::string(KEYWORD_FLOAT), ""};
                value_raw.push_back(str);
                value_origin = ValueOrigin::Number;
                return true;
            }
        } else if (is_float && has_digits && i == str.size()) {
            dtype_raw = {"", std::string(KEYWORD_FLOAT), ""};
            value_raw.push_back(str);
            value_origin = ValueOrigin::Number;
            return true;
        }
        return false;
    }

    bool Parser::part_literal_units(const std::string& str) {
        if (str.empty())
            return false;
        char c = str[0];
        if (c == '/' || c == '*' || c == '+' || c == '-')
            return false;
        size_t i = 0;
        while (i < str.size()) {
            char ch = str[i];
            if (ch == '#' || ch == '=' || ch == ' ')
                break;
            ++i;
        }
        if (i == 0)
            return false;
        units_raw = str.substr(0, i);
        strip(units_raw);
        return true;
    }

    bool Parser::part_literal() {
        std::string trimmed = code;
        trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
        trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);
        if (part_literal_boolean(trimmed))
            return true;
        else if (part_literal_string(trimmed))
            return true;
        size_t pos = trimmed.find(' ');
        if (pos != std::string::npos) {
            std::string number = trimmed.substr(0, pos);
            std::string units = trimmed.substr(pos + 1);
            units.erase(0, units.find_first_not_of(" \t\n\r"));
            if (part_literal_integer(number) && part_literal_units(units))
                return true;
            else if (part_literal_float(number) && part_literal_units(units))
                return true;
        } else {
            if (part_literal_integer(trimmed))
                return true;
            else if (part_literal_float(trimmed))
                return true;
        }
        return false;
    }

    // part_literal infers the standard scalar type. String boundaries are
    // parsed first so quoted commas and parentheses stay inside the value.
    bool Parser::parse_literal_value() {
        if (code.empty())
            return false;
        if (part_string()) {
            if (value_origin != ValueOrigin::String)
                return false;
            dtype_raw = {"", "str", ""};
            trim(code);
            return code.empty();
        }
        const std::string text = code;
        if (!part_literal())
            return false;
        // A numeric literal's unit must consume its complete suffix.
        if (!units_raw.empty()) {
            std::string suffix = text.substr(value_raw.front().size());
            trim(suffix);
            if (suffix != units_raw)
                return false;
        }
        code.clear();
        return true;
    }

    bool Parser::part_dimension() {
        if (code.empty() || code[0] != '[') {
            return false;
        }

        size_t pos = 1;
        while (pos < code.size()) {
            char c = code[pos];
            // End of dimension block
            if (c == ']') {
                std::string slices = code.substr(1, pos - 1);
                parse_slices(slices, dimension);
                if (dimension.empty()) {
                    throw dip::SyntaxException(
                        "Empty dimension settings",
                        "The dimension block is empty or does not contain a valid dimension specification.",
                        "Specify at least one dimension using `:`, `x:`, `:y`, or `x:y`, and separate multiple "
                        "dimensions with commas, for example `[:,:10]` or `[1:10,:]`.",
                        __FILE__,
                        __LINE__,
                        line
                    );
                }
                strip(code.substr(0, pos + 1));
                return true;
            }
            // Allowed characters
            if (!(std::isdigit(static_cast<unsigned char>(c)) || c == ':' || c == ',')) {
                return false;
            }
            ++pos;
        }

        return false;
    }

    bool Parser::part_equal(bool required) {
        std::size_t pos = 0;
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        if (pos >= code.size() || code[pos] != SIGN_EQUAL) {
            if (required) {
                throw dip::SyntaxException(
                    "Missing assignment operator",
                    "The `=` sign was not found at the expected position.",
                    "Add an `=` sign after the preceding expression.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
            return false;
        }
        ++pos;
        while (pos < code.size() && code[pos] == ' ')
            ++pos;
        strip(std::string(code.substr(0, pos)));
        assignment_begin_ = consumed_;
        return true;
    }

    /**
     * This checks if a character is a valid within a node path
     */
    static bool is_path_char(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
               c == SIGN_SEPARATOR || c == '[' || c == ']' || c == ',';
    }

    bool Parser::part_reference() {
        size_t pos = 0;
        while (pos < code.size() && std::isspace(static_cast<unsigned char>(code[pos])))
            ++pos;
        if (pos >= code.size() || code[pos] != '{')
            return false;
        const size_t start = pos++;
        // Relative:
        //   {.}
        //   {.path} {.path.}
        //   {..path} {..path.}
        //   {...path} {...path.}
        if (pos < code.size() && code[pos] == SIGN_SEPARATOR) {
            int parent = 0;
            while (pos < code.size() && code[pos] == SIGN_SEPARATOR) {
                ++parent;
                ++pos;
            }
            value_origin = ValueOrigin::ReferenceRel;
            // Self reference: {.}
            if (parent == 1 && pos < code.size() && code[pos] == '}') {
                ++pos;
            } else {
                const size_t path_start = pos;
                while (pos < code.size() && is_path_char(code[pos]) && code[pos] != '}')
                    ++pos;
                if (pos >= code.size() || pos == path_start)
                    return false;
                Path expr(code.substr(path_start, pos - path_start));
                ++pos;
            }
        }
        // Non-relative:
        //   {source}
        //   {?} {?.}
        //   {?path} {?path.}
        //   {source?path} {source?path.}
        else {
            const size_t source_start = pos;
            // Optional source.
            while (pos < code.size()) {
                if (!is_path_char(code[pos]))
                    break;
                ++pos;
            }
            const bool has_source = pos > source_start;
            // Optional ?path.
            if (pos < code.size() && code[pos] == SIGN_QUERY) {
                ++pos;
                const size_t path_start = pos;
                while (pos < code.size() && code[pos] != '}')
                    ++pos;
                if (pos >= code.size())
                    return false;
                // {?} means everything from the local source.
                if (pos > path_start)
                    Path expr(code.substr(path_start, pos - path_start));
                value_origin = ValueOrigin::Reference;
            }
            // Raw source: {source}
            else if (has_source) {
                if (pos >= code.size() || code[pos] != '}')
                    return false;
                value_origin = ValueOrigin::ReferenceRaw;
            } else {
                return false;
            }
            ++pos; // }
        }
        // Commit only after the entire parse succeeded.
        value_raw.push_back(code.substr(start + 1, pos - start - 2));
        strip(code.substr(0, pos));
        part_slice();
        return true;
    }

    std::optional<FunctionCall> parse_function_call(const std::string& text, const Line& line) {
        if (text.find('(') == std::string::npos)
            return std::nullopt;
        constexpr auto pstr = ce_concat<50>("^[ ]*(", PATTERN_KEYWORD, "+)[ ]*[(]");
        static const std::regex prefix(pstr.data());
        std::smatch match;
        if (!std::regex_search(text, match, prefix))
            return std::nullopt;
        FunctionCall call;
        call.name = match[1].str();
        Parser rest({text.substr(match.length()), line.source});
        skip_space(rest.code);
        // Keep whitespace after ')' for the existing node-unit parser.
        const auto close = [&rest] {
            if (rest.code.empty() || rest.code.front() != ')')
                return false;
            rest.code.erase(0, 1);
            return true;
        };
        if (!close()) {
            while (true) {
                const std::string before = rest.code;
                Parser argument({before, line.source});
                if (argument.part_reference() || argument.part_string()) {
                    call.arguments.push_back(before.substr(0, before.size() - argument.code.size()));
                    rest.code = argument.code;
                } else {
                    const auto end = before.find_first_of(",)");
                    if (end == std::string::npos)
                        throw_invalid_function_argument(line);
                    std::string literal = before.substr(0, end);
                    trim(literal);
                    Parser candidate({literal, line.source});
                    if (!candidate.parse_literal_value())
                        throw_invalid_function_argument(line);
                    call.arguments.push_back(std::move(literal));
                    rest.code = before.substr(end);
                }
                skip_space(rest.code);
                if (close())
                    break;
                if (!rest.part_delimiter(',', false))
                    throw_invalid_function_argument(line);
                skip_space(rest.code);
                if (rest.code.empty() || rest.code.front() == ')')
                    throw_invalid_function_argument(line);
            }
        }
        call.length = text.size() - rest.code.size();
        return call;
    }

    bool Parser::part_function() {
        const auto call = parse_function_call(code, line);
        if (!call)
            return false;
        // Preserve the existing representation for argument-free functions.
        value_raw.push_back(call->arguments.empty() ? call->name : code.substr(0, call->length));
        value_origin = ValueOrigin::Function;
        strip(code.substr(0, call->length));
        return true;
    }

    bool Parser::part_expression() {
        if (code.empty())
            return false;
        // Skip leading whitespace
        size_t start = code.find_first_not_of(" \t\n\r");
        // Try to parse numerical or logical expression
        if (start == std::string::npos || (code[start] != '('))
            return false;
        const auto first_part = code.find_first_not_of(" \t\n\r", start + 1);
        const bool string_concat =
            dtype_raw[1] == std::string(KEYWORD_STRING) ||
            (dtype_raw[1].empty() && first_part != std::string::npos &&
             (code[first_part] == '"' ||
              (code[first_part] == 'f' && first_part + 1 < code.size() && code[first_part + 1] == '"')));
        int depth = 0;
        size_t i = start;
        bool in_string = false;
        bool escaped = false;
        // Parse parentheses from first '('
        for (; i < code.size(); ++i) {
            if (in_string && !escaped && code[i] == '\\') {
                escaped = true;
                continue;
            }
            if (code[i] == '"' && !escaped) {
                in_string = !in_string;
                continue;
            }
            escaped = false;
            if (in_string)
                continue;
            if (code[i] == '(')
                depth++;
            else if (code[i] == ')') {
                depth--;
                if (depth == 0)
                    break;
            }
        }
        // No matching closing parenthesis
        if (depth != 0)
            throw dip::SyntaxException(
                "Unclosed expression",
                "The opening parenthesis was not closed.",
                "Add a closing `)` to complete the expression.",
                __FILE__,
                __LINE__,
                line
            );
        // Extract inside content
        std::string inside = code.substr(start + 1, i - start - 1);
        if (inside.empty())
            throw dip::ParserException(
                "Empty expression",
                "The expression contains no content between the parentheses.",
                "Add a valid expression between the parentheses.",
                __FILE__,
                __LINE__,
                line
            );
        if (string_concat) {
            Parser parts({inside, line.source});
            while (true) {
                const auto next = parts.code.find_first_not_of(" \t\n\r");
                if (next == std::string::npos)
                    break;
                parts.code.erase(0, next);
                if (!parts.part_string())
                    throw dip::SyntaxException(
                        "Invalid string concatenation",
                        "A parenthesized string value contains an unquoted or incomplete segment.",
                        "Use adjacent quoted strings, optionally prefixed with `f`, inside the parentheses.",
                        __FILE__,
                        __LINE__,
                        line
                    );
                value_raw.push_back(std::move(parts.value_raw.back()));
                string_parts_formatted.push_back(parts.value_origin == ValueOrigin::Expression);
                parts.value_raw.clear();
            }
            if (value_raw.empty())
                throw dip::SyntaxException(
                    "Empty string concatenation",
                    "The parentheses contain no quoted strings.",
                    "Add at least one quoted string.",
                    __FILE__,
                    __LINE__,
                    line
                );
            value_origin = ValueOrigin::Concatenation;
            strip(code.substr(0, i + 1));
            return true;
        }
        value_raw.push_back(inside);
        value_origin = ValueOrigin::Expression;
        // Strip including leading whitespace + full "(...)"
        strip(code.substr(0, i + 1));
        return true;
    }

    bool Parser::part_array() {
        if (code.empty() || code.at(0) != SIGN_ARRAY_OPEN)
            return false;
        std::string rm = parse_array(code, value_raw, value_shape);
        value_origin = ValueOrigin::Array;
        strip(rm);
        return true;
    }

    bool Parser::part_string() {
        if (code.empty()) {
            return false;
        }
        bool is_expression = false;
        size_t start = 0;

        // Detect f-prefixed strings
        if (code[0] == 'f') {
            is_expression = true;
            start = 1;
            if (start >= code.size() || code[start] != '"') {
                return false;
            }
        }

        // Triple-quoted string
        if (code.compare(start, 3, "\"\"\"") == 0) {
            size_t content_start = start + 3;
            size_t pos = content_start;
            while (pos + 2 < code.size()) {
                if (code[pos] == '"' && code[pos + 1] == '"' && code[pos + 2] == '"') {
                    std::string value = code.substr(content_start, pos - content_start);
                    value_raw.push_back(value);
                    value_origin = is_expression ? ValueOrigin::Expression : ValueOrigin::String;
                    strip(code.substr(0, pos + 3));
                    return true;
                }
                ++pos;
            }
            return false;
        }

        // Normal quoted string
        if (code[start] == '"') {
            size_t pos = start + 1;
            bool escaped = false;
            while (pos < code.size()) {
                char c = code[pos];
                if (escaped) {
                    escaped = false;
                } else if (c == '\\') {
                    escaped = true;
                } else if (c == '"') {
                    std::string value = code.substr(start + 1, pos - start - 1);
                    value_raw.push_back(value);
                    value_origin = is_expression ? ValueOrigin::Expression : ValueOrigin::String;
                    strip(code.substr(0, pos + 1));
                    return true;
                }
                ++pos;
            }
        }
        return false;
    }

    bool Parser::part_number(const bool required, const char delimiter) {
        constexpr auto pstr = ce_concat<50>("^", PATTERN_NUMBER);
        static const std::regex pattern(pstr.data());
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            value_raw.push_back(matchResult[0].str());
            value_origin = ValueOrigin::Number;
            strip(matchResult[0].str());
            if (do_continue() && code[0] != delimiter)
                throw dip::SyntaxException(
                    "Incomplete number",
                    "Only part of the number could be parsed before the expected delimiter.",
                    "Check the number format and make sure it is followed by the expected delimiter.",
                    __FILE__,
                    __LINE__,
                    line
                );
            return true;
        } else if (required) {
            throw dip::SyntaxException(
                "Invalid number",
                "The input does not match the expected number format.",
                "Check the number format and provide a valid numerical value.",
                __FILE__,
                __LINE__,
                line
            );
        }
        return false;
    }

    bool Parser::part_keyword(const bool required, const char delimiter) {
        constexpr auto pstr = ce_concat<50>("^", PATTERN_KEYWORD, "+");
        static const std::regex pattern(pstr.data());
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            value_raw.push_back(matchResult[0].str());
            value_origin = ValueOrigin::Keyword;
            strip(matchResult[0].str());
            if (do_continue() && code[0] != delimiter)
                throw dip::SyntaxException(
                    "Incomplete keyword",
                    "Only part of the keyword could be parsed before the expected delimiter `" +
                        std::string(1, delimiter) + "`.",
                    "Check the keyword and make sure it is followed by the expected delimiter.",
                    __FILE__,
                    __LINE__,
                    line
                );
            return true;
        } else if (required) {
            throw dip::SyntaxException(
                "Invalid keyword",
                "The input `" + code + "` contains characters that are not allowed in a keyword.",
                "Use only letters, digits, underscores, and hyphens.",
                __FILE__,
                __LINE__,
                line
            );
        }
        return false;
    }

    bool Parser::part_none() {
        auto pos = code.find_first_not_of(' ');
        if (pos == std::string::npos)
            return false; // string contains only whitespace
        if (code.compare(pos, 4, KEYWORD_NONE) == 0) {
            value_origin = ValueOrigin::None;
            strip(code.substr(0, pos + 4));
            return true;
        }
        return false;
    }

    bool Parser::part_value() {
        if (part_reference())
            return true;
        const auto first = code.find_first_not_of(" \t\n\r");
        if (first != std::string::npos &&
            ((code[first] >= '0' && code[first] <= '9') || code[first] == '+' || code[first] == '-')) {
            if (part_number(false))
                return true;
        }
        if (part_function())
            return true;
        if (part_expression())
            return true;
        if (part_array())
            return true;
        if (part_string())
            return true;
        if (part_number(false))
            return true;
        if (part_none()) // needs to test before of keywords
            return true;
        if (part_keyword(false))
            return true;
        return false;
    }

    bool Parser::part_metadata_constraint() {
        static const std::regex pattern(R"(^([A-Za-z_][A-Za-z0-9_]*)[ \t]+(required|nonempty)(?=[ \t]|$))");
        std::smatch match;
        if (!std::regex_search(code, match, pattern))
            return false;
        value_raw = {match[1].str(), match[2].str()};
        value_origin = ValueOrigin::String;
        strip(match[0].str());
        return true;
    }

    bool Parser::part_slice() {
        static const std::regex pattern(R"(^\[([0-9:,]*)\])");
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            std::string slices = matchResult[1].str();
            parse_slices(slices, value_slice);
            if (value_slice.empty())
                return false;
            strip(matchResult[0].str());
            return true;
        }
        return false;
    }

    bool Parser::part_format() {
        std::regex pattern(R"(^:([0-9]*)(?:[.]([0-9]+))?([sfegd]+))"); //^\\[([0-9:,]*)\\]");
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            formatting = {matchResult[1].str(), matchResult[2].str(), matchResult[3].str()};
            strip(matchResult[0].str());
            return true;
        }
        return false;
    }

    bool Parser::part_units(const char delimiter) {
        // Check delimiter, but don't strip yet
        if (delimiter != '\0') {
            if (code.empty() || code[0] != delimiter)
                return false;
        }
        // Run regex on the correct substring
        std::string target = (delimiter != '\0') ? code.substr(1) : code;
        // In numerical expressions starting signs +-*/ have to be explicitely excluded
        static const std::regex pattern(R"(^(?![/*+\-]+)([^#= ]+))");
        std::smatch matchResult;
        if (std::regex_search(target, matchResult, pattern)) {
            units_raw = matchResult[1].str();
            if (units_raw.find_first_of("[]") != std::string::npos) {
                throw dip::SyntaxException(
                    "Bracketed unit identifier",
                    "Square brackets are not valid in a DIPL unit expression: `" + units_raw + "`.",
                    "Use bare unit identifiers, for example `custom_unit`, instead of `[custom_unit]`.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
            // Now strip delimiter + match
            if (delimiter != '\0') {
                strip(std::string(1, delimiter));
            }
            strip(matchResult[0].str());
            return true;
        }
        return false;
    }

    bool Parser::part_comment() {
        if (assignment_begin_) {
            const auto end = consumed_;
            auto begin = *assignment_begin_;
            while (begin < end && std::isspace(static_cast<unsigned char>(line.code[begin])))
                ++begin;
            auto trimmed_end = end;
            while (trimmed_end > begin && std::isspace(static_cast<unsigned char>(line.code[trimmed_end - 1])))
                --trimmed_end;
            if (trimmed_end > begin)
                line.value_range = SourceRange{begin, trimmed_end};
        }
        size_t i = 0;
        // Skip leading spaces.
        while (i < code.size() && code[i] == ' ')
            ++i;
        // Must start with '#'.
        if (i == code.size() || code[i] != '#')
            return false;
        ++i;
        // Skip spaces after '#'.
        while (i < code.size() && code[i] == ' ')
            ++i;
        comment = code.substr(i);
        strip(code);
        return true;
    }

    bool Parser::part_delimiter(const char symbol, const bool required) {
        std::ostringstream oss;
        oss << "^[ ]*[" << symbol << "][ ]*";
        std::regex pattern(oss.str());
        std::smatch matchResult;
        if (std::regex_search(code, matchResult, pattern)) {
            strip(matchResult[0].str());
            return true;
        } else if (required) {
            throw dip::SyntaxException(
                "Missing delimiter",
                "The delimiter `" + std::string(1, symbol) + "` was not found at the expected position.",
                "Add the `" + std::string(1, symbol) + "` delimiter at this position.",
                __FILE__,
                __LINE__,
                line
            );
        }
        return false;
    }

} // namespace snt::dip
