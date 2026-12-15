#include <cstdint>
#include <filesystem>
#include <memory>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace py = pybind11;
namespace snt::bind::python {
    namespace {
        py::object python_value(const dip::pattern::Value& value) {
            return std::visit([](const auto& item) -> py::object { return py::cast(item); }, value);
        }

        py::object python_complex(const dip::pattern::ComplexValue& value, const dip::pattern::Datatype& type);

        py::object python_nested(
            const dip::pattern::ComplexValue::Sequence& values,
            const dip::pattern::Datatype& type,
            const std::vector<std::uint64_t>& shape,
            std::size_t axis,
            std::size_t& index
        ) {
            if (axis == shape.size())
                return python_complex(values.at(index++), type);
            py::list result;
            for (std::uint64_t i = 0; i < shape[axis]; ++i)
                result.append(python_nested(values, type, shape, axis + 1, index));
            return result;
        }

        py::object python_complex(const dip::pattern::ComplexValue& value, const dip::pattern::Datatype& type) {
            if (type.kind == "compound") {
                const auto& items = std::get<dip::pattern::ComplexValue::Sequence>(value.data);
                if (items.size() != type.members.size())
                    throw std::invalid_argument("Compound payload member count differs from its layout");
                py::dict result;
                for (std::size_t i = 0; i < type.members.size(); ++i)
                    result[py::str(type.members[i].name)] = python_complex(items[i], type.members[i]);
                return result;
            }
            if (type.kind == "array") {
                if (!type.element)
                    throw std::invalid_argument("Fixed-array payload is missing its element type");
                const auto& items = std::get<dip::pattern::ComplexValue::Sequence>(value.data);
                std::size_t index = 0;
                return python_nested(items, *type.element, type.shape, 0, index);
            }
            if (type.kind == "vlen")
                throw std::invalid_argument("Variable-length payloads are not represented in pattern profile 3");
            return python_value(std::get<dip::pattern::Value>(value.data));
        }

        class PythonPatternReader : public dip::pattern::Reader {
          public:
            using Reader::Reader;
            std::string format() const override { PYBIND11_OVERRIDE_PURE(std::string, Reader, format); }
            bool accepts(const std::filesystem::path& input) const override {
                PYBIND11_OVERRIDE_PURE(bool, Reader, accepts, input);
            }
            dip::pattern::Pattern extract(
                const std::filesystem::path& input, const dip::pattern::Options& options
            ) const override {
                PYBIND11_OVERRIDE_PURE(dip::pattern::Pattern, Reader, extract, input, options);
            }
        };
    } // namespace
    void init_pattern(py::module_& dip_module) {
        namespace p = dip::pattern;
        auto m =
            dip_module.def_submodule("pattern", "Scientific data-pattern extraction using HDF5 and NetCDF-4 readers.");
        py::class_<p::Flags>(m, "Flags")
            .def(py::init<>())
            .def_readwrite("optional", &p::Flags::optional)
            .def_readwrite("required", &p::Flags::required)
            .def_readwrite("allow_extra", &p::Flags::allow_extra)
            .def_readwrite("ignore_value", &p::Flags::ignore_value)
            .def_readwrite("ignore_attributes", &p::Flags::ignore_attributes)
            .def_readwrite("ignore_dimensions", &p::Flags::ignore_dimensions);
        py::class_<p::Options>(m, "Options")
            .def(py::init<>())
            .def_readwrite("include_dataset_values", &p::Options::include_dataset_values)
            .def_readwrite("include_attributes", &p::Options::include_attributes)
            .def_readwrite("include_attribute_values", &p::Options::include_attribute_values)
            .def_readwrite("include_dimensions", &p::Options::include_dimensions)
            .def_readwrite("include_unlimited_dimensions", &p::Options::include_unlimited_dimensions)
            .def_readwrite("max_dataset_values", &p::Options::max_dataset_values)
            .def_readwrite("max_attribute_values", &p::Options::max_attribute_values)
            .def_readwrite("max_objects", &p::Options::max_objects)
            .def_readwrite("max_depth", &p::Options::max_depth)
            .def_readwrite("max_bytes", &p::Options::max_bytes);
        py::class_<p::Datatype, std::shared_ptr<p::Datatype>>(m, "Datatype")
            .def(py::init<>())
            .def_readwrite("kind", &p::Datatype::kind)
            .def_readwrite("name", &p::Datatype::name)
            .def_readwrite("members", &p::Datatype::members)
            .def_readwrite("element", &p::Datatype::element)
            .def_readwrite("shape", &p::Datatype::shape);
        py::class_<p::Field>(m, "Field")
            .def(py::init<>())
            .def_readwrite("name", &p::Field::name)
            .def_readwrite("dtype", &p::Field::dtype)
            .def_readwrite("shape", &p::Field::shape)
            .def_readwrite("flags", &p::Field::flags)
            .def_readwrite("layout", &p::Field::layout)
            .def_property(
                "values",
                [](const p::Field& field) { return field.values; },
                [](p::Field& field, const py::object& input) {
                    if (input.is_none()) {
                        field.values.reset();
                        return;
                    }
                    std::vector<p::Value> values;
                    for (const auto& item : input.cast<py::iterable>()) {
                        if (field.dtype == "str")
                            values.emplace_back(py::cast<std::string>(item));
                        else if (field.dtype == "bool")
                            values.emplace_back(py::cast<bool>(item));
                        else if (field.dtype == "float32")
                            values.emplace_back(py::cast<float>(item));
                        else if (field.dtype == "float64")
                            values.emplace_back(py::cast<double>(item));
                        else if (field.dtype.rfind("uint", 0) == 0)
                            values.emplace_back(py::cast<std::uint64_t>(item));
                        else if (field.dtype.rfind("int", 0) == 0)
                            values.emplace_back(py::cast<std::int64_t>(item));
                        else
                            throw std::invalid_argument("Set a supported field dtype before setting values");
                    }
                    field.values = std::move(values);
                }
            )
            .def_property_readonly("complex_values", [](const p::Field& field) -> py::object {
                if (!field.complex_values)
                    return py::none();
                if (!field.layout)
                    throw std::invalid_argument("Complex values require a datatype layout");
                const auto shape = field.shape.empty() ? std::vector<std::uint64_t>{1} : field.shape;
                std::size_t index = 0;
                return python_nested(*field.complex_values, *field.layout, shape, 0, index);
            });
        py::class_<p::Dataset, p::Field>(m, "Dataset")
            .def(py::init<>())
            .def_readwrite("attributes", &p::Dataset::attributes)
            .def_readwrite("dimensions", &p::Dataset::dimensions);
        py::class_<p::Dimension>(m, "Dimension")
            .def(py::init<>())
            .def_readwrite("name", &p::Dimension::name)
            .def_readwrite("size", &p::Dimension::size)
            .def_readwrite("unlimited", &p::Dimension::unlimited);
        py::class_<p::Group>(m, "Group")
            .def(py::init<>())
            .def_readwrite("name", &p::Group::name)
            .def_readwrite("attributes", &p::Group::attributes)
            .def_readwrite("dimensions", &p::Group::dimensions)
            .def_readwrite("groups", &p::Group::groups)
            .def_readwrite("datasets", &p::Group::datasets)
            .def_readwrite("flags", &p::Group::flags);
        py::class_<p::Difference>(m, "Difference")
            .def_readonly("path", &p::Difference::path)
            .def_readonly("category", &p::Difference::category)
            .def_readonly("message", &p::Difference::message);
        py::class_<p::CheckResult>(m, "CheckResult")
            .def_readonly("differences", &p::CheckResult::differences)
            .def_readonly("truncated", &p::CheckResult::truncated)
            .def("matches", &p::CheckResult::matches)
            .def("to_json", &p::CheckResult::to_json);
        py::class_<p::Pattern>(m, "Pattern")
            .def(py::init<>())
            .def_readwrite("format", &p::Pattern::format)
            .def_readwrite("source", &p::Pattern::source)
            .def_readwrite("options", &p::Pattern::options)
            .def_readwrite("root", &p::Pattern::root)
            .def_static("from_dipl", &p::Pattern::from_dipl)
            .def("to_dipl", &p::Pattern::to_dipl);
        py::class_<p::Reader, PythonPatternReader, std::shared_ptr<p::Reader>>(m, "Reader")
            .def(py::init<>())
            .def("format", &p::Reader::format)
            .def("accepts", &p::Reader::accepts)
            .def("extract", &p::Reader::extract);
        py::class_<p::Extractor>(m, "Extractor")
            .def(py::init<std::filesystem::path>(), py::arg("input"))
            .def("argument_format", &p::Extractor::argument_format, py::arg("format"))
            .def("argument_options", &p::Extractor::argument_options, py::arg("options"))
            .def("argument_reader", &p::Extractor::argument_reader, py::arg("reader"), py::keep_alive<1, 2>())
            .def("formats", &p::Extractor::formats)
            .def("execute", &p::Extractor::execute);
        py::class_<p::Checker>(m, "Checker")
            .def(py::init<std::filesystem::path, std::filesystem::path>(), py::arg("input"), py::arg("pattern"))
            .def("argument_max_differences", &p::Checker::argument_max_differences)
            .def("argument_options", &p::Checker::argument_options)
            .def("argument_reader", &p::Checker::argument_reader, py::keep_alive<1, 2>())
            .def("execute", &p::Checker::execute);
        m.def("compare", &p::compare, py::arg("expected"), py::arg("actual"), py::arg("max_differences") = 200);
    }
} // namespace snt::bind::python
