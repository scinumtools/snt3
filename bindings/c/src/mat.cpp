#include "snt/c/mat.h"

#include <cstring>
#include <exception>
#include <optional>
#include <snt/api/mat_eval.h>
#include <snt/api/mat_json.h>
#include <snt/mat/matter.h>
#include <snt/puq/quantity.h>
#include <stdexcept>
#include <string>

struct snt_mat_result {
    std::string json;
    explicit snt_mat_result(std::string value) : json(std::move(value)) {}
};

namespace {
    thread_local std::string last;

    int fail(snt_mat_error* error, const std::exception& exception) {
        last = exception.what();
        if (error) {
            error->code = 1;
            error->message = last.c_str();
        }
        return 1;
    }

    void clear(snt_mat_error* error) {
        if (error) {
            error->code = 0;
            error->message = nullptr;
        }
    }

    std::optional<snt::puq::Quantity> quantity(const char* expression) {
        if (!expression || !*expression)
            return std::nullopt;
        return snt::puq::Quantity(expression);
    }

    snt::mat::MatterSpec matter(
        const char* number_density, const char* mass_density, const char* volume, const char* mass
    ) {
        snt::mat::MatterSpec spec;
        spec.number_density = quantity(number_density);
        spec.mass_density = quantity(mass_density);
        spec.volume = quantity(volume);
        spec.mass = quantity(mass);
        return spec;
    }
} // namespace

extern "C" int snt_mat_element_eval(
    const char* expression,
    const int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
) {
    try {
        if (!expression || !result)
            throw std::invalid_argument("expression and output are required");
        *result = nullptr;
        snt::api::MATElement command(expression);
        command.argument_natural(natural != 0);
        command.argument_matter(matter(number_density, mass_density, volume, mass));
        const auto evaluated = command.execute();
        *result = new snt_mat_result(snt::api::mat_element_json(evaluated));
        clear(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_mat_substance_eval(
    const char* expression,
    const int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
) {
    try {
        if (!expression || !result)
            throw std::invalid_argument("expression and output are required");
        *result = nullptr;
        snt::api::MATSubstance command(expression);
        command.argument_natural(natural != 0);
        command.argument_matter(matter(number_density, mass_density, volume, mass));
        const auto evaluated = command.execute();
        *result = new snt_mat_result(snt::api::mat_substance_json(evaluated));
        clear(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_mat_material_eval(
    const char* expression,
    const char* normalization,
    const int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
) {
    try {
        if (!expression || !result)
            throw std::invalid_argument("expression and output are required");
        *result = nullptr;
        snt::api::MATMaterial command(expression);
        command.argument_normalization(normalization ? normalization : "number_fraction");
        command.argument_natural(natural != 0);
        command.argument_matter(matter(number_density, mass_density, volume, mass));
        const auto evaluated = command.execute();
        *result = new snt_mat_result(snt::api::mat_material_json(evaluated));
        clear(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_mat_result_json(
    const snt_mat_result* result, char* buffer, const size_t capacity, size_t* required, snt_mat_error* error
) {
    try {
        if (!result || !required)
            throw std::invalid_argument("result and required size are required");
        *required = result->json.size() + 1;
        if (!buffer || capacity == 0) {
            clear(error);
            return 0;
        }
        if (capacity < *required)
            throw std::invalid_argument("output buffer is too small");
        std::memcpy(buffer, result->json.c_str(), *required);
        clear(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" void snt_mat_result_free(snt_mat_result* result) {
    delete result;
}
