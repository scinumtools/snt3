#include "../../src/snt/core/path.h"
#include "../../src/snt/dip/hdf5/io_private.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <random>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <snt/dip/exceptions.h>
#include <snt/val/values.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
    namespace fs = std::filesystem;
    using snt::dip::hdf5::detail::check;
    using snt::dip::hdf5::detail::Id;

    struct Fixture {
        fs::path directory;
        fs::path file;
        Fixture() {
            static std::atomic<unsigned> sequence{0};
            directory =
                fs::temp_directory_path() /
                snt::core::path_from_utf8(
                    "snt hdf5 functions μ " + std::to_string(std::random_device{}()) + '-' + std::to_string(sequence++)
                );
            if (!fs::create_directory(directory))
                throw std::runtime_error("Temporary directory collision");
            file = directory / snt::core::path_from_utf8("data café.nc");
        }
        ~Fixture() {
            std::error_code ignored;
            fs::remove_all(directory, ignored);
        }
        std::string argument() const {
            std::string result = "\"";
            for (const char c : snt::core::path_to_utf8(file)) {
                if (c == '\\' || c == '"')
                    result += '\\';
                result += c;
            }
            return result + '"';
        }
        void create() {
            Id output(
                H5Fcreate(snt::core::path_to_utf8(file).c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT),
                H5Fclose,
                "Cannot create fixture"
            );
            Id scalar(H5Screate(H5S_SCALAR), H5Sclose, "Cannot create scalar");
            Id scale(
                H5Dcreate2(output, "scale", H5T_IEEE_F64BE, scalar, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create dataset"
            );
            const double number = 2.5;
            check(H5Dwrite(scale, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT, &number), "Cannot write dataset");
            const int32_t flag = 1;
            Id valid(
                H5Acreate2(scale, "valid", H5T_STD_I32LE, scalar, H5P_DEFAULT, H5P_DEFAULT),
                H5Aclose,
                "Cannot create attribute"
            );
            check(H5Awrite(valid, H5T_NATIVE_INT32, &flag), "Cannot write attribute");
            const hsize_t dims[] = {2, 2};
            Id space(H5Screate_simple(2, dims, nullptr), H5Sclose, "Cannot create shape");
            Id array(
                H5Dcreate2(output, "values", H5T_STD_I16BE, space, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create array"
            );
            const int16_t values[] = {1, 2, 3, 4};
            check(H5Dwrite(array, H5T_NATIVE_INT16, H5S_ALL, H5S_ALL, H5P_DEFAULT, values), "Cannot write array");
            Id array_attr(
                H5Acreate2(output, "array", H5T_STD_I16BE, space, H5P_DEFAULT, H5P_DEFAULT),
                H5Aclose,
                "Cannot create array attribute"
            );
            check(H5Awrite(array_attr, H5T_NATIVE_INT16, values), "Cannot write array attribute");
            Id text_type(H5Tcopy(H5T_C_S1), H5Tclose, "Cannot create string type");
            check(H5Tset_size(text_type, H5T_VARIABLE), "Cannot set variable string type");
            check(H5Tset_cset(text_type, H5T_CSET_UTF8), "Cannot set string encoding");
            const char* text = "café, value )";
            Id text_data(
                H5Dcreate2(output, "label", text_type, scalar, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create string dataset"
            );
            check(H5Dwrite(text_data, text_type, H5S_ALL, H5S_ALL, H5P_DEFAULT, &text), "Cannot write string dataset");
            Id text_attr(
                H5Acreate2(output, "title@tag", text_type, scalar, H5P_DEFAULT, H5P_DEFAULT),
                H5Aclose,
                "Cannot create string attribute"
            );
            check(H5Awrite(text_attr, text_type, &text), "Cannot write string attribute");
            Id fixed(H5Tcopy(H5T_C_S1), H5Tclose, "Cannot create fixed strings");
            check(H5Tset_size(fixed, 4), "Cannot size fixed strings");
            check(H5Tset_strpad(fixed, H5T_STR_SPACEPAD), "Cannot set padding");
            Id fixed_attr(
                H5Acreate2(output, "fixed", fixed, scalar, H5P_DEFAULT, H5P_DEFAULT),
                H5Aclose,
                "Cannot create fixed attribute"
            );
            const char padded[] = {'a', 'b', ' ', ' '};
            check(H5Awrite(fixed_attr, fixed, padded), "Cannot write fixed attribute");
            const hsize_t zero = 0;
            Id empty_space(H5Screate_simple(1, &zero, nullptr), H5Sclose, "Cannot create empty shape");
            Id empty(
                H5Dcreate2(output, "empty", H5T_IEEE_F32LE, empty_space, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create empty dataset"
            );
            Id null_space(H5Screate(H5S_NULL), H5Sclose, "Cannot create null space");
            Id null_data(
                H5Dcreate2(output, "null", H5T_IEEE_F32LE, null_space, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create null dataset"
            );
            Id compound(H5Tcreate(H5T_COMPOUND, sizeof(int32_t)), H5Tclose, "Cannot create compound type");
            check(H5Tinsert(compound, "field", 0, H5T_NATIVE_INT32), "Cannot add compound field");
            Id compound_data(
                H5Dcreate2(output, "compound", compound, scalar, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create compound dataset"
            );
            const hsize_t huge = 300000000;
            Id huge_space(H5Screate_simple(1, &huge, nullptr), H5Sclose, "Cannot create large dataspace");
            Id huge_data(
                H5Dcreate2(output, "huge", H5T_STD_U8LE, huge_space, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
                H5Dclose,
                "Cannot create large dataset"
            );
        }
    };
} // namespace

TEST(Hdf5Functions, ExplicitRegistrationIsAtomicAndIdempotent) {
    snt::dip::DIP absent;
    absent.add_string("value float = hdf5_dataset(\"missing.h5\", \"/scale\")\n");
    EXPECT_THROW(absent.parse(), snt::dip::EnvironmentException);
    snt::dip::DIP parser;
    parser.load_functions("hdf5");
    parser.load_functions("hdf5");
    EXPECT_EQ(parser.parse().functions.entries().size(), 2U);
    snt::dip::DIP collision;
    collision.add_function_value("hdf5_dataset", [](const snt::dip::Environment&) -> snt::dip::ValueNodeData {
        return {};
    });
    EXPECT_THROW(collision.load_functions("hdf5"), snt::dip::EnvironmentException);
    EXPECT_EQ(collision.parse().functions.entries().size(), 1U);
}

TEST(Hdf5Functions, DirectValuesAndNestedExpressionsReadUnicodePaths) {
    Fixture fixture;
    fixture.create();
    snt::dip::DIP parser;
    parser.load_functions("hdf5");
    parser.add_string(
        "file str = " + fixture.argument() +
        "\n"
        "scale float = hdf5_dataset({?file}, \"/scale\")\n"
        "scaled float = (2 * hdf5_dataset({?file}, \"/scale\") + sqrt( 9 ))\n"
        "valid bool = (hdf5_attribute({?file}, \"/scale@valid\") == 1 && all_finite(hdf5_dataset({?file}, "
        "\"/scale\")))\n"
        "values int[2,2] = hdf5_dataset({?file}, \"/values\")\n"
        "array int[2,2] = hdf5_attribute({?file}, \"/@array\")\n"
        "label str = hdf5_dataset({?file}, \"/label\")\n"
        "title str = hdf5_attribute({?file}, \"/@title@@tag\")\n"
        "same bool = (hdf5_dataset({?file}, \"/label\") == hdf5_attribute({?file}, \"/@title@@tag\"))\n"
        "fixed str = hdf5_attribute({?file}, \"/@fixed\")\n"
        "empty float[0] = hdf5_dataset({?file}, \"/empty\")\n"
    );
    const auto env = parser.parse(true);
    EXPECT_DOUBLE_EQ(env["scale"].as<double>(), 2.5);
    EXPECT_DOUBLE_EQ(env["scaled"].as<double>(), 8);
    EXPECT_TRUE(env["valid"].as<bool>());
    EXPECT_TRUE(env["same"].as<bool>());
    EXPECT_EQ(env.get_node("values")->value->to_string(), "[[1, 2], [3, 4]]");
    EXPECT_EQ(env.get_node("array")->value->to_string(), "[[1, 2], [3, 4]]");
    EXPECT_EQ(env["title"].as<std::string>(), "café, value )");
    EXPECT_EQ(env["fixed"].as<std::string>(), "ab");
    EXPECT_EQ(env.get_node("empty")->value->get_size(), 0U);
    // Windows will remind us if a reader leaves any of these handles behind.
    fs::rename(fixture.file, fixture.file.parent_path() / "closed.nc");
}

TEST(Hdf5Functions, InvalidArgumentsMissingObjectsAndUnsupportedValuesFail) {
    Fixture fixture;
    fixture.create();
    for (const auto* suffix :
         {"", ", \"scale\"", ", \"/missing\"", ", \"/null\"", ", \"/compound\"", ", \"/huge\"", ", \"/scale\", 3"}) {
        snt::dip::DIP parser;
        parser.load_functions("hdf5");
        parser.add_string("result float = hdf5_dataset(" + fixture.argument() + suffix + ")\n");
        EXPECT_THROW(parser.parse(), snt::dip::EnvironmentException) << suffix;
    }
    for (const auto* selector : {"/scale", "/scale@missing", "/scale@", "/scale@a@b"}) {
        snt::dip::DIP parser;
        parser.load_functions("hdf5");
        parser.add_string("result float = hdf5_attribute(" + fixture.argument() + ", \"" + selector + "\")\n");
        EXPECT_THROW(parser.parse(), snt::dip::EnvironmentException) << selector;
    }
    snt::dip::DIP wrong_type;
    wrong_type.load_functions("hdf5");
    wrong_type.add_string("result float = (hdf5_dataset(2, \"/scale\"))\n");
    EXPECT_THROW(wrong_type.parse(), snt::dip::EnvironmentException);
}
