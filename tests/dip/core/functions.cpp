#include <gtest/gtest.h>
#include <snt/dip/dip.h>
#include <stdexcept>

TEST(CoreFunctions, ParserDoesNotRequireTheHdf5Adapter) {
    snt::dip::DIP parser;
    parser.add_string("value float = (2 * 3)\n");
    EXPECT_EQ(parser.parse().get_node("value")->value->to_string(), "6");
    EXPECT_THROW(parser.load_functions("hdf5"), std::invalid_argument);
}

#ifdef SNT_DIP_ENABLE_MAT
TEST(CoreFunctions, MaterialsStillLoadWithoutTheHdf5Adapter) {
    snt::dip::DIP parser;
    parser.load_functions("materials");
    parser.add_string("value float = (2 * mat_element_protons(\"Fe\"))\n");
    EXPECT_EQ(parser.parse().get_node("value")->value->to_string(), "52");
}
#endif
