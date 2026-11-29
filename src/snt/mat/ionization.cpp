#include <algorithm>
#include <snt/mat/ionization_table.h>
#include <utility>

namespace snt::mat {

    const IonizationEnergy* find_ionization_energy(unsigned int protons, unsigned int initial_charge) {
        const auto& rows = detail::IONIZATION_DATA;
        const auto key = std::make_pair(protons, initial_charge);
        const auto it = std::lower_bound(rows.begin(), rows.end(), key, [](const auto& row, const auto& target) {
            return std::make_pair(row.protons, row.initial_charge) < target;
        });
        if (it == rows.end() || it->protons != protons || it->initial_charge != initial_charge)
            return nullptr;
        return &*it;
    }

    std::string_view ionization_data_version() {
        return detail::IONIZATION_VERSION;
    }

    std::optional<double> cumulative_ionization_energy(unsigned int protons, unsigned int charge) {
        if (protons == 0 || charge > protons)
            return std::nullopt;
        long double total = 0;
        for (unsigned int stage = 0; stage < charge; ++stage) {
            const auto* row = find_ionization_energy(protons, stage);
            if (row == nullptr || !row->energy_eV)
                return std::nullopt;
            total += *row->energy_eV;
        }
        return static_cast<double>(total);
    }

} // namespace snt::mat
