#ifndef SNT_C_COMPARISON_INTERNAL_H
#define SNT_C_COMPARISON_INTERNAL_H
#include <snt/dip/comparison.h>
#include <string>
#include <utility>
#include <vector>

struct snt_dip_comparison {
    snt::dip::ComparisonResult result;
    std::vector<std::string> field_names;

    explicit snt_dip_comparison(snt::dip::ComparisonResult value) : result(std::move(value)) {
        field_names.reserve(result.differences.size());
        for (const auto& difference : result.differences) {
            std::string names;
            for (const auto& field : difference.fields) {
                if (!names.empty())
                    names += ',';
                names += field;
            }
            field_names.push_back(std::move(names));
        }
    }
};
#endif
