#include <snt/val/values.h>

namespace snt::val {

    template class BaseArrayValue<int8_t>;
    template class BaseArrayValue<uint8_t>;
    template class BaseArrayValue<int64_t>;
    template class BaseArrayValue<uint64_t>;
    template class BaseArrayValue<double>;
    template class BaseArrayValue<long double>;
    template class BaseArrayValue<std::string>;

    template class ArrayValue<int8_t>;
    template class ArrayValue<uint8_t>;
    template class ArrayValue<int64_t>;
    template class ArrayValue<uint64_t>;
    template class ArrayValue<double>;
    template class ArrayValue<long double>;

} // namespace snt::val
