#include "../hdf5/io_private.h"
#include "../input/utf8.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <snt/core/path.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip::pattern {
    namespace {
        using hdf5::detail::check;
        using hdf5::detail::Id;
        namespace fs = std::filesystem;

        struct Budget {
            const Options& options;
            std::size_t objects = 0;
            std::size_t bytes = 0;
            void object(const std::string& path) {
                if (++objects > options.max_objects)
                    throw std::runtime_error(path + ": pattern exceeds max_objects");
                add(path.size());
            }
            void add(std::size_t size) {
                if (size > options.max_bytes - bytes)
                    throw std::runtime_error("Pattern exceeds max_bytes");
                bytes += size;
            }
            void allocation(std::size_t count, std::size_t width) {
                if (width && count > (options.max_bytes - bytes) / width)
                    throw std::runtime_error("Pattern read exceeds max_bytes");
                add(count * width);
            }
        };

        bool has(hid_t object, const char* name) {
            const auto result = H5Aexists(object, name);
            if (result < 0)
                throw std::runtime_error("Cannot inspect HDF5 attributes");
            return result > 0;
        }

        std::vector<std::uint64_t> shape(hid_t space) {
            if (H5Sget_simple_extent_type(space) == H5S_NULL)
                throw std::runtime_error("Null dataspaces are outside the supported data pattern profiles");
            const auto rank = H5Sget_simple_extent_ndims(space);
            if (rank < 0 || rank > 32)
                throw std::runtime_error("Unsupported HDF5 dataspace rank");
            if (!rank)
                return {};
            std::vector<hsize_t> dimensions(static_cast<std::size_t>(rank));
            if (H5Sget_simple_extent_dims(space, dimensions.data(), nullptr) < 0)
                throw std::runtime_error("Cannot read HDF5 dimensions");
            return {dimensions.begin(), dimensions.end()};
        }

        std::size_t elements(const std::vector<std::uint64_t>& dimensions, std::size_t limit) {
            if (std::find(dimensions.begin(), dimensions.end(), 0) != dimensions.end())
                return 0;
            std::size_t result = 1;
            for (const auto extent : dimensions) {
                if (extent > limit / result)
                    throw std::runtime_error("Payload exceeds the configured value limit");
                result *= static_cast<std::size_t>(extent);
            }
            if (result > limit)
                throw std::runtime_error("Payload exceeds the configured value limit");
            return result;
        }

        std::string dtype(hid_t type) {
            const auto kind = H5Tget_class(type);
            const auto width = H5Tget_size(type);
            if (kind == H5T_STRING)
                return "str";
            if (kind == H5T_INTEGER && (width == 1 || width == 2 || width == 4 || width == 8) &&
                H5Tget_precision(type) == width * 8 && H5Tget_offset(type) == 0)
                return std::string(H5Tget_sign(type) == H5T_SGN_NONE ? "uint" : "int") + std::to_string(width * 8);
            if (kind == H5T_FLOAT) {
                if (H5Tequal(type, H5T_IEEE_F32LE) > 0 || H5Tequal(type, H5T_IEEE_F32BE) > 0)
                    return "float32";
                if (H5Tequal(type, H5T_IEEE_F64LE) > 0 || H5Tequal(type, H5T_IEEE_F64BE) > 0)
                    return "float64";
            }
            // HDF5 represents booleans as a two-member enum, including h5py's bool dtype.
            if (kind == H5T_ENUM && width == 1 && H5Tget_nmembers(type) == 2) {
                unsigned char zero = 2, one = 2;
                if (H5Tenum_valueof(type, "FALSE", &zero) >= 0 && H5Tenum_valueof(type, "TRUE", &one) >= 0 &&
                    zero == 0 && one == 1)
                    return "bool";
            }
            throw std::runtime_error("Unsupported primitive datatype in data patterns");
        }

        Datatype datatype(hid_t type, Budget& budget, std::size_t depth = 0) {
            if (depth > budget.options.max_depth || depth > 64)
                throw std::runtime_error("Datatype nesting exceeds max_depth");
            budget.object("datatype");
            Datatype result;
            const auto kind = H5Tget_class(type);
            if (kind == H5T_COMPOUND) {
                result.kind = "compound";
                const auto count = H5Tget_nmembers(type);
                if (count <= 0 || static_cast<std::size_t>(count) > budget.options.max_objects - budget.objects)
                    throw std::runtime_error("Invalid or oversized compound member count");
                budget.allocation(static_cast<std::size_t>(count), sizeof(Datatype));
                for (unsigned i = 0; i < static_cast<unsigned>(count); ++i) {
                    std::unique_ptr<char, decltype(&H5free_memory)> name(H5Tget_member_name(type, i), &H5free_memory);
                    if (!name)
                        throw std::runtime_error("Cannot read compound member name");
                    budget.add(std::strlen(name.get()) + 1);
                    Id member(H5Tget_member_type(type, i), H5Tclose, "Cannot open compound member type");
                    auto child = datatype(member, budget, depth + 1);
                    child.name = name.get();
                    result.members.push_back(std::move(child));
                }
            } else if (kind == H5T_VLEN || kind == H5T_ARRAY) {
                result.kind = kind == H5T_VLEN ? "vlen" : "array";
                if (kind == H5T_ARRAY) {
                    const auto rank = H5Tget_array_ndims(type);
                    if (rank <= 0 || rank > 32)
                        throw std::runtime_error("Invalid fixed-array datatype rank");
                    std::vector<hsize_t> extents(static_cast<std::size_t>(rank));
                    if (H5Tget_array_dims2(type, extents.data()) < 0)
                        throw std::runtime_error("Cannot read fixed-array datatype shape");
                    result.shape.assign(extents.begin(), extents.end());
                }
                budget.allocation(1, sizeof(Datatype));
                Id element(H5Tget_super(type), H5Tclose, "Cannot open array element type");
                result.element = std::make_shared<Datatype>(datatype(element, budget, depth + 1));
            } else
                result.kind = dtype(type);
            return result;
        }

        void read(hid_t object, bool attribute, hid_t type, void* output) {
            check(
                attribute ? H5Aread(object, type, output)
                          : H5Dread(object, type, H5S_ALL, H5S_ALL, H5P_DEFAULT, output),
                "Cannot read pattern values"
            );
        }

        template <class T>
        std::vector<Value> numbers(hid_t object, bool attribute, hid_t type, std::size_t count, Budget& budget) {
            budget.allocation(count, sizeof(T) + sizeof(Value));
            std::vector<T> buffer(count);
            read(object, attribute, type, buffer.data());
            std::vector<Value> result;
            result.reserve(count);
            for (const auto value : buffer)
                result.emplace_back(value);
            return result;
        }

        struct Reclaim {
            hid_t type, space;
            void* buffer;
            Reclaim(hid_t type, hid_t space, void* buffer) : type(type), space(space), buffer(buffer) {}
            Reclaim(const Reclaim&) = delete;
            Reclaim& operator=(const Reclaim&) = delete;
            Reclaim(Reclaim&& other) noexcept : type(other.type), space(other.space), buffer(other.buffer) {
                other.buffer = nullptr;
            }
            ~Reclaim() {
                if (buffer)
                    H5Dvlen_reclaim(type, space, H5P_DEFAULT, buffer);
            }
        };

        std::vector<Value> values(
            hid_t object,
            bool attribute,
            hid_t type,
            hid_t space,
            const std::string& datatype,
            std::size_t count,
            Budget& budget
        ) {
            if (datatype == "str") {
                budget.allocation(count, sizeof(Value));
                std::vector<Value> result;
                result.reserve(count);
                const auto variable = H5Tis_variable_str(type);
                if (variable < 0)
                    throw std::runtime_error("Cannot inspect string datatype");
                if (variable) {
                    budget.allocation(count, sizeof(char*));
                    if (!attribute) {
                        hsize_t size = 0;
                        check(H5Dvlen_get_buf_size(object, type, space, &size), "Cannot size string payload");
                        if (size > budget.options.max_bytes - budget.bytes)
                            throw std::runtime_error("String payload exceeds max_bytes");
                    }
                    std::vector<char*> buffer(count, nullptr);
                    Reclaim reclaim{type, space, buffer.data()};
                    read(object, attribute, type, buffer.data());
                    for (const auto value : buffer) {
                        std::string text = value ? value : "";
                        budget.add(text.size());
                        if (!valid_utf8(text))
                            throw std::runtime_error("String payload is not UTF-8");
                        result.emplace_back(std::move(text));
                    }
                } else {
                    const auto width = H5Tget_size(type);
                    if (!width)
                        throw std::runtime_error("Invalid string width");
                    budget.allocation(count, width);
                    std::vector<char> buffer(count * width);
                    read(object, attribute, type, buffer.data());
                    const auto padding = H5Tget_strpad(type);
                    for (std::size_t i = 0; i < count; ++i) {
                        std::string text(buffer.data() + i * width, width);
                        if (padding == H5T_STR_SPACEPAD) {
                            while (!text.empty() && text.back() == ' ')
                                text.pop_back();
                        } else {
                            const auto end = text.find('\0');
                            if (end != std::string::npos)
                                text.resize(end);
                        }
                        if (!valid_utf8(text))
                            throw std::runtime_error("String payload is not UTF-8");
                        result.emplace_back(std::move(text));
                    }
                }
                return result;
            }
            if (datatype == "float32")
                return numbers<float>(object, attribute, H5T_NATIVE_FLOAT, count, budget);
            if (datatype == "float64")
                return numbers<double>(object, attribute, H5T_NATIVE_DOUBLE, count, budget);
            if (datatype == "bool") {
                budget.allocation(count, 1 + sizeof(Value));
                std::vector<unsigned char> buffer(count);
                read(object, attribute, type, buffer.data());
                std::vector<Value> result;
                result.reserve(count);
                for (auto value : buffer)
                    result.emplace_back(value != 0);
                return result;
            }
            if (datatype.rfind("uint", 0) == 0)
                return numbers<std::uint64_t>(object, attribute, H5T_NATIVE_UINT64, count, budget);
            return numbers<std::int64_t>(object, attribute, H5T_NATIVE_INT64, count, budget);
        }

        bool unsupported_vlen(hid_t type, Budget& budget, std::size_t depth = 0) {
            if (depth > budget.options.max_depth || depth > 64)
                throw std::runtime_error("Datatype nesting exceeds max_depth");
            const auto kind = H5Tget_class(type);
            if (kind == H5T_VLEN)
                return H5Tis_variable_str(type) <= 0;
            if (kind == H5T_ARRAY) {
                Id element(H5Tget_super(type), H5Tclose, "Cannot inspect fixed-array element type");
                return unsupported_vlen(element, budget, depth + 1);
            }
            if (kind == H5T_COMPOUND) {
                const auto members = H5Tget_nmembers(type);
                if (members <= 0)
                    throw std::runtime_error("Invalid compound datatype");
                for (unsigned i = 0; i < static_cast<unsigned>(members); ++i) {
                    Id member(H5Tget_member_type(type, i), H5Tclose, "Cannot inspect compound member type");
                    if (unsupported_vlen(member, budget, depth + 1))
                        return true;
                }
            }
            return false;
        }

        bool needs_reclaim(hid_t type, Budget& budget, std::size_t depth = 0) {
            if (depth > budget.options.max_depth || depth > 64)
                throw std::runtime_error("Datatype nesting exceeds max_depth");
            const auto kind = H5Tget_class(type);
            if (kind == H5T_VLEN)
                return true;
            if (kind == H5T_STRING)
                return H5Tis_variable_str(type) > 0;
            if (kind == H5T_ARRAY) {
                Id element(H5Tget_super(type), H5Tclose, "Cannot inspect fixed-array element type");
                return needs_reclaim(element, budget, depth + 1);
            }
            if (kind == H5T_COMPOUND) {
                const auto members = H5Tget_nmembers(type);
                if (members <= 0)
                    throw std::runtime_error("Invalid compound datatype");
                for (unsigned i = 0; i < static_cast<unsigned>(members); ++i) {
                    Id member(H5Tget_member_type(type, i), H5Tclose, "Cannot inspect compound member type");
                    if (needs_reclaim(member, budget, depth + 1))
                        return true;
                }
            }
            return false;
        }

        std::size_t product(const std::vector<std::uint64_t>& dimensions, Budget& budget) {
            if (std::find(dimensions.begin(), dimensions.end(), 0) != dimensions.end())
                return 0;
            std::size_t result = 1;
            for (const auto extent : dimensions) {
                if (extent > (std::numeric_limits<std::size_t>::max)() / result)
                    throw std::runtime_error("Payload shape exceeds this platform's size limit");
                result *= static_cast<std::size_t>(extent);
            }
            budget.allocation(result, sizeof(ComplexValue));
            return result;
        }

        ComplexValue decode_complex(
            const unsigned char* base, hid_t type, const Datatype& layout, Budget& budget, std::size_t depth
        ) {
            if (depth > budget.options.max_depth || depth > 64)
                throw std::runtime_error("Payload nesting exceeds max_depth");
            if (layout.kind == "str") {
                const auto width = H5Tget_size(type);
                if (!width)
                    throw std::runtime_error("Invalid string datatype width");
                std::string text;
                if (H5Tis_variable_str(type) > 0) {
                    const auto value = *reinterpret_cast<char* const*>(base);
                    text = value ? value : "";
                } else {
                    text.assign(reinterpret_cast<const char*>(base), width);
                    if (H5Tget_strpad(type) == H5T_STR_SPACEPAD) {
                        while (!text.empty() && text.back() == ' ')
                            text.pop_back();
                    } else {
                        const auto end = text.find('\0');
                        if (end != std::string::npos)
                            text.resize(end);
                    }
                }
                budget.add(text.size());
                if (!valid_utf8(text))
                    throw std::runtime_error("String payload is not UTF-8");
                return Value(std::move(text));
            }
            if (layout.kind == "bool") {
                unsigned char value = 0;
                std::memcpy(&value, base, std::min<std::size_t>(H5Tget_size(type), sizeof(value)));
                return Value(value != 0);
            }
            if (layout.kind == "float32") {
                float value = 0;
                std::memcpy(&value, base, sizeof(value));
                return Value(value);
            }
            if (layout.kind == "float64") {
                double value = 0;
                std::memcpy(&value, base, sizeof(value));
                return Value(value);
            }
            if (layout.kind.rfind("uint", 0) == 0 || layout.kind.rfind("int", 0) == 0) {
                const auto width = H5Tget_size(type);
                if (!width || width > sizeof(std::uint64_t))
                    throw std::runtime_error("Unsupported integer payload width");
                std::uint64_t value = 0;
                std::memcpy(&value, base, width);
                if (layout.kind.rfind("uint", 0) == 0)
                    return Value(value);
                if (width < sizeof(std::uint64_t) && (value & (std::uint64_t{1} << (width * 8 - 1))))
                    value |= ~((std::uint64_t{1} << (width * 8)) - 1);
                return Value(static_cast<std::int64_t>(value));
            }
            if (layout.kind == "compound") {
                if (H5Tget_nmembers(type) != static_cast<int>(layout.members.size()))
                    throw std::runtime_error("Compound payload member count differs from its layout");
                ComplexValue::Sequence result;
                result.reserve(layout.members.size());
                for (std::size_t i = 0; i < layout.members.size(); ++i) {
                    Id member(
                        H5Tget_member_type(type, static_cast<unsigned>(i)), H5Tclose, "Cannot read compound member type"
                    );
                    const auto offset = H5Tget_member_offset(type, static_cast<unsigned>(i));
                    if (offset > H5Tget_size(type) || H5Tget_size(member) > H5Tget_size(type) - offset)
                        throw std::runtime_error("Compound payload member offset is out of range");
                    result.push_back(decode_complex(base + offset, member, layout.members[i], budget, depth + 1));
                }
                return ComplexValue(std::move(result));
            }
            if (layout.kind == "array") {
                if (!layout.element)
                    throw std::runtime_error("Fixed-array payload is missing its element type");
                const auto rank = H5Tget_array_ndims(type);
                if (rank <= 0 || static_cast<std::size_t>(rank) != layout.shape.size())
                    throw std::runtime_error("Fixed-array payload rank differs from its layout");
                std::vector<hsize_t> dimensions(static_cast<std::size_t>(rank));
                if (H5Tget_array_dims2(type, dimensions.data()) < 0)
                    throw std::runtime_error("Cannot read fixed-array payload shape");
                for (std::size_t i = 0; i < layout.shape.size(); ++i)
                    if (dimensions[i] != layout.shape[i])
                        throw std::runtime_error("Fixed-array payload shape differs from its layout");
                const auto count = product(layout.shape, budget);
                Id element(H5Tget_super(type), H5Tclose, "Cannot read fixed-array element type");
                const auto width = H5Tget_size(element);
                if (!width)
                    throw std::runtime_error("Invalid fixed-array element width");
                ComplexValue::Sequence result;
                result.reserve(count);
                for (std::size_t i = 0; i < count; ++i)
                    result.push_back(decode_complex(base + i * width, element, *layout.element, budget, depth + 1));
                return ComplexValue(std::move(result));
            }
            if (layout.kind == "vlen")
                throw std::runtime_error(
                    "Variable-length datatype payload extraction is not supported; "
                    "omit --include-values for metadata-only extraction"
                );
            throw std::runtime_error("Unsupported complex payload datatype: " + layout.kind);
        }

        std::vector<ComplexValue> complex_values(
            hid_t object,
            bool attribute,
            hid_t type,
            hid_t space,
            const Datatype& layout,
            std::size_t count,
            Budget& budget
        ) {
            if (unsupported_vlen(type, budget))
                throw std::runtime_error(
                    "Variable-length datatype payload extraction is not supported; "
                    "omit --include-values for metadata-only extraction"
                );
            Id memory(H5Tget_native_type(type, H5T_DIR_ASCEND), H5Tclose, "Cannot create native payload datatype");
            const auto width = H5Tget_size(memory);
            if (!width)
                throw std::runtime_error("Invalid payload datatype width");
            budget.allocation(count, width);
            std::vector<unsigned char> buffer(count * width);
            const auto reclaim = needs_reclaim(memory, budget);
            std::unique_ptr<Reclaim> cleanup;
            if (reclaim)
                cleanup = std::make_unique<Reclaim>(memory, space, buffer.data());
            read(object, attribute, memory, buffer.data());
            std::vector<ComplexValue> result;
            result.reserve(count);
            for (std::size_t i = 0; i < count; ++i)
                result.push_back(decode_complex(buffer.data() + i * width, memory, layout, budget, 0));
            return result;
        }

        Field field(hid_t object, bool attribute, const std::string& name, const Options& options, Budget& budget) {
            Id space(attribute ? H5Aget_space(object) : H5Dget_space(object), H5Sclose, "Cannot open dataspace");
            Id type(attribute ? H5Aget_type(object) : H5Dget_type(object), H5Tclose, "Cannot open datatype");
            Field result;
            result.name = name;
            result.shape = shape(space);
            const auto kind = H5Tget_class(type);
            if (kind == H5T_COMPOUND || kind == H5T_VLEN || kind == H5T_ARRAY) {
                result.layout = datatype(type, budget);
                result.dtype = result.layout->kind;
            } else
                result.dtype = dtype(type);
            if (attribute ? options.include_attribute_values : options.include_dataset_values) {
                const auto count =
                    elements(result.shape, attribute ? options.max_attribute_values : options.max_dataset_values);
                if (count) {
                    if (result.layout) {
                        // Attributes are included by default, so unsupported variable-length
                        // attributes keep their type metadata without making extraction fail.
                        if (!attribute || !unsupported_vlen(type, budget))
                            result.complex_values =
                                complex_values(object, attribute, type, space, *result.layout, count, budget);
                    } else
                        result.values = values(object, attribute, type, space, result.dtype, count, budget);
                }
            }
            return result;
        }

        bool internal_attribute(const std::string& name) {
            // Dimension scales are plumbing; the pattern should describe the water, not the pipes.
            return name == "CLASS" || name == "NAME" || name == "DIMENSION_LIST" || name == "REFERENCE_LIST" ||
                   name == "_NCProperties" || name == "_nc3_strict" || name.rfind("_Netcdf4", 0) == 0;
        }

        std::vector<Field> attributes(hid_t object, bool netcdf, const Options& options, Budget& budget) {
            if (!options.include_attributes)
                return {};
            const auto count = H5Aget_num_attrs(object);
            if (count < 0)
                throw std::runtime_error("Cannot enumerate HDF5 attributes");
            if (static_cast<std::size_t>(count) > options.max_objects - budget.objects)
                throw std::runtime_error("Attribute count exceeds max_objects");
            std::vector<Field> result;
            for (unsigned i = 0; i < static_cast<unsigned>(count); ++i) {
                Id attribute(
                    H5Aopen_by_idx(object, ".", H5_INDEX_NAME, H5_ITER_INC, i, H5P_DEFAULT, H5P_DEFAULT),
                    H5Aclose,
                    "Cannot open HDF5 attribute"
                );
                const auto size = H5Aget_name(attribute, 0, nullptr);
                if (size < 0 || static_cast<std::uint64_t>(size) >= options.max_bytes)
                    throw std::runtime_error("Invalid or oversized attribute name");
                budget.add(static_cast<std::size_t>(size) + 1);
                std::vector<char> buffer(static_cast<std::size_t>(size) + 1);
                if (H5Aget_name(attribute, buffer.size(), buffer.data()) < 0)
                    throw std::runtime_error("Cannot read attribute name");
                const std::string name(buffer.data());
                if (netcdf && internal_attribute(name))
                    continue;
                budget.object(name);
                try {
                    if (netcdf) {
                        Id space(H5Aget_space(attribute), H5Sclose, "Cannot inspect NetCDF attribute space");
                        if (H5Sget_simple_extent_type(space) == H5S_NULL) {
                            Id type(H5Aget_type(attribute), H5Tclose, "Cannot inspect NetCDF attribute type");
                            Field value;
                            value.name = name;
                            value.dtype = dtype(type);
                            // NetCDF's empty text attributes may use an HDF5 null dataspace.
                            if (value.dtype == "str") {
                                if (options.include_attribute_values) {
                                    budget.allocation(1, sizeof(Value));
                                    value.values = std::vector<Value>{std::string{}};
                                }
                            } else
                                value.shape = {0};
                            result.push_back(std::move(value));
                            continue;
                        }
                    }
                    auto value = field(attribute, true, name, options, budget);
                    if (netcdf && value.shape == std::vector<std::uint64_t>{1})
                        value.shape.clear();
                    result.push_back(std::move(value));
                } catch (const std::exception& error) {
                    throw std::runtime_error("Attribute " + name + ": " + error.what());
                }
            }
            return result;
        }

        std::string string_attribute(hid_t object, const char* name, Budget& budget);

        bool netcdf_markers(hid_t object, bool cf_conventions, Budget& budget, std::size_t depth) {
            if (has(object, "_Netcdf4Dimid") || has(object, "_Netcdf4Coordinates"))
                return true;
            if (has(object, "CLASS") && string_attribute(object, "CLASS", budget) == "DIMENSION_SCALE") {
                if (cf_conventions)
                    return true;
                if (string_attribute(object, "NAME", budget)
                        .rfind("This is a netCDF dimension but not a netCDF variable.", 0) == 0)
                    return true;
            }
            if ((H5Iget_type(object) != H5I_GROUP && H5Iget_type(object) != H5I_FILE) ||
                depth >= budget.options.max_depth)
                return false;
            H5G_info_t info{};
            check(H5Gget_info(object, &info), "Cannot probe NetCDF group");
            for (hsize_t i = 0; i < info.nlinks; ++i) {
                if (budget.objects >= budget.options.max_objects)
                    return false;
                const auto size =
                    H5Lget_name_by_idx(object, ".", H5_INDEX_NAME, H5_ITER_INC, i, nullptr, 0, H5P_DEFAULT);
                if (size < 0 || static_cast<std::uint64_t>(size) >= budget.options.max_bytes)
                    return false;
                budget.add(static_cast<std::size_t>(size) + 1);
                std::vector<char> name(static_cast<std::size_t>(size) + 1);
                if (H5Lget_name_by_idx(
                        object, ".", H5_INDEX_NAME, H5_ITER_INC, i, name.data(), name.size(), H5P_DEFAULT
                    ) < 0)
                    throw std::runtime_error("Cannot probe NetCDF object name");
                H5L_info_t link{};
                check(H5Lget_info(object, name.data(), &link, H5P_DEFAULT), "Cannot probe NetCDF link");
                if (link.type != H5L_TYPE_HARD)
                    continue;
                budget.object(name.data());
                Id child(H5Oopen(object, name.data(), H5P_DEFAULT), H5Oclose, "Cannot probe NetCDF object");
                if (netcdf_markers(child, cf_conventions, budget, depth + 1))
                    return true;
            }
            return false;
        }

        std::string string_attribute(hid_t object, const char* name, Budget& budget) {
            if (!has(object, name))
                return {};
            Id attribute(H5Aopen(object, name, H5P_DEFAULT), H5Aclose, "Cannot open internal attribute");
            auto options = budget.options;
            options.include_attribute_values = true;
            const auto value = field(attribute, true, name, options, budget);
            if (value.dtype != "str" || !value.values || value.values->size() != 1)
                throw std::runtime_error(std::string("Invalid NetCDF attribute ") + name);
            return std::get<std::string>(value.values->front());
        }

        struct Scale {
            std::vector<std::string> target;
            std::uint64_t size;
            bool unlimited;
            bool hidden;
            std::optional<std::int64_t> id;
        };

        std::vector<std::int64_t> integer_attribute(hid_t object, const char* name, Budget& budget) {
            if (!has(object, name))
                return {};
            Id attribute(H5Aopen(object, name, H5P_DEFAULT), H5Aclose, "Cannot open dimension IDs");
            auto options = budget.options;
            options.include_attribute_values = true;
            auto value = field(attribute, true, name, options, budget);
            if (value.dtype.rfind("int", 0) != 0 || !value.values)
                throw std::runtime_error(std::string("Invalid NetCDF dimension IDs: ") + name);
            std::vector<std::int64_t> result;
            for (const auto& item : *value.values)
                result.push_back(std::get<std::int64_t>(item));
            return result;
        }

        std::vector<std::vector<std::string>> dimension_links(
            hid_t dataset,
            const std::string& path,
            const std::vector<std::uint64_t>& dimensions,
            const std::map<std::string, Scale>& scales,
            Budget& budget
        ) {
            if (dimensions.empty())
                return {};
            if (has(dataset, "DIMENSION_LIST")) {
                Id attribute(H5Aopen(dataset, "DIMENSION_LIST", H5P_DEFAULT), H5Aclose, "Cannot open dimension links");
                Id type(H5Aget_type(attribute), H5Tclose, "Cannot open dimension link type");
                Id space(H5Aget_space(attribute), H5Sclose, "Cannot open dimension link space");
                if (H5Tget_class(type) != H5T_VLEN)
                    throw std::runtime_error("Invalid DIMENSION_LIST datatype");
                Id base(H5Tget_super(type), H5Tclose, "Cannot inspect dimension references");
                if (H5Tequal(base, H5T_STD_REF_OBJ) <= 0 ||
                    H5Sget_simple_extent_npoints(space) != static_cast<hssize_t>(dimensions.size()))
                    throw std::runtime_error("Invalid NetCDF dimension reference array");
                budget.allocation(dimensions.size(), sizeof(hvl_t) + sizeof(hobj_ref_t));
                std::vector<hvl_t> references(dimensions.size(), hvl_t{0, nullptr});
                Reclaim reclaim{type, space, references.data()};
                read(attribute, true, type, references.data());
                std::vector<std::vector<std::string>> result;
                for (const auto& reference : references) {
                    if (reference.len != 1 || !reference.p)
                        throw std::runtime_error("NetCDF requires one dimension scale per axis");
                    const auto size = H5Rget_name(dataset, H5R_OBJECT, reference.p, nullptr, 0);
                    if (size <= 0 || static_cast<std::uint64_t>(size) >= budget.options.max_bytes)
                        throw std::runtime_error("Invalid dimension scale reference");
                    std::vector<char> name(static_cast<std::size_t>(size) + 1);
                    if (H5Rget_name(dataset, H5R_OBJECT, reference.p, name.data(), name.size()) < 0)
                        throw std::runtime_error("Cannot resolve dimension scale reference");
                    const auto found = scales.find(name.data());
                    if (found == scales.end())
                        throw std::runtime_error("Dimension scale is outside the visible group scope");
                    const auto axis = result.size();
                    if (!found->second.unlimited && found->second.size != dimensions[axis])
                        throw std::runtime_error("Variable shape disagrees with its dimension scale");
                    result.push_back(found->second.target);
                }
                return result;
            }
            // Coordinate variables can refer to their own scale without DIMENSION_LIST.
            const auto own = scales.find(path);
            const auto ids = integer_attribute(dataset, "_Netcdf4Coordinates", budget);
            if (ids.empty() && own != scales.end() && dimensions.size() == 1)
                return {own->second.target};
            if (ids.size() != dimensions.size())
                throw std::runtime_error("Variable has no complete NetCDF dimension mapping");
            std::vector<std::vector<std::string>> result;
            for (const auto id : ids) {
                const Scale* selected = nullptr;
                for (const auto& entry : scales) {
                    if (entry.second.id == id && (!selected || entry.second.target.size() > selected->target.size()))
                        selected = &entry.second;
                }
                if (!selected)
                    throw std::runtime_error("Cannot resolve NetCDF dimension ID");
                result.push_back(selected->target);
            }
            return result;
        }

        class Hdf5Reader final : public Reader {
          public:
            explicit Hdf5Reader(bool netcdf) : netcdf_(netcdf) {}
            std::string format() const override { return netcdf_ ? "netcdf4" : "hdf5"; }
            bool accepts(const fs::path& input) const override {
                htri_t result = 0;
                const auto text = core::path_to_utf8(input);
                H5E_BEGIN_TRY {
                    result = H5Fis_hdf5(text.c_str());
                }
                H5E_END_TRY;
                if (result <= 0)
                    return false;
                Id file(H5Fopen(text.c_str(), H5F_ACC_RDONLY, H5P_DEFAULT), H5Fclose, "Cannot open HDF5 input");
                if (!netcdf_ || has(file, "_NCProperties") || has(file, "_nc3_strict"))
                    return true;
                const Options options;
                Budget budget{options};
                const auto conventions = string_attribute(file, "Conventions", budget);
                return netcdf_markers(file, conventions.find("CF-") != std::string::npos, budget, 0);
            }
            Pattern extract(const fs::path& input, const Options& options) const override {
                Id file(
                    H5Fopen(core::path_to_utf8(input).c_str(), H5F_ACC_RDONLY, H5P_DEFAULT),
                    H5Fclose,
                    "Cannot open HDF5 input"
                );
                Budget budget{options};
                Pattern result;
                result.format = format();
                result.source = input;
                result.options = options;
                // Older HDF5 accepts attribute enumeration on groups, but not file IDs.
                Id root(H5Gopen2(file, "/", H5P_DEFAULT), H5Gclose, "Cannot open HDF5 root group");
                result.root = group(root, {}, {}, budget, 0);
                return result;
            }

          private:
            bool netcdf_;
            Group group(
                hid_t input,
                const std::vector<std::string>& parts,
                std::map<std::string, Scale> scales,
                Budget& budget,
                std::size_t depth
            ) const {
                if (depth > budget.options.max_depth)
                    throw std::runtime_error("Group nesting exceeds max_depth");
                std::string path;
                for (const auto& part : parts)
                    path += '/' + part;
                if (path.empty())
                    path = "/";
                budget.object(path);
                Group result;
                result.name = parts.empty() ? "" : parts.back();
                result.attributes = attributes(input, netcdf_, budget.options, budget);
                H5G_info_t info{};
                check(H5Gget_info(input, &info), "Cannot inspect HDF5 group");
                if (info.nlinks > budget.options.max_objects - budget.objects)
                    throw std::runtime_error(path + ": object count exceeds max_objects");
                std::vector<std::string> groups, datasets;
                for (hsize_t i = 0; i < info.nlinks; ++i) {
                    const auto size =
                        H5Lget_name_by_idx(input, ".", H5_INDEX_NAME, H5_ITER_INC, i, nullptr, 0, H5P_DEFAULT);
                    if (size < 0 || static_cast<std::uint64_t>(size) >= budget.options.max_bytes)
                        throw std::runtime_error("Invalid or oversized HDF5 object name");
                    budget.add(static_cast<std::size_t>(size) + 1);
                    std::vector<char> name(static_cast<std::size_t>(size) + 1);
                    if (H5Lget_name_by_idx(
                            input, ".", H5_INDEX_NAME, H5_ITER_INC, i, name.data(), name.size(), H5P_DEFAULT
                        ) < 0)
                        throw std::runtime_error("Cannot read HDF5 object name");
                    H5L_info_t link{};
                    check(H5Lget_info(input, name.data(), &link, H5P_DEFAULT), "Cannot inspect HDF5 link");
                    if (link.type != H5L_TYPE_HARD)
                        throw std::runtime_error(
                            path + ": soft/external links are outside the supported data pattern profiles"
                        );
#if H5_VERSION_GE(1, 12, 0)
                    H5O_info2_t object{};
                    check(
                        H5Oget_info_by_name3(input, name.data(), &object, H5O_INFO_BASIC, H5P_DEFAULT),
                        "Cannot inspect HDF5 object"
                    );
#elif H5_VERSION_GE(1, 10, 3)
                    H5O_info_t object{};
                    check(
                        H5Oget_info_by_name2(input, name.data(), &object, H5O_INFO_BASIC, H5P_DEFAULT),
                        "Cannot inspect HDF5 object"
                    );
#else
                    H5O_info_t object{};
                    check(H5Oget_info_by_name(input, name.data(), &object, H5P_DEFAULT), "Cannot inspect HDF5 object");
#endif
                    // Type declarations are not datasets; used types are inspected where they occur.
                    if (object.type == H5O_TYPE_NAMED_DATATYPE)
                        continue;
                    if (object.rc > 1)
                        throw std::runtime_error(
                            path + ": hard-link aliases/cycles are outside the supported data pattern profiles"
                        );
                    if (object.type == H5O_TYPE_GROUP)
                        groups.emplace_back(name.data());
                    else if (object.type == H5O_TYPE_DATASET)
                        datasets.emplace_back(name.data());
                    else
                        throw std::runtime_error(path + ": unsupported HDF5 object kind in data patterns");
                }
                if (netcdf_) {
                    for (const auto& name : datasets) {
                        Id dataset(H5Dopen2(input, name.c_str(), H5P_DEFAULT), H5Dclose, "Cannot open NetCDF variable");
                        if (string_attribute(dataset, "CLASS", budget) != "DIMENSION_SCALE")
                            continue;
                        const auto hidden = string_attribute(dataset, "NAME", budget)
                                                .rfind("This is a netCDF dimension but not a netCDF variable.", 0) == 0;
                        Id space(H5Dget_space(dataset), H5Sclose, "Cannot inspect dimension scale");
                        const auto dimensions = shape(space);
                        if (dimensions.empty())
                            throw std::runtime_error("A NetCDF dimension scale must have an extent");
                        std::vector<hsize_t> sizes(dimensions.size()), maxima(dimensions.size());
                        check(
                            H5Sget_simple_extent_dims(space, sizes.data(), maxima.data()),
                            "Cannot inspect dimension limits"
                        );
                        auto target = parts;
                        target.push_back("__dims");
                        target.push_back(name);
                        const auto ids = integer_attribute(dataset, "_Netcdf4Dimid", budget);
                        if (ids.size() > 1)
                            throw std::runtime_error("Invalid NetCDF dimension ID");
                        const auto object_path = path == "/" ? '/' + name : path + '/' + name;
                        scales[object_path] = Scale{
                            target,
                            dimensions[0],
                            maxima[0] == H5S_UNLIMITED,
                            hidden,
                            ids.empty() ? std::nullopt : std::optional<std::int64_t>(ids[0])
                        };
                        if (budget.options.include_dimensions)
                            result.dimensions.push_back(Dimension{name, dimensions[0], maxima[0] == H5S_UNLIMITED});
                    }
                }
                for (const auto& name : datasets) {
                    const auto object_path = path == "/" ? '/' + name : path + '/' + name;
                    budget.object(object_path);
                    if (netcdf_ && scales.count(object_path) && scales.at(object_path).hidden)
                        continue;
                    Id dataset(H5Dopen2(input, name.c_str(), H5P_DEFAULT), H5Dclose, "Cannot open dataset");
                    Dataset value;
                    try {
                        static_cast<Field&>(value) = field(dataset, false, name, budget.options, budget);
                        value.attributes = attributes(dataset, netcdf_, budget.options, budget);
                        if (netcdf_ && budget.options.include_dimensions)
                            value.dimensions = dimension_links(dataset, object_path, value.shape, scales, budget);
                    } catch (const std::exception& error) {
                        throw std::runtime_error(object_path + ": " + error.what());
                    }
                    if (netcdf_ && value.name.rfind("_nc4_non_coord_", 0) == 0)
                        value.name.erase(0, std::strlen("_nc4_non_coord_"));
                    result.datasets.push_back(std::move(value));
                }
                for (const auto& name : groups) {
                    Id child(H5Gopen2(input, name.c_str(), H5P_DEFAULT), H5Gclose, "Cannot open child group");
                    auto child_parts = parts;
                    child_parts.push_back(name);
                    result.groups.push_back(group(child, child_parts, scales, budget, depth + 1));
                }
                return result;
            }
        };
    } // namespace

    Extractor::Extractor(fs::path input) : input_(std::move(input)) {
        readers_.push_back(std::make_shared<Hdf5Reader>(true));
        readers_.push_back(std::make_shared<Hdf5Reader>(false));
    }
    void Extractor::argument_format(std::string format) {
        if (format == "netcdf")
            format = "netcdf4";
        if (format != "auto" && std::none_of(readers_.begin(), readers_.end(), [&](const auto& reader) {
                return reader->format() == format;
            }))
            throw std::invalid_argument("Unsupported pattern format: " + format + ". Available: hdf5, netcdf4.");
        format_ = std::move(format);
    }
    void Extractor::argument_options(Options options) {
        if (!options.max_dataset_values || !options.max_attribute_values || !options.max_objects ||
            !options.max_depth || !options.max_bytes || options.max_depth > 256)
            throw std::invalid_argument("Pattern limits must be positive; max_depth must be at most 256");
        options_ = options;
    }
    void Extractor::argument_reader(std::shared_ptr<const Reader> reader) {
        if (!reader || reader->format().empty() || reader->format() == "auto")
            throw std::invalid_argument("A named pattern reader is required");
        if (std::any_of(readers_.begin(), readers_.end(), [&](const auto& item) {
                return item->format() == reader->format();
            }))
            throw std::invalid_argument("A reader is already registered for " + reader->format());
        readers_.insert(readers_.begin(), std::move(reader));
    }
    std::vector<std::string> Extractor::formats() const {
        std::vector<std::string> result;
        for (const auto& reader : readers_)
            result.push_back(reader->format());
        return result;
    }
    Pattern Extractor::execute() const {
        const auto input = fs::canonical(input_);
        if (!fs::is_regular_file(input))
            throw std::invalid_argument("Pattern input must be a regular file");
        // The extension has opinions. The file signature gets the deciding vote.
        std::ifstream probe(input, std::ios::binary);
        std::array<char, 4> magic{};
        probe.read(magic.data(), magic.size());
        if (magic[0] == 'C' && magic[1] == 'D' && magic[2] == 'F')
            throw std::invalid_argument("Classic NetCDF is not supported; use an HDF5-based NetCDF-4 file");
        for (const auto& reader : readers_) {
            if (format_ != "auto" && reader->format() != format_)
                continue;
            if (reader->accepts(input)) {
                auto result = reader->extract(input, options_);
                result.source = input;
                result.format = reader->format();
                result.options = options_;
                return result;
            }
        }
        throw std::invalid_argument("Input does not match a supported pattern format (hdf5 or netcdf4)");
    }
} // namespace snt::dip::pattern
