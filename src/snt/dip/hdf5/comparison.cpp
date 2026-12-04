#include <snt/dip/comparison.h>
#include <snt/dip/environment.h>
#include <utility>

namespace snt::dip {

    ComparisonResult compare_diph5(
        const std::filesystem::path& before, const std::filesystem::path& after, const ComparisonOptions& options
    ) {
        Environment old_env;
        Environment new_env;
        old_env.load(before);
        new_env.load(after);
        return compare(old_env, new_env, options);
    }

    Comparison::Comparison(
        const std::filesystem::path& before, const std::filesystem::path& after, const ComparisonOptions& options
    )
        : result_(compare_diph5(before, after, options)) {}

} // namespace snt::dip
