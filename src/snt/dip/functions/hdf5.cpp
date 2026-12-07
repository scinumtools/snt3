#include "../hdf5/io_private.h"
#include "functions.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <hdf5.h>
#include <memory>
#include <snt/core/datatypes.h>
#include <snt/core/path.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/functions/hdf5.h>
#include <snt/val/values.h>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace snt::dip {
    namespace {
        using hdf5::detail::check;
        using hdf5::detail::checked_product;
        using hdf5::detail::checked_size;
        using hdf5::detail::Id;
        constexpr std::size_t byte_limit = 256 * 1024 * 1024;

        struct ErrorScope {
            H5E_auto2_t handler = nullptr;
            void* context = nullptr;
            ErrorScope() {
                check(H5Eget_auto2(H5E_DEFAULT, &handler, &context), "Cannot inspect HDF5 error handler");
                check(H5Eset_auto2(H5E_DEFAULT, nullptr, nullptr), "Cannot scope HDF5 errors");
            }
            ~ErrorScope() { H5Eset_auto2(H5E_DEFAULT, handler, context); }
        };

        std::string string_argument(const FunctionArguments& args, std::size_t index) {
            const auto& node = args.at(index);
            const auto* value = dynamic_cast<const val::ArrayValue<std::string>*>(node->value.get());
            if (!value || value->get_size() != 1 || !node->dimension.empty() || node->units)
                throw std::invalid_argument("Arguments must be scalar strings without units");
            auto text = value->get_value(0);
            if (text.empty() || text.find('\0') != std::string::npos)
                throw std::invalid_argument("Arguments must be nonempty strings without NUL bytes");
            return text;
        }

        std::pair<std::string, std::string> attribute_selector(const std::string& selector) {
            std::string object, attribute;
            bool separated = false;
            for (std::size_t i = 0; i < selector.size(); ++i) {
                if (selector[i] == '@' && i + 1 < selector.size() && selector[i + 1] == '@') {
                    (separated ? attribute : object) += '@';
                    ++i;
                } else if (selector[i] == '@') {
                    if (separated)
                        throw std::invalid_argument("Escape literal @ as @@ in attribute selectors");
                    separated = true;
                } else {
                    (separated ? attribute : object) += selector[i];
                }
            }
            if (!separated || object.empty() || object.front() != '/' || attribute.empty())
                throw std::invalid_argument("Attribute selectors use /object/path@attribute (root: /@attribute)");
            return {object, attribute};
        }

        struct Input {
            hid_t object;
            bool attribute;
            void read(hid_t type, void* buffer) const {
                check(
                    attribute ? H5Aread(object, type, buffer)
                              : H5Dread(object, type, H5S_ALL, H5S_ALL, H5P_DEFAULT, buffer),
                    "Cannot read HDF5 data"
                );
            }
        };

        template <class T, class Stored>
        val::BaseValue::PointerType numbers(
            const Input& input,
            hid_t memory_type,
            core::DataType dtype,
            const val::Array::ShapeType& shape,
            std::size_t count
        ) {
            if (checked_product(count, sizeof(T), "HDF5 numeric bytes") > byte_limit ||
                checked_product(count, sizeof(Stored), "HDF5 stored numeric bytes") > byte_limit)
                throw std::runtime_error("HDF5 value exceeds the 256 MiB reader limit");
            std::vector<T> values(count);
            if (count)
                input.read(memory_type, values.data());
            if constexpr (std::is_same_v<T, Stored>) {
                return std::make_unique<val::ArrayValue<Stored>>(std::move(values), shape, dtype);
            } else {
                std::vector<Stored> stored(values.begin(), values.end());
                return std::make_unique<val::ArrayValue<Stored>>(std::move(stored), shape, dtype);
            }
        }

        val::BaseValue::PointerType strings(
            const Input& input, hid_t type, hid_t space, const val::Array::ShapeType& shape, std::size_t count
        ) {
            std::vector<std::string> values;
            values.reserve(count);
            const auto variable = H5Tis_variable_str(type);
            if (variable < 0)
                throw std::runtime_error("Cannot inspect HDF5 string type");
            if (variable) {
                std::vector<char*> buffer(count, nullptr);
                struct Reclaim {
                    hid_t type, space;
                    std::vector<char*>& buffer;
                    ~Reclaim() {
                        if (!buffer.empty())
                            H5Dvlen_reclaim(type, space, H5P_DEFAULT, buffer.data());
                    }
                } reclaim{type, space, buffer};
                if (count)
                    input.read(type, buffer.data());
                std::size_t bytes = 0;
                for (const auto* text : buffer) {
                    const auto size = text ? std::strlen(text) : 0;
                    if (size > byte_limit - bytes)
                        throw std::runtime_error("HDF5 strings exceed the 256 MiB reader limit");
                    bytes += size;
                    values.emplace_back(text ? text : "");
                }
            } else {
                const auto width = H5Tget_size(type);
                const auto bytes = checked_product(count, width, "HDF5 string bytes");
                if (!width || bytes > byte_limit)
                    throw std::runtime_error("Invalid or oversized fixed-width HDF5 strings");
                std::vector<char> buffer(bytes);
                if (count)
                    input.read(type, buffer.data());
                const auto padding = H5Tget_strpad(type);
                for (std::size_t i = 0; i < count; ++i) {
                    const char* text = buffer.data() + i * width;
                    std::size_t length = 0;
                    while (length < width && text[length] != '\0')
                        ++length;
                    if (padding == H5T_STR_SPACEPAD)
                        while (length && text[length - 1] == ' ')
                            --length;
                    values.emplace_back(text, length);
                }
            }
            return std::make_unique<val::ArrayValue<std::string>>(std::move(values), shape, core::DataType::String);
        }

        val::BaseValue::PointerType read_value(const Input& input) {
            Id space(
                input.attribute ? H5Aget_space(input.object) : H5Dget_space(input.object),
                H5Sclose,
                "Cannot inspect HDF5 dataspace"
            );
            if (H5Sget_simple_extent_type(space) == H5S_NULL)
                throw std::runtime_error("Null HDF5 dataspaces have no readable value");
            const int rank = H5Sget_simple_extent_ndims(space);
            if (rank < 0)
                throw std::runtime_error("Cannot inspect HDF5 rank");
            std::vector<hsize_t> dimensions(static_cast<std::size_t>(rank));
            if (rank)
                check(H5Sget_simple_extent_dims(space, dimensions.data(), nullptr), "Cannot read HDF5 shape");
            val::Array::ShapeType shape;
            std::size_t count = 1;
            for (const auto dimension : dimensions) {
                const auto extent = checked_size(dimension, "HDF5 dimension");
                shape.push_back(extent);
                count = checked_product(count, extent, "HDF5 elements");
            }
            if (shape.empty())
                shape = {1};
            if (count > byte_limit / sizeof(std::string))
                throw std::runtime_error("HDF5 value exceeds the reader element limit");
            Id type(
                input.attribute ? H5Aget_type(input.object) : H5Dget_type(input.object),
                H5Tclose,
                "Cannot inspect HDF5 datatype"
            );
            const auto kind = H5Tget_class(type);
            if (kind == H5T_STRING)
                return strings(input, type, space, shape, count);
            const auto width = H5Tget_size(type);
            if (kind == H5T_ENUM && width == 1 && H5Tget_nmembers(type) == 2) {
                uint8_t zero = 255, one = 255;
                if (H5Tenum_valueof(type, "FALSE", &zero) >= 0 && H5Tenum_valueof(type, "TRUE", &one) >= 0 &&
                    zero == 0 && one == 1) {
                    auto result = numbers<uint8_t, uint8_t>(input, type, core::DataType::Boolean, shape, count);
                    for (const auto value : static_cast<val::ArrayValue<uint8_t>*>(result.get())->get_values())
                        if (value > 1)
                            throw std::runtime_error("Invalid HDF5 boolean value");
                    return result;
                }
            }
            if (kind == H5T_INTEGER && H5Tget_precision(type) == width * 8 && H5Tget_offset(type) == 0) {
                const auto sign = H5Tget_sign(type);
                if (sign != H5T_SGN_NONE && sign != H5T_SGN_2)
                    throw std::runtime_error("Cannot inspect HDF5 integer sign");
                const bool unsigned_type = sign == H5T_SGN_NONE;
#define SNT_HDF5_INTEGER(BITS)                                                                                         \
    if (width == BITS / 8) {                                                                                           \
        if (unsigned_type)                                                                                             \
            return numbers<uint##BITS##_t, uint64_t>(                                                                  \
                input, H5T_NATIVE_UINT##BITS, core::DataType::Integer##BITS##_U, shape, count                          \
            );                                                                                                         \
        return numbers<int##BITS##_t, int64_t>(                                                                        \
            input, H5T_NATIVE_INT##BITS, core::DataType::Integer##BITS, shape, count                                   \
        );                                                                                                             \
    }
                SNT_HDF5_INTEGER(8)
                SNT_HDF5_INTEGER(16)
                SNT_HDF5_INTEGER(32)
                SNT_HDF5_INTEGER(64)
#undef SNT_HDF5_INTEGER
            }
            if (kind == H5T_FLOAT) {
                if (H5Tequal(type, H5T_IEEE_F32LE) > 0 || H5Tequal(type, H5T_IEEE_F32BE) > 0)
                    return numbers<float, double>(input, H5T_NATIVE_FLOAT, core::DataType::Float32, shape, count);
                if (H5Tequal(type, H5T_IEEE_F64LE) > 0 || H5Tequal(type, H5T_IEEE_F64BE) > 0)
                    return numbers<double, double>(input, H5T_NATIVE_DOUBLE, core::DataType::Float64, shape, count);
            }
            throw std::runtime_error(
                "Unsupported HDF5 value type (expected primitive numeric, boolean, or string data)"
            );
        }

        ValueNodeData read(const FunctionArguments& args, bool attribute) {
            std::string filename, selector;
            try {
                if (args.size() != 2)
                    throw std::invalid_argument("Expected filename and selector arguments");
                filename = string_argument(args, 0);
                selector = string_argument(args, 1);
                if (selector.front() != '/')
                    throw std::invalid_argument("Use an absolute HDF5 object path beginning with /");
                ErrorScope errors;
                const auto path = core::path_from_utf8(filename);
                Id file(
                    H5Fopen(core::path_to_utf8(path).c_str(), H5F_ACC_RDONLY, H5P_DEFAULT),
                    H5Fclose,
                    "Cannot open HDF5 file for reading"
                );
                if (attribute) {
                    const auto names = attribute_selector(selector);
                    Id object(H5Oopen(file, names.first.c_str(), H5P_DEFAULT), H5Oclose, "Cannot open attribute owner");
                    Id value(
                        H5Aopen(object, names.second.c_str(), H5P_DEFAULT), H5Aclose, "Cannot open HDF5 attribute"
                    );
                    return {read_value({value, true}), std::nullopt};
                }
                Id value(H5Dopen2(file, selector.c_str(), H5P_DEFAULT), H5Dclose, "Cannot open HDF5 dataset");
                return {read_value({value, false}), std::nullopt};
            } catch (const std::exception& error) {
                throw EnvironmentException(
                    "Cannot read HDF5 function value",
                    std::string(attribute ? "hdf5_attribute" : "hdf5_dataset") + "(`" + filename + "`, `" + selector +
                        "`): " + error.what(),
                    "Check the file, selector, and supported value type.",
                    __FILE__,
                    __LINE__
                );
            }
        }

        void register_hdf5_functions(FunctionList& functions) {
            functions.append_value(
                "hdf5_dataset",
                [](const Environment&, const FunctionArguments& args) { return read(args, false); },
                "SNT_HDF5"
            );
            functions.append_value(
                "hdf5_attribute",
                [](const Environment&, const FunctionArguments& args) { return read(args, true); },
                "SNT_HDF5"
            );
        }
    } // namespace

    void hdf5::enable_function_module() {
        register_function_module_provider("hdf5", register_hdf5_functions);
    }
} // namespace snt::dip

extern "C" void snt_dip_hdf5_function_module() {
    snt::dip::hdf5::enable_function_module();
}

namespace {
    // A linked adapter advertises its collection; opening files still needs an explicit load.
    const bool registered = (snt_dip_hdf5_function_module(), true);
} // namespace
