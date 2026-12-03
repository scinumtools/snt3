#include "functions.h"

namespace snt::dip {

    void register_default_functions([[maybe_unused]] FunctionList& functions) {
#ifdef SNT_DIP_ENABLE_MAT
        register_mat_functions(functions);
#endif
    }

} // namespace snt::dip
