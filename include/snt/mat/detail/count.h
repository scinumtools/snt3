#ifndef SNT_MAT_DETAIL_COUNT_H
#define SNT_MAT_DETAIL_COUNT_H

#include <limits>
#include <snt/mat/exceptions.h>

namespace snt::mat::detail {

    inline void require_count(bool valid) {
        if (!valid)
            throw mat::SyntaxException(
                "Invalid stoichiometric count",
                "Atom counts must be non-negative integers within the supported int range.",
                "Use smaller non-negative counts; arithmetic must not overflow.",
                __FILE__,
                __LINE__
            );
    }

    inline int add_count(int left, int right) {
        require_count(left >= 0 && right >= 0);
        require_count(left <= std::numeric_limits<int>::max() - right);
        return left + right;
    }

    inline int multiply_count(int left, int right) {
        require_count(left >= 0 && right >= 0);
        require_count(right == 0 || left <= std::numeric_limits<int>::max() / right);
        return left * right;
    }

} // namespace snt::mat::detail

#endif
