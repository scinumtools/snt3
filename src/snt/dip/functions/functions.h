#ifndef SNT_DIP_DEFAULT_FUNCTIONS_H
#define SNT_DIP_DEFAULT_FUNCTIONS_H

#include <snt/dip/lists/list_functions.h>

namespace snt::dip {

    /// Install the default DIPL functions available in this native build.
    void register_default_functions(FunctionList& functions);

#ifdef SNT_DIP_ENABLE_MAT
    void register_mat_functions(FunctionList& functions);
#endif

} // namespace snt::dip

#endif
