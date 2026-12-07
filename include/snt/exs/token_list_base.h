#ifndef EXS_TOKEN_LIST_BASE_H
#define EXS_TOKEN_LIST_BASE_H

#include <memory>
#include <snt/exs/exceptions.h>
#include <snt/exs/token.h>

namespace snt::exs {

    /** Common storage and operations for EXS token lists. */
    class TokenListBase {
      public:
        virtual Token get_left() = 0;
        virtual Token get_right() = 0;
        virtual void put_left(Token t) = 0;
        virtual void put_right(Token t) = 0;
        /** Own a newly created result atom. Existing token-list implementations may override this. */
        virtual Token make_atom(std::unique_ptr<AtomGrand>) {
            throw MissingException("Token list cannot own a new result atom", __FILE__, __LINE__);
        }
        virtual void print(bool details = false) = 0;
    };

} // namespace snt::exs

#endif // EXS_TOKEN_LIST_BASE_H
