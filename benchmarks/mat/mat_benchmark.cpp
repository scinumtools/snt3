#include <benchmark/benchmark.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/settings.h>
#include <snt/mat/substance.h>

#include <cmath>
#include <stdexcept>

namespace {
    using namespace snt;

    void check_mass(const puq::Quantity& mass) {
        const double value = mat::quantity_value(mass, mat::MAT_UNIT_ATOMIC_MASS);
        if (!std::isfinite(value) || value <= 0)
            throw std::runtime_error("MAT benchmark produced an invalid mass");
    }

    void BM_ElementConstruct(benchmark::State& state, const char* expression, double protons) {
        const mat::Element checked(expression);
        check_mass(checked.get_component_mass());
        if (checked.protons() != protons)
            throw std::runtime_error("MAT benchmark produced an unexpected element");
        for (auto _ : state) {
            mat::Element element(expression);
            benchmark::DoNotOptimize(element);
        }
    }

    void BM_SubstanceConstruct(benchmark::State& state, const char* expression, double protons) {
        const mat::Substance checked(expression);
        check_mass(checked.get_component_mass());
        if (checked.protons() != protons)
            throw std::runtime_error("MAT benchmark produced an unexpected substance");
        for (auto _ : state) {
            mat::Substance substance(expression);
            benchmark::DoNotOptimize(substance);
        }
    }

    void BM_SubstanceConstructMap(benchmark::State& state) {
        const mat::ElementMap composition{{"H", 2}, {"O", 1}};
        const mat::Substance checked(composition);
        const double mass = mat::quantity_value(checked.get_component_mass(), mat::MAT_UNIT_ATOMIC_MASS);
        const double expected = mat::quantity_value(mat::Substance("H2O").get_component_mass(), mat::MAT_UNIT_ATOMIC_MASS);
        if (std::abs(mass - expected) > 1e-12 || checked.protons() != 10)
            throw std::runtime_error("Map and expression substance construction disagree");
        for (auto _ : state) {
            mat::Substance substance(composition);
            benchmark::DoNotOptimize(substance);
        }
    }

    void BM_MaterialConstruct(benchmark::State& state, bool from_map) {
        const mat::SubstanceMap composition{{"H2O", 0.7}, {"NaCl", 0.3}};
        const char* expression = "0.7 <H2O> + 0.3 <NaCl>";
        const mat::Material checked(composition);
        const mat::Material parsed(expression);
        const double mass = mat::quantity_value(checked.get_composite_mass(), mat::MAT_UNIT_ATOMIC_MASS);
        const double expected = mat::quantity_value(parsed.get_composite_mass(), mat::MAT_UNIT_ATOMIC_MASS);
        if (std::abs(mass - expected) > 1e-12 || checked.components().size() != 2)
            throw std::runtime_error("Map and expression material construction disagree");
        for (auto _ : state) {
            auto material = from_map ? mat::Material(composition) : mat::Material(expression);
            benchmark::DoNotOptimize(material);
        }
    }

    void BM_SubstanceReadMass(benchmark::State& state) {
        const mat::Substance water("H2O");
        for (auto _ : state) {
            auto mass = water.get_component_mass();
            benchmark::DoNotOptimize(mass);
        }
    }

    void BM_MaterialCompositeData(benchmark::State& state) {
        const mat::Material material("0.7 <H2O> + 0.3 <NaCl>");
        for (auto _ : state) {
            auto data = material.data_composite();
            benchmark::DoNotOptimize(data);
        }
    }

    void BM_SubstanceMatterData(benchmark::State& state) {
        const mat::Substance water("H2O");
        for (auto _ : state) {
            auto data = water.data_matter();
            benchmark::DoNotOptimize(data);
        }
    }
}

BENCHMARK_CAPTURE(BM_ElementConstruct, hydrogen, "H", 1);
BENCHMARK_CAPTURE(BM_ElementConstruct, iron_natural, "Fe", 26);
BENCHMARK_CAPTURE(BM_ElementConstruct, iron_isotope, "Fe{56}", 26);
BENCHMARK_CAPTURE(BM_SubstanceConstruct, water, "H2O", 10);
BENCHMARK_CAPTURE(BM_SubstanceConstruct, glucose, "C6H12O6", 96);
BENCHMARK_CAPTURE(BM_SubstanceConstruct, calcium_phosphate, "Ca3(PO4)2", 154);
BENCHMARK(BM_SubstanceConstructMap);
BENCHMARK_CAPTURE(BM_MaterialConstruct, expression, false);
BENCHMARK_CAPTURE(BM_MaterialConstruct, map, true);
BENCHMARK(BM_SubstanceReadMass);
BENCHMARK(BM_MaterialCompositeData);
BENCHMARK(BM_SubstanceMatterData);

BENCHMARK_MAIN();
