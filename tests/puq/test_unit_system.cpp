#include "pch_tests.h"

#include <snt/puq/converter.h>
#include <snt/puq/exceptions.h>
#include <snt/puq/quantity.h>
#include <snt/puq/systems/unit_system.h>
#include <snt/puq/to_string.h>
#include <thread>

using namespace snt;

TEST(UnitSystem, ActiveSystemAndNestingAreIndependentAcrossThreads) {
    if constexpr (!puq::Config::use_system_eus) {
        GTEST_SKIP() << "US unit system is disabled";
        return;
    }
    puq::UnitSystem parent(puq::SystemType::US);
    std::thread worker([] {
        EXPECT_EQ(puq::UnitSystem::current.type, puq::SystemType::SI);
        EXPECT_NO_THROW(puq::Quantity("1*u"));
        {
            puq::UnitSystem outer(puq::SystemType::US);
            {
                puq::UnitSystem inner(puq::SystemType::SI);
                EXPECT_EQ(puq::UnitSystem::current.type, puq::SystemType::SI);
            }
            EXPECT_EQ(puq::UnitSystem::current.type, puq::SystemType::US);
        }
        EXPECT_EQ(puq::UnitSystem::current.type, puq::SystemType::SI);
    });
    worker.join();
    EXPECT_EQ(puq::UnitSystem::current.type, puq::SystemType::US);
}

TEST(UnitSystem, CustomUnitsAreIndependentAcrossThreads) {
    puq::UnitSystem parent(puq::SystemType::SI);
    puq::UnitSystem::set_custom_unit("threadunit", "2*m");
    std::thread worker([] {
        EXPECT_THROW(puq::Quantity("1*threadunit"), puq::ParserException);
        EXPECT_NO_THROW(puq::UnitSystem::set_custom_unit("threadunit", "3*m"));
        EXPECT_EQ(puq::Quantity("1*threadunit").convert("m").to_string(), "3*m");
    });
    worker.join();
    EXPECT_EQ(puq::Quantity("1*threadunit").convert("m").to_string(), "2*m");
    puq::UnitSystem::current.custom->UnitList.erase("threadunit");
    puq::UnitSystem::current.custom->DimensionMap.erase("threadunit");
}

TEST(UnitSystem, PrintUnitSystem) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q("23*cm");
    EXPECT_EQ(q.unit_system(), "SI");

    q = puq::Quantity("23*cm", puq::SystemType::ESU);
    EXPECT_EQ(q.unit_system(), "ESU");

    puq::UnitSystem us(puq::SystemType::AU);
    q = puq::Quantity("3*E_h");
    EXPECT_EQ(q.unit_system(), "AU");
}

TEST(UnitSystem, RydbergInAtomicUnits) {
    if constexpr (!puq::Config::use_system_nus) {
        GTEST_SKIP() << "Natural unit systems are disabled";
        return;
    }

    const puq::Quantity rydberg("1*Ry", puq::SystemType::AU);
    const puq::Quantity hartree("1*E_h", puq::SystemType::AU);
    const auto half_hartree = rydberg.convert("E_h", puq::SystemType::AU);
    const auto two_rydberg = hartree.convert("Ry", puq::SystemType::AU);
    const auto* half = dynamic_cast<const val::ArrayValue<double>*>(half_hartree.measurement.result.estimate.get());
    const auto* two = dynamic_cast<const val::ArrayValue<double>*>(two_rydberg.measurement.result.estimate.get());
    ASSERT_NE(half, nullptr);
    ASSERT_NE(two, nullptr);
    EXPECT_NEAR(half->get_values().at(0), 0.5, 1e-12);
    EXPECT_NEAR(two->get_values().at(0), 2.0, 1e-12);

    const auto& au_map = puq::SystemData::AU.DimensionMap;
    EXPECT_DOUBLE_EQ(au_map.at("Ry").estimate, 0.5 * au_map.at("E_h").estimate);
    EXPECT_DOUBLE_EQ(au_map.at("Ry").uncertainty, 0.5 * au_map.at("E_h").uncertainty);
}

TEST(UnitSystem, DimensionlessInformationUnits) {
    const auto& si_map = puq::SystemData::SI.DimensionMap;
    for (const auto* symbol :
         {"bit", "byte", "kB", "MB", "GB", "TB", "PB", "EB", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"}) {
        const auto& unit = si_map.at(symbol);
        EXPECT_EQ(unit.dimensions, si_map.at("%").dimensions) << symbol;
        EXPECT_DOUBLE_EQ(unit.uncertainty, 0.0) << symbol;
    }

    EXPECT_EQ(puq::to_string(puq::Converter("byte", "bit").convert(1)), "8");
    EXPECT_EQ(puq::to_string(puq::Converter("MB", "bit").convert(1)), "8e6");
    EXPECT_EQ(puq::to_string(puq::Converter("MiB", "bit").convert(1)), "8.38861e6");
    EXPECT_EQ(puq::to_string(puq::Converter("MiB", "MB").convert(1)), "1.04858");
    EXPECT_EQ(puq::to_string(puq::Converter("kbyte", "kB").convert(1)), "1");
}

TEST(UnitSystem, DirectSetting) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2;

    q1 = puq::Quantity("34*statA", puq::SystemType::ESU); // set unit system using an abbreviation
    EXPECT_EQ(q1.to_string(), "34*statA");

    q1 = puq::Quantity(34, "statA", puq::SystemType::ESU); // explicitely state the unit system
    q2 = q1.convert("Fr/ms", puq::SystemType::ESU);
    EXPECT_EQ(q2.to_string(), "0.034*Fr*ms-1");
}

TEST(UnitSystem, EnvironmentSetting) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2;

    puq::UnitSystem us(puq::SystemType::ESU); // set a default unit system environment

    q1 = puq::Quantity(34, "statA"); // ESU units are available by default
    q2 = q1.convert("Fr/ms");
    EXPECT_EQ(q2.to_string(), "0.034*Fr*ms-1");

    us.close(); // switch to previous system
    EXPECT_THROW(us.close(), puq::SystemException);

    EXPECT_THROW(puq::Quantity(2, "statA"), puq::ParserException); // ESU is no more available

    q1 = puq::Quantity(2, "A");
    EXPECT_EQ(q1.to_string(), "2*A"); // SI is available
}

TEST(UnitSystem, FormatConversion) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q("J"), r;

    r = q.convert(puq::Format::Base::MKS);
    EXPECT_EQ(r.to_string(), "m2*kg*s-2");

    r = q.convert(puq::Format::Base::MGS);
    EXPECT_EQ(r.to_string(), "1e3*m2*g*s-2");

    r = q.convert(puq::Format::Base::CGS);
    EXPECT_EQ(r.to_string(), "1e7*cm2*g*s-2");

    if constexpr (puq::Config::use_system_eus) {
        // q is implicitely converted into MGS format,
        // because unit J does not exist in US unit system
        r = q.convert(puq::Format::Base::FPS, puq::SystemType::US);
        EXPECT_EQ(r.to_string(), "23.7304*ft2*lb*s-2");

        // explicitely what happens above
        r = q.convert(puq::Format::Base::MGS);
        r = r.convert(puq::Format::Base::FPS, puq::SystemType::US);
        EXPECT_EQ(r.to_string(), "23.7304*ft2*lb*s-2");
    }
}

TEST(UnitSystem, DirectConversionESU) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(34, "J", puq::SystemType::SI); // convert using expression
    q2 = q1.convert("erg", puq::SystemType::ESU);
    EXPECT_EQ(q2.to_string(), "3.4e8*erg");

    q1 = puq::Quantity(34, "J", puq::SystemType::SI); // convert using Quantity/Measurement
    q2 = puq::Quantity("erg", puq::SystemType::ESU);
    q3 = q1.convert(q2);
    EXPECT_EQ(q3.to_string(), "3.4e8*erg");

    if constexpr (puq::Config::preprocess_system) {
        q1 = puq::Quantity(34, "J");
        q2 = q1.convert("ESU_erg");
        EXPECT_EQ(q2.to_string(), "3.4e8*erg");
    }
}

TEST(UnitSystem, ContextConversionESU) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(20, "statA", puq::SystemType::ESU);
    q2 = q1.convert("A", puq::SystemType::SI, "I"); // specify conversion context
    EXPECT_EQ(q2.to_string(), "6.67128e-9*A");

    q1 = puq::Quantity("6.671282e-10*A", puq::SystemType::SI);
    q2 = q1.convert("statA", puq::SystemType::ESU, "I"); // inverse conversion
    EXPECT_EQ(q2.to_string(), "2*statA");

    q1 = puq::Quantity("1.13412e-08*A", puq::SystemType::SI); // error without given context
    EXPECT_THROW(q1.convert("statA", puq::SystemType::ESU), puq::SystemException);

    q1 = puq::Quantity(1, "statT", puq::SystemType::ESU);
    q2 = q1.convert("T", puq::SystemType::SI, "B"); // specify conversion context
    EXPECT_EQ(q2.to_string(), "2.99792e6*T");

    q1 = puq::Quantity(1, "erg", puq::SystemType::ESU); // quantities that do not need a conversion context
    q2 = q1.convert("J", puq::SystemType::SI, "E");     // with a context
    EXPECT_EQ(q2.to_string(), "1e-7*J");
    q2 = q1.convert("J", puq::SystemType::SI); // without a context
    EXPECT_EQ(q2.to_string(), "1e-7*J");

    if constexpr (puq::Config::preprocess_system) {
        // throw an error if preprocessor system does not match selected system
        q1 = puq::Quantity("6.671282e-10*A");
        EXPECT_THROW(q1.convert("ESU_statA", puq::SystemType::SI, "I"), puq::SystemException);
    }
}

TEST(UnitSystem, ContextConversionPreservesAbsoluteUncertainty) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    // 1 statA = 3.335641e-10 A. Both the estimate and its absolute
    // uncertainty must scale by the same factor when changing systems.
    const puq::Quantity original(20.0, 0.5, "statA", puq::SystemType::ESU);
    const auto converted = original.convert("A", puq::SystemType::SI, "I");
    const auto* estimate = dynamic_cast<const val::ArrayValue<double>*>(converted.measurement.result.estimate.get());
    const auto* uncertainty =
        dynamic_cast<const val::ArrayValue<double>*>(converted.measurement.result.uncertainty.get());
    ASSERT_NE(estimate, nullptr);
    ASSERT_NE(uncertainty, nullptr);
    EXPECT_NEAR(estimate->get_values().at(0), 20.0 * 3.335641e-10, 1e-14);
    EXPECT_NEAR(uncertainty->get_values().at(0), 0.5 * 3.335641e-10, 1e-15);

    const auto restored = converted.convert("statA", puq::SystemType::ESU, "I");
    const auto* restored_estimate =
        dynamic_cast<const val::ArrayValue<double>*>(restored.measurement.result.estimate.get());
    const auto* restored_uncertainty =
        dynamic_cast<const val::ArrayValue<double>*>(restored.measurement.result.uncertainty.get());
    ASSERT_NE(restored_estimate, nullptr);
    ASSERT_NE(restored_uncertainty, nullptr);
    EXPECT_NEAR(restored_estimate->get_values().at(0), 20.0, 1e-4);
    EXPECT_NEAR(restored_uncertainty->get_values().at(0), 0.5, 1e-5);
}

TEST(UnitSystem, ContextConversionSRU) {
    if constexpr (!puq::Config::use_system_nus) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(1, "<E>", puq::SystemType::SRU);
    q2 = q1.convert("<E>", puq::SystemType::SI, "E");
    EXPECT_EQ(q2.to_string(), "8.98755e16*<E>");

    q1 = puq::Quantity(1, "<L_ome>", puq::SystemType::SRU);
    q2 = q1.convert("<L_ome>", puq::SystemType::SI, "L_ome");
    EXPECT_EQ(q2.to_string(), "2.99792e8*<L_ome>");
}

TEST(UnitSystem, ContextConversionGRU) {
    if constexpr (!puq::Config::use_system_nus) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(1, "<E>", puq::SystemType::GRU);
    q2 = q1.convert("<E>", puq::SystemType::SI, "E");
    EXPECT_EQ(q2.to_string(), "1.60218e-10*<E>");

    q1 = puq::Quantity(1, "<L_ome>", puq::SystemType::GRU);
    q2 = q1.convert("<L_ome>", puq::SystemType::SI, "L_ome");
    EXPECT_EQ(q2.to_string(), "1.05457e-34*<L_ome>");
}

TEST(UnitSystem, ContextConversionGEO) {
    if constexpr (!puq::Config::use_system_nus) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(1, "m*{#c}2/{#G}", puq::SystemType::GEO);
    q1 = q1.convert(puq::Format::Base::MKS);
    EXPECT_EQ(q1.to_string(), "1.346591(30)e27*kg");

    q1 = puq::Quantity(1, "<E>", puq::SystemType::GEO);
    q2 = q1.convert("<E>", puq::SystemType::SI, "E");
    EXPECT_EQ(q2.to_string(), "1.210256(27)e44*<E>");

    q1 = puq::Quantity(1, "<L_ome>", puq::SystemType::GEO);
    q2 = q1.convert("<L_ome>", puq::SystemType::SI, "L_ome");
    EXPECT_EQ(q2.to_string(), "4.036978(91)e35*<L_ome>");
}
