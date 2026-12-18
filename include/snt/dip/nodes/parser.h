#ifndef DIP_PARSER_H
#define DIP_PARSER_H

#include "node.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace snt::dip {

    class Parser : public Node {
      private:
        void strip(const std::string& text);
        std::optional<std::size_t> assignment_begin_;
        std::size_t consumed_ = 0;
        // static constexpr std::array<std::string, 3> ESCAPE_SYMBOLS = {"\\\"", "\\'", "\\n"};

      public:
        std::string code;    ///< in Python this was 'ccode', the original 'code' is now in the 'line' struct
        std::string comment; ///< parsed comment
        std::array<std::string, 3> formatting;
        Parser(const Line& l) : Node(l), code(l.code) {};
        /** Optionally carry original byte ranges through escape encoding. */
        static void encode_escape_symbols(std::string& str, std::vector<SourceRange>* ranges = nullptr);
        static void decode_escape_symbols(std::string& str);
        bool do_continue();
        bool kwd_case();
        bool kwd_unit();
        bool kwd_source();
        bool kwd_schema();
        bool kwd_override();
        bool kwd_property(PropertyType& ptype);
        bool part_trim();
        bool part_indent();
        bool part_path(const bool required = true);

        /**
         *  Parse schema specifier after group node path
         *
         * @return True if schema was parsed; otherwise, false.
         */
        bool part_schema();

        /**
         *  Parse node type
         *
         * @param required Specifies if this part is required
         * @return True if type was parsed; otherwise, false.
         */
        bool part_type(const bool required = true);

      private:
        /**
         *  Parse literal boolean values from a string
         *
         * @param str String that should be parsed
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal_boolean(const std::string& str);

        /**
         *  Parse literal string values from a string
         *
         * @param str String that should be parsed
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal_string(const std::string& str);

        /**
         *  Parse literal integer values from a string
         *
         * @param str String that should be parsed
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal_integer(const std::string& str);

        /**
         *  Parse literal float values from a string
         *
         * @param str String that should be parsed
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal_float(const std::string& str);

        /**
         *  Parse literal units values from a string
         *
         * @param str String that should be parsed
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal_units(const std::string& str);

      public:
        /**
         *  Parse literal node values from a string
         *
         * @return True if literal was successfully parsed; otherwise, false.
         */
        bool part_literal();
        /** Infer and consume one complete scalar literal, without resolving references. */
        bool parse_literal_value();

        bool part_dimension();
        bool part_equal(const bool required = true);
        bool part_reference();
        bool part_expression();
        bool part_function();
        bool part_array();
        bool part_string();

        /**
         *  Parse a keyword from a code
         *
         * @param required Specifies if keyword is required or not
         * @param delimiter Trailing character after a keyword
         * @return True if the keyword was successfully parsed; otherwise, false.
         */
        bool part_keyword(const bool required = true, const char delimiter = ' ');

        /**
         *  Parse none value from a code
         *
         * @return True if the none value was successfully parsed; otherwise, false.
         */
        bool part_none();

        /**
         *  Parse a number from a code
         *
         * @param required Specifies if number is required or not
         * @param delimiter Trailing character after a number
         * @return True if the number was successfully parsed; otherwise, false.
         */
        bool part_number(const bool required = true, const char delimiter = ' ');

        /**
         *  Parse node value
         * @return True if the value was successfully parsed; otherwise, false.
         */
        bool part_value();
        bool part_metadata_constraint();

        bool part_slice();
        bool part_format();

        /**
         *  Parse units from a code
         *
         * @param delimiter Leading character before an unit expression
         */
        bool part_units(const char delimiter = ' ');

        bool part_comment();
        bool part_delimiter(const char symbol, const bool required = true);
    };

} // namespace snt::dip

#endif // DIP_PARSER_H
