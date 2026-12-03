#include "puq_internal.h"

#include <cstring>
#include <exception>
#include <snt/puq/calc/calculator.h>
#include <snt/puq/quantity.h>
#include <stdexcept>
#include <string>

namespace {
    thread_local std::string last;
    int fail(snt_puq_error* e, const std::exception& x) {
        last = x.what();
        if (e) {
            e->code = 1;
            e->message = last.c_str();
        }
        return 1;
    }
} // namespace
extern "C" int snt_puq_quantity_create(const char* expression, snt_puq_quantity** result, snt_puq_error* error) {
    if (result) *result = nullptr;
    try {
        if (!expression || !result) throw std::invalid_argument("expression and output are required");
        *result = new snt_puq_quantity(snt::puq::Quantity(expression));
        if (error) *error = {0, nullptr};
        return 0;
    } catch (const std::exception& exception) { return fail(error, exception); }
}
extern "C" int snt_puq_quantity_create_value(double value, const char* units, snt_puq_quantity** result, snt_puq_error* error) {
    if (result) *result = nullptr;
    try {
        if (!units || !result) throw std::invalid_argument("units and output are required");
        *result = new snt_puq_quantity(snt::puq::Quantity(value, units));
        if (error) *error = {0, nullptr};
        return 0;
    } catch (const std::exception& exception) { return fail(error, exception); }
}
extern "C" int snt_puq_quantity_to_string(
    const snt_puq_quantity* quantity, char* buffer, size_t capacity, size_t* required, snt_puq_error* error
) {
    try {
        if (!quantity || !required) throw std::invalid_argument("quantity and required-size output are required");
        const auto text = quantity->value.to_string();
        *required = text.size() + 1;
        if (buffer || capacity) {
            if (!buffer || capacity < *required) throw std::invalid_argument("output buffer is too small");
            std::memcpy(buffer, text.c_str(), *required);
        }
        if (error) *error = {0, nullptr};
        return 0;
    } catch (const std::exception& exception) { return fail(error, exception); }
}
extern "C" int snt_puq_quantity_get_value(const snt_puq_quantity* quantity, double* result, snt_puq_error* error) {
    try {
        if (!quantity || !result) throw std::invalid_argument("quantity and value output are required");
        const auto& value = quantity->value.measurement.result.estimate;
        if (!value || value->get_size() != 1) throw std::invalid_argument("quantity is not a scalar");
        *result = snt::val::ArrayValueFloat64(value.get()).get_value(0);
        if (error) *error = {0, nullptr};
        return 0;
    } catch (const std::exception& exception) { return fail(error, exception); }
}
extern "C" int snt_puq_quantity_eval(const char* expr, snt_puq_quantity** out, snt_puq_error* e) {
    try {
        if (!expr || !out)
            throw std::invalid_argument("expression and output are required");
        *out = new snt_puq_quantity(snt::puq::Calculator().eval(expr).value);
        if (e) {
            e->code = 0;
            e->message = nullptr;
        }
        return 0;
    } catch (const std::exception& x) {
        return fail(e, x);
    }
}
extern "C" int snt_puq_quantity_convert(const snt_puq_quantity* q, const char* units, snt_puq_quantity** out, snt_puq_error* e) {
    try {
        if (!q || !units || !out)
            throw std::invalid_argument("quantity, units, and output are required");
        *out = new snt_puq_quantity(q->value.convert(units));
        if (e) {
            e->code = 0;
            e->message = nullptr;
        }
        return 0;
    } catch (const std::exception& x) {
        return fail(e, x);
    }
}
extern "C" int snt_puq_quantity_format(const snt_puq_quantity* q, char* buf, size_t n, snt_puq_error* e) {
    try {
        if (!q || !buf || !n)
            throw std::invalid_argument("quantity, buffer, and capacity are required");
        auto s = q->value.to_string();
        if (s.size() + 1 > n)
            throw std::invalid_argument("output buffer is too small");
        std::memcpy(buf, s.c_str(), s.size() + 1);
        if (e) {
            e->code = 0;
            e->message = nullptr;
        }
        return 0;
    } catch (const std::exception& x) {
        return fail(e, x);
    }
}
extern "C" void snt_puq_quantity_free(snt_puq_quantity* q) {
    delete q;
}
