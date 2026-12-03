#include "snt/c/mat.h"
#include "puq_internal.h"

#include <cstring>
#include <exception>
#include <optional>
#include <snt/api/mat_eval.h>
#include <snt/api/mat_json.h>
#include <snt/mat/matter.h>
#include <snt/mat/element.h>
#include <snt/mat/substance.h>
#include <snt/mat/material.h>
#include <snt/puq/quantity.h>
#include <stdexcept>
#include <string>

struct snt_mat_result {
    std::string json;
    explicit snt_mat_result(std::string value) : json(std::move(value)) {}
};

struct snt_mat_element { snt::mat::Element value; };
struct snt_mat_substance { snt::mat::Substance value; };
struct snt_mat_material { snt::mat::Material value; };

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

    template <typename F> int object_call(snt_mat_error* error, F&& call) {
        try { call(); clear(error); return 0; }
        catch (const std::exception& exception) { return fail(error, exception); }
    }

    snt::mat::MatterSpec native_matter(const snt_mat_matter_spec* inputs) {
        snt::mat::MatterSpec result;
        if (inputs) {
            if (inputs->number_density) result.number_density = inputs->number_density->value;
            if (inputs->mass_density) result.mass_density = inputs->mass_density->value;
            if (inputs->volume) result.volume = inputs->volume->value;
            if (inputs->mass) result.mass = inputs->mass->value;
        }
        return result;
    }

    void export_quantity(std::optional<snt::puq::Quantity> value, snt_puq_quantity** result) {
        if (!result) throw std::invalid_argument("quantity output is required");
        *result = value ? new snt_puq_quantity(std::move(*value)) : nullptr;
    }

    void export_text(const std::string& value, char* buffer, size_t capacity, size_t* required) {
        if (!required) throw std::invalid_argument("required-size output is required");
        *required = value.size() + 1;
        if (buffer || capacity) {
            if (!buffer || capacity < *required) throw std::invalid_argument("output buffer is too small");
            std::memcpy(buffer, value.c_str(), *required);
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


extern "C" int snt_mat_element_create(const char* expression, snt_mat_element** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!expression || !result) throw std::invalid_argument("expression and object output are required");
        *result = new snt_mat_element{snt::mat::Element(expression)};
    });
}

extern "C" void snt_mat_element_free(snt_mat_element* object) { delete object; }

extern "C" int snt_mat_element_to_string(const snt_mat_element* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_text(object->value.to_string(), buffer, capacity, required);
    });
}

extern "C" int snt_mat_element_set_matter(snt_mat_element* object, const snt_mat_matter_spec* inputs, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        object->value.set_matter(native_matter(inputs));
    });
}

extern "C" int snt_mat_element_get_mass(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass(), result);
    });
}

extern "C" int snt_mat_element_get_mass_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass_density(), result);
    });
}

extern "C" int snt_mat_element_get_number_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_number_density(), result);
    });
}

extern "C" int snt_mat_element_get_total_number_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_total_number_density(), result);
    });
}

extern "C" int snt_mat_element_get_volume(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_volume(), result);
    });
}

extern "C" int snt_mat_element_get_component_mass(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_component_mass(), result);
    });
}

extern "C" int snt_mat_element_protons(const snt_mat_element* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.protons();
    });
}

extern "C" int snt_mat_element_neutrons(const snt_mat_element* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.neutrons();
    });
}

extern "C" int snt_mat_element_electrons(const snt_mat_element* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.electrons();
    });
}

extern "C" int snt_mat_substance_create(const char* expression, snt_mat_substance** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!expression || !result) throw std::invalid_argument("expression and object output are required");
        *result = new snt_mat_substance{snt::mat::Substance(expression)};
    });
}

extern "C" void snt_mat_substance_free(snt_mat_substance* object) { delete object; }

extern "C" int snt_mat_substance_to_string(const snt_mat_substance* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_text(object->value.to_string(), buffer, capacity, required);
    });
}

extern "C" int snt_mat_substance_set_matter(snt_mat_substance* object, const snt_mat_matter_spec* inputs, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        object->value.set_matter(native_matter(inputs));
    });
}

extern "C" int snt_mat_substance_get_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass(), result);
    });
}

extern "C" int snt_mat_substance_get_mass_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass_density(), result);
    });
}

extern "C" int snt_mat_substance_get_number_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_number_density(), result);
    });
}

extern "C" int snt_mat_substance_get_total_number_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_total_number_density(), result);
    });
}

extern "C" int snt_mat_substance_get_volume(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_volume(), result);
    });
}

extern "C" int snt_mat_substance_get_component_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_component_mass(), result);
    });
}

extern "C" int snt_mat_substance_get_composite_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_composite_mass(), result);
    });
}

extern "C" int snt_mat_substance_protons(const snt_mat_substance* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.protons();
    });
}

extern "C" int snt_mat_substance_neutrons(const snt_mat_substance* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.neutrons();
    });
}

extern "C" int snt_mat_substance_electrons(const snt_mat_substance* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.electrons();
    });
}

extern "C" int snt_mat_material_create(const char* expression, snt_mat_material** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!expression || !result) throw std::invalid_argument("expression and object output are required");
        *result = new snt_mat_material{snt::mat::Material(expression)};
    });
}

extern "C" void snt_mat_material_free(snt_mat_material* object) { delete object; }

extern "C" int snt_mat_material_to_string(const snt_mat_material* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_text(object->value.to_string(), buffer, capacity, required);
    });
}

extern "C" int snt_mat_material_set_matter(snt_mat_material* object, const snt_mat_matter_spec* inputs, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        object->value.set_matter(native_matter(inputs));
    });
}

extern "C" int snt_mat_material_get_mass(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass(), result);
    });
}

extern "C" int snt_mat_material_get_mass_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_mass_density(), result);
    });
}

extern "C" int snt_mat_material_get_number_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_number_density(), result);
    });
}

extern "C" int snt_mat_material_get_total_number_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_total_number_density(), result);
    });
}

extern "C" int snt_mat_material_get_volume(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_volume(), result);
    });
}

extern "C" int snt_mat_material_get_composite_mass(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!object) throw std::invalid_argument("MAT object is required");
        export_quantity(object->value.get_composite_mass(), result);
    });
}

extern "C" int snt_mat_material_protons(const snt_mat_material* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.protons();
    });
}

extern "C" int snt_mat_material_neutrons(const snt_mat_material* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.neutrons();
    });
}

extern "C" int snt_mat_material_electrons(const snt_mat_material* object, double* result, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !result) throw std::invalid_argument("MAT object and output are required");
        *result = object->value.electrons();
    });
}

extern "C" int snt_mat_substance_add(snt_mat_substance* object, const char* expression, int proportion, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !expression) throw std::invalid_argument("MAT object and expression are required");
        object->value.add(expression, proportion);
    });
}

extern "C" int snt_mat_material_add(snt_mat_material* object, const char* expression, double proportion, snt_mat_error* error) {
    return object_call(error, [&] {
        if (!object || !expression) throw std::invalid_argument("MAT object and expression are required");
        object->value.add(expression, proportion);
    });
}

extern "C" int snt_mat_material_create_with_norm(const char* expression, snt_mat_norm normalization, snt_mat_material** result, snt_mat_error* error) {
    if (result) *result = nullptr;
    return object_call(error, [&] {
        if (!expression || !result) throw std::invalid_argument("expression and object output are required");
        snt::mat::Norm norm;
        switch (normalization) {
        case SNT_MAT_NUMBER: norm = snt::mat::Norm::NUMBER; break;
        case SNT_MAT_NUMBER_FRACTION: norm = snt::mat::Norm::NUMBER_FRACTION; break;
        case SNT_MAT_MASS_FRACTION: norm = snt::mat::Norm::MASS_FRACTION; break;
        default: throw std::invalid_argument("unknown normalization mode");
        }
        *result = new snt_mat_material{snt::mat::Material(expression, norm)};
    });
}
