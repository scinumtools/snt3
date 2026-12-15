#include "../../src/snt/core/path.h"
#include "../../src/snt/dip/hdf5/io_private.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <random>
#include <snt/dip/dip.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
    namespace p = snt::dip::pattern;
    namespace fs = std::filesystem;
    using snt::dip::hdf5::detail::check;
    using snt::dip::hdf5::detail::Id;

    struct Work {
        fs::path directory;
        fs::path file;
        Work() {
            static std::atomic<unsigned> sequence{0};
            directory =
                fs::temp_directory_path() /
                snt::core::path_from_utf8(
                    "snt pattern μ Δοκιμή " + std::to_string(std::random_device{}()) + '-' + std::to_string(sequence++)
                );
            if (!fs::create_directory(directory))
                throw std::runtime_error("Temporary directory collision");
            file = directory / snt::core::path_from_utf8("sample café.h5");
        }
        ~Work() {
            std::error_code ignored;
            fs::remove_all(directory, ignored);
        }
    };

    Id create(const fs::path& file) {
        return Id(
            H5Fcreate(snt::core::path_to_utf8(file).c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT),
            H5Fclose,
            "Cannot create fixture"
        );
    }
    void text(hid_t object, const char* name, const std::string& value) {
        Id type(H5Tcopy(H5T_C_S1), H5Tclose, "Cannot create string type");
        check(H5Tset_size(type, value.size() + 1), "Cannot size string");
        Id space(H5Screate(H5S_SCALAR), H5Sclose, "Cannot create scalar");
        Id attr(H5Acreate2(object, name, type, space, H5P_DEFAULT, H5P_DEFAULT), H5Aclose, "Cannot create attribute");
        check(H5Awrite(attr, type, value.c_str()), "Cannot write string");
    }
    Id dataset(hid_t parent, const char* name, hid_t type, const std::vector<hsize_t>& shape) {
        Id space(
            shape.empty() ? H5Screate(H5S_SCALAR)
                          : H5Screate_simple(static_cast<int>(shape.size()), shape.data(), nullptr),
            H5Sclose,
            "Cannot create dataspace"
        );
        return Id(
            H5Dcreate2(parent, name, type, space, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
            H5Dclose,
            "Cannot create dataset"
        );
    }
    void integer(hid_t parent, const char* name, std::int32_t value) {
        const hsize_t one = 1;
        Id space(H5Screate_simple(1, &one, nullptr), H5Sclose, "Cannot create attribute space");
        Id attr(
            H5Acreate2(parent, name, H5T_STD_I32LE, space, H5P_DEFAULT, H5P_DEFAULT),
            H5Aclose,
            "Cannot create attribute"
        );
        check(H5Awrite(attr, H5T_NATIVE_INT32, &value), "Cannot write integer attribute");
    }
    void netcdf_fixture(const fs::path& path) {
        auto file = create(path);
        text(file, "_NCProperties", "version=2,netcdf=4,hdf5=1");
        auto time = dataset(file, "time", H5T_IEEE_F64LE, {3});
        text(time, "CLASS", "DIMENSION_SCALE");
        text(time, "NAME", "time");
        integer(time, "_Netcdf4Dimid", 0);
        auto x = dataset(file, "x", H5T_IEEE_F32LE, {2});
        text(x, "CLASS", "DIMENSION_SCALE");
        text(x, "NAME", "This is a netCDF dimension but not a netCDF variable.         2");
        integer(x, "_Netcdf4Dimid", 1);
        Id observations(
            H5Gcreate2(file, "observations", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT), H5Gclose, "Cannot create group"
        );
        auto data = dataset(observations, "temperature", H5T_IEEE_F32LE, {3, 2});
        integer(data, "quality", 7);
        text(data, "units", "K");
        hobj_ref_t time_ref{}, x_ref{};
        check(H5Rcreate(&time_ref, file, "/time", H5R_OBJECT, -1), "Cannot create reference");
        check(H5Rcreate(&x_ref, file, "/x", H5R_OBJECT, -1), "Cannot create reference");
        hvl_t refs[2] = {{1, &time_ref}, {1, &x_ref}};
        Id type(H5Tvlen_create(H5T_STD_REF_OBJ), H5Tclose, "Cannot create reference array type");
        const hsize_t two = 2;
        Id space(H5Screate_simple(1, &two, nullptr), H5Sclose, "Cannot create dimension list space");
        Id attr(
            H5Acreate2(data, "DIMENSION_LIST", type, space, H5P_DEFAULT, H5P_DEFAULT),
            H5Aclose,
            "Cannot create dimension list"
        );
        check(H5Awrite(attr, type, refs), "Cannot write dimension list");
    }
} // namespace

TEST(Pattern, Hdf5ExactTypesShapesAndUnicodeRoundTrip) {
    Work work;
    {
        auto file = create(work.file);
        Id group(
            H5Gcreate2(file, "observations", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT), H5Gclose, "Cannot create group"
        );
        auto data = dataset(group, "temperature", H5T_IEEE_F32BE, {2, 2});
        const float input[] = {1, 2, 3, 4};
        check(H5Dwrite(data, H5T_NATIVE_FLOAT, H5S_ALL, H5S_ALL, H5P_DEFAULT, input), "Cannot write fixture");
        text(data, "units", "μK");
        auto empty = dataset(file, "empty", H5T_STD_U16LE, {0, 3});
        auto weird = dataset(file, "dots.and spaces Δοκιμή", H5T_STD_U64BE, {});
        const std::uint64_t maximum = (std::numeric_limits<std::uint64_t>::max)();
        check(
            H5Dwrite(weird, H5T_NATIVE_UINT64, H5S_ALL, H5S_ALL, H5P_DEFAULT, &maximum), "Cannot write unsigned value"
        );
        auto reserved = dataset(file, "__attrs", H5T_STD_I8LE, {});
    }
    p::Extractor command(work.file);
    const auto metadata = command.execute();
    EXPECT_EQ(metadata.format, "hdf5");
    EXPECT_EQ(metadata.source, fs::canonical(work.file));
    const auto source = metadata.to_dipl();
    EXPECT_NE(source.find("observations.temperature float32[2,2] = none"), std::string::npos);
    EXPECT_NE(source.find("empty uint16[0,3] = none"), std::string::npos);
    EXPECT_NE(source.find("__enc_5F5F6174747273 int8 = none"), std::string::npos);
    snt::dip::DIP parser;
    parser.add_string(source);
    EXPECT_NO_THROW(parser.parse());
    p::Options options;
    options.include_dataset_values = true;
    command.argument_options(options);
    const auto values = command.execute().to_dipl();
    EXPECT_NE(values.find("temperature float32[2,2] = [[1, 2], [3, 4]]"), std::string::npos);
    EXPECT_NE(values.find("uint64 = 18446744073709551615"), std::string::npos);
    snt::dip::DIP with_values;
    with_values.add_string(values);
    EXPECT_NO_THROW(with_values.parse());
    EXPECT_EQ(values, command.execute().to_dipl());
}

TEST(Pattern, Netcdf4ResolvesDimensionsAndHidesBackendMetadata) {
    Work work;
    netcdf_fixture(work.file);
    p::Extractor command(work.file);
    const auto pattern = command.execute();
    ASSERT_EQ(pattern.format, "netcdf4");
    ASSERT_EQ(pattern.root.dimensions.size(), 2);
    ASSERT_EQ(pattern.root.datasets.size(), 1);
    EXPECT_EQ(pattern.root.datasets.front().name, "time");
    const auto& data = pattern.root.groups.at(0).datasets.at(0);
    ASSERT_EQ(data.dimensions.size(), 2);
    EXPECT_EQ(data.dimensions[0], (std::vector<std::string>{"__dims", "time"}));
    EXPECT_EQ(data.dimensions[1], (std::vector<std::string>{"__dims", "x"}));
    const auto source = pattern.to_dipl();
    EXPECT_EQ(source.find("_NCProperties"), std::string::npos);
    EXPECT_EQ(source.find("DIMENSION_LIST"), std::string::npos);
    EXPECT_EQ(source.find("DIMENSION_SCALE"), std::string::npos);
    EXPECT_NE(source.find("quality int32 = 7"), std::string::npos);
    EXPECT_NE(source.find("0 link = {?__dims.time}"), std::string::npos);
    snt::dip::DIP parser;
    parser.add_string(source);
    EXPECT_NO_THROW(parser.parse());
    command.argument_format("netcdf");
    EXPECT_EQ(command.execute().format, "netcdf4");
    p::Options options;
    options.include_dimensions = false;
    options.include_attribute_values = false;
    command.argument_options(options);
    const auto structural = command.execute().to_dipl();
    EXPECT_EQ(structural.find("link ="), std::string::npos);
    EXPECT_NE(structural.find("quality int32 = none"), std::string::npos);
}

TEST(Pattern, OlderNetcdfMarkersAndEmptyAttributesRoundTrip) {
    Work work;
    netcdf_fixture(work.file);
    {
        Id file(
            H5Fopen(snt::core::path_to_utf8(work.file).c_str(), H5F_ACC_RDWR, H5P_DEFAULT), H5Fclose, "Cannot reopen"
        );
        check(H5Adelete(file, "_NCProperties"), "Cannot remove identification attribute");
        Id data(H5Dopen2(file, "/observations/temperature", H5P_DEFAULT), H5Dclose, "Cannot open variable");
        Id null_space(H5Screate(H5S_NULL), H5Sclose, "Cannot create empty attribute space");
        Id empty_text(
            H5Acreate2(data, "description", H5T_C_S1, null_space, H5P_DEFAULT, H5P_DEFAULT),
            H5Aclose,
            "Cannot create empty text attribute"
        );
        Id empty_number(
            H5Acreate2(data, "empty_codes", H5T_STD_I16LE, null_space, H5P_DEFAULT, H5P_DEFAULT),
            H5Aclose,
            "Cannot create empty numeric attribute"
        );
        Id declared_type(H5Tcopy(H5T_STD_I32LE), H5Tclose, "Cannot create named type");
        check(
            H5Tcommit2(file, "unused_declared_type", declared_type, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT),
            "Cannot commit unused type definition"
        );
    }
    p::Extractor extractor(work.file);
    const auto expected = extractor.execute();
    ASSERT_EQ(expected.format, "netcdf4");
    const auto source = expected.to_dipl();
    EXPECT_NE(source.find("description str = \"\""), std::string::npos);
    EXPECT_NE(source.find("empty_codes int16[0] = none"), std::string::npos);
    EXPECT_EQ(source.find("unused_declared_type"), std::string::npos);
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(source), expected).matches());
}

TEST(Pattern, NetcdfCompoundSchemasRoundTripAndDetectMemberChanges) {
    Work work;
    netcdf_fixture(work.file);
    {
        Id file(
            H5Fopen(snt::core::path_to_utf8(work.file).c_str(), H5F_ACC_RDWR, H5P_DEFAULT), H5Fclose, "Cannot reopen"
        );
        Id type(H5Tcreate(H5T_COMPOUND, sizeof(std::int32_t)), H5Tclose, "Cannot create compound type");
        check(H5Tinsert(type, "code", 0, H5T_STD_I32LE), "Cannot insert member");
        check(H5Tcommit2(file, "record_type", type, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT), "Cannot commit type");
        auto records = dataset(file, "compound_records", type, {2});
        integer(records, "_Netcdf4Coordinates", 1);
    }
    const auto actual = p::Extractor(work.file).execute();
    auto source = actual.to_dipl();
    EXPECT_NE(source.find("$schema snt_record_1"), std::string::npos);
    EXPECT_NE(source.find("schema_version uint64 = 2"), std::string::npos);
    EXPECT_NE(source.find("__members : snt_record_1"), std::string::npos);
    EXPECT_EQ(source.find("record_type\n"), std::string::npos);
    auto expected = p::Pattern::from_dipl(source);
    EXPECT_TRUE(p::compare(expected, actual).matches());
    snt::dip::DIP document;
    document.add_string(source);
    EXPECT_NO_THROW(document.parse());
    const auto pattern_file = work.directory / "records.dip";
    {
        std::ofstream out(pattern_file, std::ios::binary);
        out << source;
    }
    EXPECT_TRUE(p::Checker(work.file, pattern_file).execute().matches());
    const auto member = source.find("code int32 = none");
    ASSERT_NE(member, std::string::npos);
    source.replace(member, std::string("code int32 = none").size(), "code int16 = none");
    {
        std::ofstream out(pattern_file, std::ios::binary);
        out << source;
    }
    const auto report = p::Checker(work.file, pattern_file).execute();
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences[0].path, "compound_records.__members.code");
    EXPECT_EQ(report.differences[0].category, "datatype");
}

TEST(Pattern, NestedRecordsFixedArraysAndVlenTypesRetainTheirOwnShapes) {
    Work work;
    {
        auto file = create(work.file);
        Id inner(H5Tcreate(H5T_COMPOUND, 8), H5Tclose, "Cannot create nested type");
        check(H5Tinsert(inner, "code with spaces", 0, H5T_STD_I16LE), "Cannot insert member");
        const hsize_t extents[] = {2, 3};
        Id array(H5Tarray_create2(H5T_IEEE_F32LE, 2, extents), H5Tclose, "Cannot create array type");
        Id vlen(H5Tvlen_create(H5T_STD_I16LE), H5Tclose, "Cannot create vlen type");
        Id outer(H5Tcreate(H5T_COMPOUND, 32 + sizeof(hvl_t)), H5Tclose, "Cannot create record type");
        check(H5Tinsert(outer, "nested", 0, inner), "Cannot insert nested record");
        check(H5Tinsert(outer, "weights", 8, array), "Cannot insert array member");
        check(H5Tinsert(outer, "samples", 32, vlen), "Cannot insert vlen member");
        auto records = dataset(file, "records", outer, {5, 18});
        auto empty = dataset(file, "empty", array, {0});
        auto scalar = dataset(file, "scalar", outer, {});
        auto ragged = dataset(file, "ragged", vlen, {2});
    }
    const auto actual = p::Extractor(work.file).execute();
    const auto source = actual.to_dipl();
    const auto expected = p::Pattern::from_dipl(source);
    ASSERT_TRUE(p::compare(expected, actual).matches());
    snt::dip::DIP document;
    document.add_string(source);
    EXPECT_NO_THROW(document.parse());
    auto changed = p::Pattern::from_dipl(source);
    auto& records =
        *std::find_if(changed.root.datasets.begin(), changed.root.datasets.end(), [](const p::Dataset& value) {
            return value.name == "records";
        });
    ASSERT_EQ(records.shape, (std::vector<std::uint64_t>{5, 18}));
    auto& members = records.layout->members;
    auto& weights =
        *std::find_if(members.begin(), members.end(), [](const p::Datatype& type) { return type.name == "weights"; });
    EXPECT_EQ(weights.shape, (std::vector<std::uint64_t>{2, 3}));
    weights.shape[1] = 4;
    auto report = p::compare(changed, actual);
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences.front().path, "records.__members.weights");
    weights.shape[1] = 3;
    auto& samples =
        *std::find_if(members.begin(), members.end(), [](const p::Datatype& type) { return type.name == "samples"; });
    samples.element->kind = "int32";
    report = p::compare(changed, actual);
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences.front().path, "records.__members.samples.__element");
    p::Options options;
    options.include_dataset_values = true;
    p::Extractor payload(work.file);
    payload.argument_options(options);
    EXPECT_THROW(payload.execute(), std::runtime_error);
    options.include_dataset_values = false;
    options.max_depth = 1;
    payload.argument_options(options);
    EXPECT_THROW(payload.execute(), std::runtime_error);
}

TEST(Pattern, CompoundAttributesIncludePayloadByDefault) {
    Work work;
    {
        auto file = create(work.file);
        Id type(H5Tcreate(H5T_COMPOUND, 4), H5Tclose, "Cannot create compound type");
        check(H5Tinsert(type, "code", 0, H5T_STD_I32LE), "Cannot insert member");
        Id space(H5Screate(H5S_SCALAR), H5Sclose, "Cannot create scalar");
        Id attribute(
            H5Acreate2(file, "record", type, space, H5P_DEFAULT, H5P_DEFAULT),
            H5Aclose,
            "Cannot create compound attribute"
        );
    }
    const auto default_result = p::Extractor(work.file).execute();
    EXPECT_NE(default_result.to_dipl().find("complex_values str = \"payload\""), std::string::npos);
    EXPECT_FALSE(default_result.root.attributes.front().values.has_value());
    ASSERT_TRUE(default_result.root.attributes.front().complex_values.has_value());
    EXPECT_EQ(default_result.root.attributes.front().complex_values->size(), 1u);
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(default_result.to_dipl()), default_result).matches());
    p::Options options;
    options.include_attribute_values = false;
    p::Extractor command(work.file);
    command.argument_options(options);
    const auto actual = command.execute();
    EXPECT_NE(actual.to_dipl().find("complex_values str = \"metadata-only\""), std::string::npos);
    EXPECT_FALSE(actual.root.attributes.front().complex_values.has_value());
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(actual.to_dipl()), actual).matches());
}

TEST(Pattern, CompoundAndFixedArrayPayloadsRoundTrip) {
    Work work;
    {
        struct Inner {
            std::int16_t flag;
        };
        struct Record {
            std::int32_t code;
            Inner inner;
            Inner pair[2];
            float weights[6];
        };
        auto file = create(work.file);
        Id inner(H5Tcreate(H5T_COMPOUND, sizeof(Inner)), H5Tclose, "Cannot create nested type");
        check(H5Tinsert(inner, "flag", offsetof(Inner, flag), H5T_NATIVE_INT16), "Cannot insert nested member");
        const hsize_t weights_extents[] = {2, 3};
        Id weights(H5Tarray_create2(H5T_NATIVE_FLOAT, 2, weights_extents), H5Tclose, "Cannot create weights type");
        const hsize_t pair_extent = 2;
        Id pair_type(H5Tarray_create2(inner, 1, &pair_extent), H5Tclose, "Cannot create nested-record array type");
        Id type(H5Tcreate(H5T_COMPOUND, sizeof(Record)), H5Tclose, "Cannot create record type");
        check(H5Tinsert(type, "code", offsetof(Record, code), H5T_NATIVE_INT32), "Cannot insert code member");
        check(H5Tinsert(type, "inner", offsetof(Record, inner), inner), "Cannot insert nested member");
        check(H5Tinsert(type, "pair", offsetof(Record, pair), pair_type), "Cannot insert nested-record array member");
        check(H5Tinsert(type, "weights", offsetof(Record, weights), weights), "Cannot insert weights member");
        auto records = dataset(file, "records", type, {2, 2});
        const Record record_values[4] = {
            {1, {7}, {{11}, {12}}, {1, 2, 3, 4, 5, 6}},
            {2, {8}, {{13}, {14}}, {6, 5, 4, 3, 2, 1}},
            {3, {9}, {{15}, {16}}, {2, 4, 6, 8, 10, 12}},
            {4, {10}, {{17}, {18}}, {-1, -2, -3, -4, -5, -6}},
        };
        check(H5Dwrite(records, type, H5S_ALL, H5S_ALL, H5P_DEFAULT, record_values), "Cannot write records");

        const hsize_t pixel_extents[] = {2, 3};
        Id pixel_type(H5Tarray_create2(H5T_NATIVE_INT16, 2, pixel_extents), H5Tclose, "Cannot create pixel type");
        auto pixels = dataset(file, "pixels", pixel_type, {2});
        const std::int16_t pixel_values[2][2][3] = {
            {{1, 2, 3}, {4, 5, 6}},
            {{7, 8, 9}, {10, 11, 12}},
        };
        check(H5Dwrite(pixels, pixel_type, H5S_ALL, H5S_ALL, H5P_DEFAULT, pixel_values), "Cannot write pixels");
    }

    p::Options options;
    options.include_dataset_values = true;
    p::Extractor command(work.file);
    command.argument_options(options);
    const auto actual = command.execute();
    const auto source = actual.to_dipl();
    EXPECT_NE(source.find("schema_version uint64 = 3"), std::string::npos);
    EXPECT_NE(source.find("complex_values str = \"payload\""), std::string::npos);
    EXPECT_NE(source.find("__values list[2,2]"), std::string::npos);
    EXPECT_NE(source.find("__values list[2]"), std::string::npos);
    EXPECT_NE(source.find("pair list[2]"), std::string::npos);
    EXPECT_NE(source.find("flag int16 = 11"), std::string::npos);
    EXPECT_NE(source.find("weights float32[2,3] = [[1, 2, 3], [4, 5, 6]]"), std::string::npos);
    EXPECT_NE(source.find("__value int16[2,3] = [[1, 2, 3], [4, 5, 6]]"), std::string::npos);

    const auto expected = p::Pattern::from_dipl(source);
    EXPECT_TRUE(p::compare(expected, actual).matches());
    snt::dip::DIP document;
    document.add_string(source);
    EXPECT_NO_THROW(document.parse());

    const auto pattern_file = work.directory / "payload.dip";
    {
        std::ofstream out(pattern_file, std::ios::binary);
        out << source;
    }
    EXPECT_TRUE(p::Checker(work.file, pattern_file).execute().matches());

    auto changed_source = source;
    const std::string original = "weights float32[2,3] = [[1, 2, 3], [4, 5, 6]]";
    const auto position = changed_source.find(original);
    ASSERT_NE(position, std::string::npos);
    changed_source.replace(position, original.size(), "weights float32[2,3] = [[1, 2, 3], [4, 5, 7]]");
    {
        std::ofstream out(pattern_file, std::ios::binary);
        out << changed_source;
    }
    const auto report = p::Checker(work.file, pattern_file).execute();
    ASSERT_FALSE(report.differences.empty());
    EXPECT_EQ(report.differences.front().category, "value");
}

TEST(Pattern, VariableLengthAttributesStayMetadataOnly) {
    Work work;
    {
        auto file = create(work.file);
        Id type(H5Tvlen_create(H5T_NATIVE_INT32), H5Tclose, "Cannot create vlen attribute type");
        Id space(H5Screate(H5S_SCALAR), H5Sclose, "Cannot create scalar");
        Id attribute(
            H5Acreate2(file, "ragged", type, space, H5P_DEFAULT, H5P_DEFAULT), H5Aclose, "Cannot create vlen attribute"
        );
        std::int32_t values[] = {1, 2, 3};
        hvl_t item{3, values};
        check(H5Awrite(attribute, type, &item), "Cannot write vlen attribute");
    }
    const auto actual = p::Extractor(work.file).execute();
    ASSERT_EQ(actual.root.attributes.size(), 1u);
    const auto& attribute = actual.root.attributes.front();
    EXPECT_EQ(attribute.dtype, "vlen");
    EXPECT_FALSE(attribute.complex_values.has_value());
    EXPECT_NE(actual.to_dipl().find("complex_values str = \"metadata-only\""), std::string::npos);
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(actual.to_dipl()), actual).matches());
}

TEST(Pattern, CompoundVariableStringsAreDecodedAndReclaimed) {
    Work work;
    {
        struct Labeled {
            std::int32_t code;
            char* label;
        };
        auto file = create(work.file);
        Id text(H5Tcopy(H5T_C_S1), H5Tclose, "Cannot create variable string type");
        check(H5Tset_size(text, H5T_VARIABLE), "Cannot make string variable-length");
        check(H5Tset_cset(text, H5T_CSET_UTF8), "Cannot set UTF-8 string encoding");
        Id type(H5Tcreate(H5T_COMPOUND, sizeof(Labeled)), H5Tclose, "Cannot create labeled type");
        check(H5Tinsert(type, "code", offsetof(Labeled, code), H5T_NATIVE_INT32), "Cannot insert code member");
        check(H5Tinsert(type, "label", offsetof(Labeled, label), text), "Cannot insert string member");
        auto records = dataset(file, "labels", type, {2});
        char alpha[] = "alpha";
        char beta[] = "βeta";
        const Labeled values[2] = {{1, alpha}, {2, beta}};
        check(H5Dwrite(records, type, H5S_ALL, H5S_ALL, H5P_DEFAULT, values), "Cannot write labeled records");
    }
    p::Options options;
    options.include_dataset_values = true;
    p::Extractor command(work.file);
    command.argument_options(options);
    const auto actual = command.execute();
    const auto source = actual.to_dipl();
    EXPECT_NE(source.find("label str = \"alpha\""), std::string::npos);
    EXPECT_NE(source.find("label str = \"βeta\""), std::string::npos);
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(source), actual).matches());
}

TEST(Pattern, RecordPrototypesRejectInvalidAndRecursiveLayouts) {
    p::Pattern pattern;
    pattern.format = "hdf5";
    p::Datatype member;
    member.name = "gain";
    member.kind = "int16";
    p::Datatype record;
    record.kind = "compound";
    record.members = {member};
    p::Dataset data;
    data.name = "table";
    data.dtype = "compound";
    data.shape = {5, 18};
    data.layout = record;
    data.flags.optional = true;
    pattern.root.datasets = {data};
    const auto source = pattern.to_dipl();
    const auto parsed = p::Pattern::from_dipl(source);
    EXPECT_TRUE(parsed.root.datasets.front().flags.optional);
    p::Pattern empty;
    empty.format = "hdf5";
    EXPECT_TRUE(p::compare(parsed, empty).matches());
    const auto rejects = [&](const std::string& before, const std::string& after) {
        auto invalid = source;
        const auto at = invalid.find(before);
        ASSERT_NE(at, std::string::npos);
        invalid.replace(at, before.size(), after);
        EXPECT_THROW(p::Pattern::from_dipl(invalid), std::invalid_argument) << invalid;
    };
    rejects("schema_version uint64 = 2", "schema_version uint64 = 1");
    rejects("complex_values str = \"metadata-only\"", "complex_values str = \"payload\"");
    rejects("gain int16 = none", "gain int16 = 3");
    rejects("__shape uint64[2] = [5, 18]", "__shape uint64[2] = none");
    rejects("__members : snt_record_1", "__members : missing_schema");
    rejects("__members : snt_record_1", "__members : snt_record_1, snt_record_1");
    rejects("gain int16 = none", "gain\n    __kind str = \"compound\"\n    __members : snt_record_1");
    rejects("optional bool = true", "allow-extra bool = true");

    auto changed = p::Pattern::from_dipl(source);
    changed.root.datasets.front().layout->members.clear();
    auto report = p::compare(parsed, changed);
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences.front().path, "table.__members.gain");
    EXPECT_THROW(changed.to_dipl(), std::invalid_argument);
    changed = p::Pattern::from_dipl(source);
    auto extra = member;
    extra.name = "unexpected";
    changed.root.datasets.front().layout->members.push_back(extra);
    report = p::compare(parsed, changed);
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences.front().path, "table.__members.unexpected");
}

TEST(Pattern, LimitsAndUnsupportedLinksFailExplicitly) {
    Work work;
    {
        auto file = create(work.file);
        auto data = dataset(file, "large", H5T_STD_I32LE, {5});
    }
    p::Extractor command(work.file);
    p::Options options;
    options.include_dataset_values = true;
    options.max_dataset_values = 4;
    command.argument_options(options);
    EXPECT_THROW(command.execute(), std::runtime_error);
    options.include_dataset_values = false;
    command.argument_options(options);
    EXPECT_NO_THROW(command.execute());
    options.max_objects = 1;
    command.argument_options(options);
    EXPECT_THROW(command.execute(), std::runtime_error);
    options = p::Options{};
    options.max_bytes = 1;
    command.argument_options(options);
    EXPECT_THROW(command.execute(), std::runtime_error);
    command.argument_options(p::Options{});
    {
        Id file(
            H5Fopen(snt::core::path_to_utf8(work.file).c_str(), H5F_ACC_RDWR, H5P_DEFAULT), H5Fclose, "Cannot reopen"
        );
        check(H5Lcreate_soft("/large", file, "alias", H5P_DEFAULT, H5P_DEFAULT), "Cannot create link");
    }
    EXPECT_THROW(command.execute(), std::runtime_error);
}

TEST(Pattern, ClassicNetcdfIsExplicitlyUnsupported) {
    Work work;
    {
        std::ofstream file(work.file, std::ios::binary);
        file.write("CDF\001", 4);
    }
    p::Extractor command(work.file);
    EXPECT_THROW(command.execute(), std::invalid_argument);
    EXPECT_THROW(command.argument_format("fits"), std::invalid_argument);
    p::Options options;
    options.max_depth = 257;
    EXPECT_THROW(command.argument_options(options), std::invalid_argument);
}

TEST(Pattern, ExplicitNetcdfSelectionRequiresIdentificationEvidence) {
    Work work;
    {
        auto file = create(work.file);
        auto scalar = dataset(file, "scalar", H5T_STD_I32LE, {});
    }
    p::Extractor command(work.file);
    EXPECT_EQ(command.execute().format, "hdf5");
    command.argument_format("netcdf4");
    EXPECT_THROW(command.execute(), std::invalid_argument);
    {
        Id file(
            H5Fopen(snt::core::path_to_utf8(work.file).c_str(), H5F_ACC_RDWR, H5P_DEFAULT), H5Fclose, "Cannot reopen"
        );
        text(file, "_NCProperties", "version=2,netcdf=4,hdf5=1");
    }
    EXPECT_EQ(command.execute().format, "netcdf4");
}

TEST(Pattern, DimensionsRequireEnabledNetcdfSemantics) {
    for (const bool dataset_links : {false, true}) {
        for (const auto* format : {"hdf5", "netcdf4"}) {
            for (const bool enabled : {false, true}) {
                p::Pattern pattern;
                pattern.format = format;
                pattern.options.include_dimensions = enabled;
                p::Group observations;
                observations.name = "observations";
                if (dataset_links) {
                    p::Dataset signal;
                    signal.name = "signal";
                    signal.dtype = "float32";
                    signal.shape = {3};
                    signal.dimensions = {{"observations", "__dims", "time"}};
                    observations.datasets.push_back(signal);
                } else
                    observations.dimensions.push_back({"time", 3, false});
                pattern.root.groups.push_back(observations);
                const auto source = pattern.to_dipl();
                if (enabled && pattern.format == "netcdf4")
                    EXPECT_NO_THROW(p::Pattern::from_dipl(source));
                else
                    EXPECT_THROW(p::Pattern::from_dipl(source), std::invalid_argument)
                        << "format=" << format << ", enabled=" << enabled << ", links=" << dataset_links;
            }
        }
    }
}

TEST(Pattern, AnotherReaderUsesTheSameModelAndRenderer) {
    class ExampleReader final : public p::Reader {
      public:
        std::string format() const override { return "example"; }
        bool accepts(const fs::path&) const override { return true; }
        p::Pattern extract(const fs::path&, const p::Options&) const override {
            p::Pattern result;
            p::Dataset data;
            data.name = "measurement";
            data.dtype = "float64";
            data.values = std::vector<p::Value>{1.5};
            result.root.datasets.push_back(data);
            return result;
        }
    };
    Work work;
    {
        std::ofstream file(work.file);
        file << "custom scientific format\n";
    }
    p::Extractor command(work.file);
    command.argument_reader(std::make_shared<ExampleReader>());
    command.argument_format("example");
    auto result = command.execute();
    EXPECT_EQ(result.format, "example");
    EXPECT_NE(result.to_dipl().find("measurement float64 = 1.5"), std::string::npos);
    EXPECT_THROW(command.argument_reader(std::make_shared<ExampleReader>()), std::invalid_argument);
}

TEST(Pattern, ValidationPreservesFlagsAndReportsExactDifferences) {
    Work work;
    {
        auto file = create(work.file);
        auto data = dataset(file, "signal", H5T_STD_I32LE, {2});
    }
    p::Extractor extractor(work.file);
    const auto actual = extractor.execute();
    auto expected = p::Pattern::from_dipl(actual.to_dipl());
    EXPECT_TRUE(p::compare(expected, actual).matches());
    expected.root.datasets[0].shape = {3};
    const auto mismatch = p::compare(expected, actual);
    ASSERT_EQ(mismatch.differences.size(), 1);
    EXPECT_EQ(mismatch.differences[0].path, "signal");
    EXPECT_EQ(mismatch.differences[0].category, "shape");
    expected.root.datasets[0].flags.optional = true;
    expected.root.flags.allow_extra = true;
    const auto round_trip = p::Pattern::from_dipl(expected.to_dipl());
    EXPECT_TRUE(round_trip.root.flags.allow_extra);
    EXPECT_TRUE(round_trip.root.datasets[0].flags.optional);
    p::Pattern empty = actual;
    empty.root.datasets.clear();
    EXPECT_TRUE(p::compare(round_trip, empty).matches());
    expected = actual;
    expected.root.datasets.clear();
    EXPECT_FALSE(p::compare(expected, actual).matches());
    expected.root.flags.allow_extra = true;
    EXPECT_TRUE(p::compare(expected, actual).matches());
}

TEST(Pattern, ValueChecksKeepNanAndSignedZeroSemantics) {
    p::Pattern expected;
    expected.format = "hdf5";
    expected.options.include_dataset_values = true;
    p::Dataset data;
    data.name = "signal";
    data.dtype = "float64";
    data.shape = {2};
    data.values = std::vector<p::Value>{(std::numeric_limits<double>::quiet_NaN)(), -0.0};
    expected.root.datasets.push_back(data);
    auto actual = expected;
    EXPECT_TRUE(p::compare(expected, actual).matches());
    actual.root.datasets[0].values->at(1) = 0.0;
    EXPECT_FALSE(p::compare(expected, actual).matches());
    expected.root.datasets[0].flags.ignore_value = true;
    expected = p::Pattern::from_dipl(expected.to_dipl());
    EXPECT_TRUE(p::compare(expected, actual).matches());
    expected.root.datasets[0].flags.allow_extra = true;
    EXPECT_THROW(p::Pattern::from_dipl(expected.to_dipl()), std::invalid_argument);
}

TEST(Pattern, ValidationTruncationIsNeverAMatch) {
    p::Pattern expected, actual;
    expected.format = actual.format = "hdf5";
    p::Dataset first, second;
    first.name = "a";
    first.dtype = "int32";
    second.name = "b";
    second.dtype = "int32";
    actual.root.datasets = {first, second};
    const auto result = p::compare(expected, actual, 1);
    EXPECT_FALSE(result.matches());
    EXPECT_TRUE(result.truncated);
    EXPECT_EQ(result.differences.size(), 1);
    EXPECT_THROW(p::compare(expected, actual, 0), std::invalid_argument);
}

TEST(Pattern, CompoundPayloadComparisonUsesMemberNamesInsideArrays) {
    p::Datatype x;
    x.kind = "int32";
    x.name = "x";
    p::Datatype y = x;
    y.name = "y";
    p::Datatype record;
    record.kind = "compound";
    record.members = {x, y};
    p::Datatype array;
    array.kind = "array";
    array.shape = {2};
    array.element = std::make_shared<p::Datatype>(record);
    p::Dataset values;
    values.name = "records";
    values.dtype = "array";
    values.layout = array;
    // Wrap the array explicitly: Sequence aliases the outer vector type.
    values.complex_values = std::vector<p::ComplexValue>{p::ComplexValue(p::ComplexValue::Sequence{
        p::ComplexValue::Sequence{p::Value(std::int64_t(1)), p::Value(std::int64_t(2))},
        p::ComplexValue::Sequence{p::Value(std::int64_t(3)), p::Value(std::int64_t(4))}
    })};
    p::Pattern expected;
    expected.format = "hdf5";
    expected.options.include_dataset_values = true;
    expected.root.datasets.push_back(values);
    auto actual = expected;
    auto& field = actual.root.datasets.front();
    field.layout->element = std::make_shared<p::Datatype>(*array.element);
    std::swap(field.layout->element->members[0], field.layout->element->members[1]);
    ASSERT_EQ(field.complex_values->size(), 1u);
    auto& records = std::get<p::ComplexValue::Sequence>(field.complex_values->front().data);
    for (auto& value : records) {
        auto& members = std::get<p::ComplexValue::Sequence>(value.data);
        std::swap(members[0], members[1]);
    }
    EXPECT_TRUE(p::compare(expected, actual).matches());
    EXPECT_TRUE(p::compare(p::Pattern::from_dipl(expected.to_dipl()), actual).matches());
    auto& changed = std::get<p::ComplexValue::Sequence>(records.front().data);
    changed[0] = p::Value(std::int64_t(5));
    const auto report = p::compare(expected, actual);
    ASSERT_EQ(report.differences.size(), 1u);
    EXPECT_EQ(report.differences[0].category, "value");
}
