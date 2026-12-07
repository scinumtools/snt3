#include "pch_tests.h"

#include <snt/puq/converter.h>
#include <snt/puq/quantity.h>
#include <snt/val/values.h>
#include <sstream>

using namespace snt;

TEST(Quantity, QuoteUnitSymbolsRemainAvailableInsideGroups) {
    const auto arcminute = puq::Quantity("(1*')", puq::SystemType::SI).convert("deg");
    const auto arcsecond = puq::Quantity("(1*'')", puq::SystemType::SI).convert("deg");
    const auto foot = puq::Quantity("(1*')", puq::SystemType::US).convert("m", puq::SystemType::SI);
    const auto inch = puq::Quantity("(1*'')", puq::SystemType::US).convert("m", puq::SystemType::SI);
    const auto value = [](const puq::Quantity& quantity) {
        return val::ArrayValueFloat64(quantity.measurement.result.estimate.get()).get_value(0);
    };
    EXPECT_NEAR(value(arcminute), 1.0 / 60, 1e-14);
    EXPECT_NEAR(value(arcsecond), 1.0 / 3600, 1e-14);
    EXPECT_NEAR(value(foot), 0.3048, 1e-14);
    EXPECT_NEAR(value(inch), 0.0254, 1e-14);
}

TEST(Quantity, Initialization) {

    puq::Quantity q; // default initialization
    EXPECT_EQ(q.to_string(), "1");

    q = puq::Quantity(1.23); // measurement result
    EXPECT_EQ(q.to_string(), "1.23");

    q = puq::Quantity(1.2, {{"k", "m", 3}}); // measurement result and dimensions
    EXPECT_EQ(q.to_string(), "1.2*km3");

    puq::Measurement uv(1.2, {{"k", "m", 3}});
    q = puq::Quantity(uv); // Measurement
    EXPECT_EQ(q.to_string(), "1.2*km3");

    q = puq::Quantity("23.34*g/cm3"); // from a unit expression
    EXPECT_EQ(q.to_string(), "23.34*g*cm-3");

    q = puq::Quantity(1.23, "g/cm3"); // measurement result and a unit expression
    EXPECT_EQ(q.to_string(), "1.23*g*cm-3");

    q = puq::Quantity(1.23, "2*km3"); // measurement result and a unit expression with a number
    EXPECT_EQ(q.to_string(), "2.46*km3");

    std::vector<double> arr({2, 3, 4, 5});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    q = puq::Quantity(std::move(val), "km");
    EXPECT_EQ(q.to_string(), "[2, 3, 4, 5]*km");

    q = puq::Quantity("34*J");
    std::stringstream ss;
    ss << q; // cast quantity as a string into a stream
    EXPECT_EQ(ss.str(), "34*J");
}

TEST(Quantity, InitializationErrors) {

    puq::Quantity q(1.23, 0.01); // measurement results with errors
    EXPECT_EQ(q.to_string(), "1.230(10)");

    q = puq::Quantity(1.23, 0.01, "km3"); // measurement result, errors and dimensions
    EXPECT_EQ(q.to_string(), "1.230(10)*km3");

    q = puq::Quantity(1.23, 0.01, "2*km3"); // measurement result, errors and dimensions with a number
    EXPECT_EQ(q.to_string(), "2.460(20)*km3");

    q = puq::Quantity("3.40(10)*km3"); // unit expression
    EXPECT_EQ(q.to_string(), "3.40(10)*km3");

    if constexpr (puq::Config::preprocess_symbols) {
        q = puq::Quantity("6.23537(39)×10−12*C4⋅m4⋅J−3");
        EXPECT_EQ(q.to_string(), "6.23537(39)e-12*C4*m4*J-3");

        q = puq::Quantity("8.8541878188(14)×10−12*F⋅m−1");
        EXPECT_EQ(q.to_string(), "8.8541878188(14)e-12*F*m-1");
    }

    std::vector<double> arr1({2, 3, 4, 5});
    std::vector<double> arr2({0.2, 0.3, 0.4, 0.5});
    val::BaseValue::PointerType vm = std::make_unique<val::ArrayValueFloat64>(arr1);
    val::BaseValue::PointerType ve = std::make_unique<val::ArrayValueFloat64>(arr2);
    q = puq::Quantity(std::move(vm), std::move(ve), "km");
    EXPECT_EQ(q.to_string(), "[2.00(20), 3.00(30), 4.00(40), 5.00(50)]*km");
}

TEST(Quantity, InitializationArrays) {

    puq::Quantity q("[2,3.4,5e6]*km/s"); // unit expression
    EXPECT_EQ(q.to_string(), "[2, 3.4, 5e6]*km*s-1");

    q = puq::Quantity("[2, 3.4, 5e6]*km/s"); // unit expression with an empty space
    EXPECT_EQ(q.to_string(), "[2, 3.4, 5e6]*km*s-1");

    std::vector<double> arr({2, 3.4, 5e6});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    q = puq::Quantity(std::move(val), "km2"); // measurement results and units
    EXPECT_EQ(q.to_string(), "[2, 3.4, 5e6]*km2");

    if constexpr (puq::Config::preprocess_symbols) {
        q = puq::Quantity("[2,3.4,5×106]*C4⋅m4⋅J−3");
        EXPECT_EQ(q.to_string(), "[2, 3.4, 5e6]*C4*m4*J-3");
    }
}

TEST(Quantity, Size) {

    std::vector<double> arr({2, 3, 4, 5});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    puq::Quantity q(std::move(val));
    EXPECT_EQ(q.size(), 4);
}

TEST(Quantity, Shape) {

    val::Array::ShapeType shape({2, 3});
    std::vector<double> arr = {2, 3, 4, 5};
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr, shape);
    puq::Quantity q(std::move(val));
    EXPECT_EQ(q.shape(), shape);
}

TEST(Quantity, UnitConversion) {

    puq::Quantity q;

    q = puq::Quantity(6, "cm").convert("km");
    EXPECT_EQ(q.to_string(), "6e-5*km");

    q = puq::Quantity(1, "au").convert("km");
    EXPECT_EQ(q.to_string(), "1.49598e8*km");
}

TEST(Quantity, CrossSystemEnergyArithmeticPreservesPhysicalValue) {
    if constexpr (!puq::Config::use_system_cgs) {
        GTEST_SKIP() << "CGS unit system is disabled";
        return;
    }

    puq::Quantity joule(1, "J", puq::SystemType::SI);
    puq::Quantity erg(1e7, "erg", puq::SystemType::ESU);
    EXPECT_EQ((joule + erg).convert("J", puq::SystemType::SI).to_string(), "2*J");
    EXPECT_EQ((joule - erg).convert("J", puq::SystemType::SI).to_string(), "0*J");

    joule += erg;
    EXPECT_EQ(joule.convert("J", puq::SystemType::SI).to_string(), "2*J");
    joule -= erg;
    EXPECT_EQ(joule.convert("J", puq::SystemType::SI).to_string(), "J");

    EXPECT_THROW(joule * erg, puq::SystemException);
    EXPECT_THROW(joule / erg, puq::SystemException);
    EXPECT_THROW(static_cast<void>(joule == erg), puq::SystemException);
    EXPECT_THROW(static_cast<void>(joule != erg), puq::SystemException);
    EXPECT_THROW(joule *= erg, puq::SystemException);
    EXPECT_THROW(joule /= erg, puq::SystemException);
}

TEST(Quantity, ArithmeticsAdd) {

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(6, "cm"); // same units
    q2 = puq::Quantity(3, "cm");
    q3 = q1 + q2;
    EXPECT_EQ(q3.to_string(), "9*cm");
    q1 += q2;
    EXPECT_EQ(q1.to_string(), "9*cm");

    q3 = puq::Quantity(3, "cm2"); // different units
    EXPECT_THROW(q1 + q3, puq::ConverterException);

    q1 = +puq::Quantity(6, "cm"); // unary addition
    EXPECT_EQ(q1.to_string(), "6*cm");

    q1 = puq::Quantity(4); // adding scalars
    EXPECT_EQ((2 + q1).to_string(), "6");
    EXPECT_EQ((q1 + 3).to_string(), "7");

    q1 = puq::Quantity(4); // adding arrays
    std::vector<double> arr({2, 3, 4});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    EXPECT_EQ((val->clone() + q1).to_string(), "[6, 7, 8]");
    EXPECT_EQ((q1 + val->clone()).to_string(), "[6, 7, 8]");
}

TEST(Quantity, ArithmeticsSubtract) {

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(6, "cm"); // same units
    q2 = puq::Quantity(3, "cm");
    q3 = q1 - q2;
    EXPECT_EQ(q3.to_string(), "3*cm");
    q1 -= q2;
    EXPECT_EQ(q1.to_string(), "3*cm");

    q3 = puq::Quantity(3, "cm2"); // differet units
    EXPECT_THROW(q1 - q3, puq::ConverterException);

    q1 = -puq::Quantity(6, "cm"); // unary subtraction
    EXPECT_EQ(q1.to_string(), "-6*cm");

    q1 = puq::Quantity(4); // subtracting scalars
    EXPECT_EQ((2 - q1).to_string(), "-2");
    EXPECT_EQ((q1 - 3).to_string(), "1");

    q1 = puq::Quantity(4); // subtracting arrays
    std::vector<double> arr({2, 3, 4});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    EXPECT_EQ((val->clone() - q1).to_string(), "[-2, -1, 0]");
    EXPECT_EQ((q1 - val->clone()).to_string(), "[2, 1, 0]");
}

TEST(Quantity, ArithmeticsMultiply) {

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(6, "cm3"); // basic multiplication
    q2 = puq::Quantity(3, "g2");
    q3 = q1 * q2;
    EXPECT_EQ(q3.to_string(), "18*cm3*g2");
    q1 *= q2;
    EXPECT_EQ(q1.to_string(), "18*cm3*g2");

    q1 = puq::Quantity(4, "cm"); // multiplying scalars
    EXPECT_EQ((2 * q1).to_string(), "8*cm");
    EXPECT_EQ((q1 * 3).to_string(), "12*cm");

    q1 = puq::Quantity(4); // multiplying arrays
    std::vector<double> arr({2, 3, 4});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    EXPECT_EQ((val->clone() * q1).to_string(), "[8, 12, 16]");
    EXPECT_EQ((q1 * val->clone()).to_string(), "[8, 12, 16]");
}

TEST(Quantity, ArithmeticsDivide) {

    puq::Quantity q1, q2, q3;

    q1 = puq::Quantity(6, "cm3");
    q2 = puq::Quantity(3, "g2");
    q3 = q1 / q2;
    EXPECT_EQ(q3.to_string(), "2*cm3*g-2");
    q1 /= q2;
    EXPECT_EQ(q1.to_string(), "2*cm3*g-2");

    q1 = puq::Quantity(2, "cm"); // dividing scalars
    EXPECT_EQ((4 / q1).to_string(), "2*cm-1");
    EXPECT_EQ((q1 / 0.5).to_string(), "4*cm");

    q1 = puq::Quantity(4); // dividing arrays
    std::vector<double> arr({2, 3, 4});
    val::BaseValue::PointerType val = std::make_unique<val::ArrayValueFloat64>(arr);
    EXPECT_EQ((val->clone() / q1).to_string(), "[0.5, 0.75, 1]");
    EXPECT_EQ((q1 / val->clone()).to_string(), "[2, 1.33333, 1]");
}

TEST(Quantity, CompareEqual) {

    puq::Quantity q1, q2;

    q1 = puq::Quantity(6, "cm"); // same units
    q2 = puq::Quantity(3, "cm");
    EXPECT_EQ(q1 == q2, false);
    EXPECT_EQ(q1 == q1, true);
    EXPECT_EQ(q1 != q2, true);
    EXPECT_EQ(q1 != q1, false);

    q1 = puq::Quantity(6, "g"); // different units
    q2 = puq::Quantity(6, "cm");
    EXPECT_EQ(q1 == q2, false);
    EXPECT_EQ(q1 != q2, true);
}

TEST(Quantity, RebaseUnits) {

    puq::Quantity q("23*cm*m2*kg*mg");
    q = q.rebase_prefixes();
    EXPECT_EQ(q.to_string(), "0.23*kg2*cm3");

    q = puq::Quantity("kph2*s3/(h*{c}3)");
    q = q.rebase_dimensions();
    EXPECT_EQ(q.to_string(), "2.20967e-31*kph-1*s2");
}

TEST(Quantity, Info) {

    puq::Quantity q("23*cm");
    EXPECT_EQ(
        q.info(),
        "\nExpression:  23*cm\n\nUnit system: SI (International System of Units)\nResult:   23\nBase units:  "
        "cm\n\nDimensions:\n\nBase   Num*Mag                   Numerical                 Physical                  "
        "\n------ ------------------------- ------------------------- ------------------------- \nMGS    0.23      "
        "                0.01                      m                         \nMKS    0.23                      "
        "0.01                      m                         \nCGS    23                        1                  "
        "       cm                        \n\nBase units:\n\nPrefix   Symbol   Exponent   Name                     "
        "      Definition                     Dimensions MGS         Allowed prefixes       \n-------- -------- "
        "---------- ------------------------------ ------------------------------ ---------------------- "
        "---------------------- \nc        m        1          meter                          m                    "
        "          0.01*m                 all                    \n"
    );
}
