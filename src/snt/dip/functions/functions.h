#ifndef SNT_DIP_DEFAULT_FUNCTIONS_H
#define SNT_DIP_DEFAULT_FUNCTIONS_H

#include <snt/dip/lists/list_functions.h>
#include <string>

namespace snt::dip {

    /// Register one explicitly requested module available in this native build.
    void register_function_module(FunctionList& functions, const std::string& module);

#ifdef SNT_DIP_ENABLE_MAT
    void register_mat_functions(FunctionList& functions);
#endif

} // namespace snt::dip

#endif
