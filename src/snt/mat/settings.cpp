#include <algorithm>
#include <cctype>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/val/values.h>

namespace snt::mat {

    Norm norm_from_string(const std::string& value) {
        std::string normalized;
        normalized.reserve(value.size());
        for (const char c : value) {
            if (c == '-' || c == ' ')
                normalized.push_back('_');
            else
                normalized.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        while (!normalized.empty() && normalized.front() == '_')
            normalized.erase(normalized.begin());
        while (!normalized.empty() && normalized.back() == '_')
            normalized.pop_back();

        if (normalized == "number")
            return Norm::NUMBER;
        if (normalized == "number_fraction" || normalized == "number_fractions")
            return Norm::NUMBER_FRACTION;
        if (normalized == "mass_fraction" || normalized == "mass_fractions")
            return Norm::MASS_FRACTION;

        throw mat::SyntaxException(
            "Unknown normalization mode",
            "The normalization mode `" + value + "` is not supported.",
            "Use `number`, `number_fraction`, or `mass_fraction`.",
            __FILE__,
            __LINE__
        );
    }

    std::string_view to_string(Norm norm) {
        switch (norm) {
        case Norm::NUMBER:
            return "number";
        case Norm::NUMBER_FRACTION:
            return "number_fraction";
        case Norm::MASS_FRACTION:
            return "mass_fraction";
        }
        throw mat::SyntaxException(
            "Unknown normalization mode",
            "The normalization mode could not be converted to a string.",
            "Use a valid MAT normalization mode.",
            __FILE__,
            __LINE__
        );
    }

    double quantity_estimate(const puq::Quantity& quantity) {
        if (quantity.size() != 1)
            throw mat::MatterException(
                "Scalar quantity required",
                "MAT requires a single value for each physical quantity.",
                "Supply a scalar quantity rather than an array.",
                __FILE__,
                __LINE__
            );
        return val::ArrayValueFloat64(quantity.measurement.result.estimate.get()).get_value(0);
    }

    double quantity_value(const puq::Quantity& quantity, std::string_view unit) {
        return quantity_estimate(quantity.convert(std::string(unit)));
    }

} // namespace snt::mat
