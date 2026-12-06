#include "../../bindings/web/runtime.h"

#include <gtest/gtest.h>

TEST(WebRuntime, FunctionCollectionsRequireOptIn) {
    EXPECT_FALSE(snt::web::validate("water mat_substance(\"H2O\")\n").valid);
    EXPECT_FALSE(snt::web::validate("value int = 1\n", "", {"missing"}).valid);
#ifdef SNT_DIP_ENABLE_MAT
    const std::string source = "formula str = \"H2O\"\nwater mat_substance({?formula})\n";
    const snt::web::Model model(source, "", {"materials"});
    EXPECT_EQ(model.describe("water.protons").value_text, "10");
    EXPECT_EQ(model.with_override("formula = \"CO2\"").describe("water.protons").value_text, "22");
    EXPECT_TRUE(snt::web::validate(source, "", {"materials"}).valid);
    const snt::dip::ProjectBundle bundle{
        "DIPfile", {{"DIPfile", "code[]\n  file = \"model.dip\"\n"}, {"model.dip", source}}
    };
    const snt::web::Model bundled(bundle, "", {"materials"});
    EXPECT_EQ(bundled.with_override("").describe("water.protons").value_text, "10");
#endif
}

TEST(WebRuntime, ParsesInspectsAndReevaluatesOverrides) {
    const std::string source = "simulation\n"
                               "  distance float = 24 m\n"
                               "  duration float = 8 s\n"
                               "  speed float = ({?simulation.distance} / {?simulation.duration}) m/s\n";
    const snt::web::Model original(source);
    EXPECT_EQ(
        original.paths(), (std::vector<std::string>{"simulation.distance", "simulation.duration", "simulation.speed"})
    );
    EXPECT_EQ(original.describe("simulation.speed").value_text, "3");
    EXPECT_EQ(original.describe("simulation.speed").units, "m*s-1");

    const auto changed = original.with_override("simulation.distance = 32 m");
    EXPECT_EQ(changed.describe("simulation.speed").value_text, "4");
    EXPECT_EQ(original.describe("simulation.speed").value_text, "3");

    EXPECT_TRUE(snt::web::validate(source).valid);
    const auto invalid = snt::web::validate(source, "missing = 1");
    EXPECT_FALSE(invalid.valid);
    ASSERT_TRUE(invalid.diagnostic);
    EXPECT_FALSE(invalid.diagnostic->code.empty());
}

TEST(WebRuntime, DescribesManyPathsFromOneModelInInputOrder) {
    const snt::web::Model model(
        "distance float = 24 m\n"
        "  ?category \"Input\"\n"
        "duration float = 8 s\n"
        "speed float = ({?distance} / {?duration}) m/s\n"
    );
    const auto batch = model.describe_many({"speed", "distance"});
    ASSERT_EQ(batch.size(), 2);
    EXPECT_EQ(batch[0].path, "speed");
    EXPECT_EQ(batch[0].value_text, model.describe("speed").value_text);
    EXPECT_EQ(batch[0].shape, model.describe("speed").shape);
    ASSERT_TRUE(batch[0].declaration);
    EXPECT_EQ(batch[0].declaration->source, model.describe("speed").declaration->source);
    EXPECT_EQ(batch[1].path, "distance");
    EXPECT_EQ(batch[1].value_text, model.describe("distance").value_text);
    EXPECT_EQ(batch[1].metadata.category, "Input");
    EXPECT_EQ(batch[1].units, model.describe("distance").units);
}

TEST(WebRuntime, ReusesSchemaInspection) {
    const snt::web::Model model("$schema settings\n  speed float = 2 m/s\nphysics : settings\n");
    const auto schemas = model.schemas();
    ASSERT_EQ(schemas.definitions.size(), 1);
    ASSERT_EQ(schemas.applications.size(), 1);
    EXPECT_EQ(schemas.applications[0].path, "physics");
    EXPECT_EQ(schemas.values[0].contributing_schema_id, "settings");
}

TEST(WebRuntime, ParsesInMemoryProjectAndRetainsCodeSource) {
    snt::dip::ProjectInput project;
    project.schemas.push_back({"settings", "distance float = 24 m\nduration float = 8 s"});
    project.code.push_back({"model.dip", "simulation : settings"});
    project.code.push_back({"derived.dip", "speed float = ({?simulation.distance} / {?simulation.duration}) m/s"});
    project.overrides.push_back({"preset.dip", "simulation.duration = 6 s"});
    const snt::web::Model model(project);
    EXPECT_EQ(model.describe("speed").value_text, "4");
    ASSERT_TRUE(model.describe("speed").declaration);
    EXPECT_EQ(model.describe("speed").declaration->source, "derived.dip");
    ASSERT_TRUE(model.describe("simulation.duration").override_location);
    EXPECT_EQ(model.describe("simulation.duration").override_location->source, "preset.dip");
    EXPECT_EQ(model.with_override("simulation.distance = 30 m").describe("speed").value_text, "5");
    const auto invalid = snt::web::validate(project, "unknown = 1");
    EXPECT_FALSE(invalid.valid);
    ASSERT_TRUE(invalid.diagnostic);
    EXPECT_FALSE(invalid.diagnostic->code.empty());
}

TEST(WebRuntime, ParsesSourceBackedBundleAndOverridesScalar) {
    const snt::dip::ProjectBundle bundle{
        "DIPfile",
        {{"DIPfile",
          "sources[]\n  name = \"data\"\n  filepath = \"measurements.dipt\"\n"
          "code[]\n  file = \"model.dip\"\n"},
         {"measurements.dipt", "time float s\nmass float kg\n---\n0 1\n1 3\n"},
         {"model.dip", "measurements table = {data}\nscale float = 2\nresult float = ({?scale} * 3)\n"}}
    };
    const snt::web::Model model(bundle);
    EXPECT_EQ(model.describe("result").value_text, "6");
    EXPECT_EQ(model.describe("measurements.mass").units, "kg");
    EXPECT_EQ(model.with_override("scale = 4").describe("result").value_text, "12");
    EXPECT_TRUE(snt::web::validate(bundle).valid);
    auto missing = bundle;
    missing.files.erase(missing.files.begin() + 1);
    const auto invalid = snt::web::validate(missing);
    EXPECT_FALSE(invalid.valid);
    ASSERT_TRUE(invalid.diagnostic);
    EXPECT_EQ(invalid.diagnostic->message, "Missing bundled source");
}
