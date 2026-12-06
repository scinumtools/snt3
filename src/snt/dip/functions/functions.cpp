#include "functions.h"

#include <stdexcept>
#include <string>

namespace snt::dip {

    void register_function_module([[maybe_unused]] FunctionList& functions, const std::string& module) {
        if (module == "materials") {
#ifdef SNT_DIP_ENABLE_MAT
            register_mat_functions(functions);
            return;
#else
            throw std::invalid_argument("Function module `materials` is unavailable in this build; enable ENABLE_MAT.");
#endif
        }
        throw std::invalid_argument("Unknown DIPL function module: `" + module + "`.");
    }

} // namespace snt::dip
