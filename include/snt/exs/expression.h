#ifndef EXS_EXPRESSION_H
#define EXS_EXPRESSION_H

#include <iostream>
#include <snt/exs/settings.h>
#include <sstream>
#include <string>

namespace snt::exs {

    /** Parsed expression with an ordered list of executable steps. */
    class Expression {
      public:
        std::string left;  // left side
        std::string right; // right side
        std::string expr;  // original expression
        std::string quote_characters;
        Expression(const std::string& expression, const std::string& quotes = "");
        void shift(int nchar = 1);
        void remove(const std::string& string);
        std::string pop_left();
        std::string to_string();
        void print();
    };

} // namespace snt::exs

#endif // EXS_EXPRESSION_H
