#include "../../../src/snt/core/path.h"
#include "../../../tests/dip/test_file_helpers.h"
#include "value_edit_state.h"

#include <atomic>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {
    void check(bool condition, const char* message) {
        if (!condition)
            throw std::runtime_error(message);
    }

    struct Directory {
        std::filesystem::path root;
        Directory() {
            static std::atomic<unsigned> sequence{0};
            std::random_device random;
            for (unsigned attempt = 0; attempt < 100; ++attempt) {
                root =
                    std::filesystem::temp_directory_path() / snt::core::path_from_utf8(
                                                                 "snt view value μ 测试 " + std::to_string(random()) +
                                                                 "-" + std::to_string(sequence.fetch_add(1))
                                                             );
                if (std::filesystem::create_directory(root))
                    return;
            }
            throw std::runtime_error("Cannot create value edit test directory");
        }
        ~Directory() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
        std::filesystem::path file(const std::string& name) const { return root / snt::core::path_from_utf8(name); }
        void write(const std::string& name, const std::string& text) const { test_file::write_text(file(name), text); }
        std::string read(const std::string& name) const { return test_file::read_text(file(name)); }
    };

    void open(snt::view::ValueEditState& draft, snt::view::ViewerModel& model, const std::string& path) {
        check(model.select(path), "Cannot select a parameter for value editing");
        draft.open(model, *model.object(path));
    }
} // namespace

void test_value_editing() {
    using snt::dip::ValueEditPolicy;
    using snt::view::ValueEditState;
    using snt::view::ViewerModel;
    Directory directory;
    const std::string source = "# μ header\r\nsteps int = 100 # keep\r\n  !options [100, 200]\r\n"
                               "dependent int = ({?steps} * 2)\r\narray int[2] = [1, 2]\r\n"
                               "text str = \"old\" # keep\r\n";
    directory.write("model μ.dipl", source);
    ViewerModel standalone(std::filesystem::canonical(directory.file("model μ.dipl")));
    ValueEditState draft;
    open(draft, standalone, "steps");
    check(
        draft.targets.size() == 1 && draft.target() && draft.value == "100" && draft.target()->literal,
        "A single assignment must prefill the original source value"
    );
    check(!draft.can_save(standalone) && !draft.save(standalone), "Saving must require a successful preview");
    const auto old_id = draft.target()->id;
    draft.set_value("200");
    draft.check(standalone);
    check(
        draft.can_save(standalone) && draft.preview->comparison.changed == 2 &&
            directory.read("model μ.dipl") == source,
        "Preview must report dependent changes without writing source"
    );
    standalone.set_search("steps");
    const auto revision = standalone.revision();
    check(
        draft.save(standalone) && !draft.active && standalone.revision() == revision + 1 &&
            standalone.selection() == "steps" && standalone.search() == "steps" &&
            standalone.environment()["dependent"].as<int>() == 400 &&
            !standalone.preview_value(old_id, "100").candidate_valid,
        "Saving must refresh dependent views, preserve selection/search and invalidate target IDs"
    );
    auto expected = source;
    expected.replace(expected.find("100 # keep"), 3, "200");
    check(directory.read("model μ.dipl") == expected, "Saving one value changed bytes outside its RHS");

    open(draft, standalone, "steps");
    draft.set_value("100");
    draft.check(standalone);
    check(draft.can_save(standalone), "A valid current draft should be saveable");
    draft.set_value("300");
    check(!draft.can_save(standalone), "Editing a draft must invalidate its preview");
    draft.check(standalone);
    check(
        !draft.can_save(standalone) && !draft.preview->candidate_valid &&
            !draft.preview->candidate_diagnostics.empty() && !draft.save(standalone) &&
            directory.read("model μ.dipl") == expected,
        "Constraint failures must remain diagnostics and leave source untouched"
    );
    check(
        !standalone.save_value(draft.target()->id, "300") && directory.read("model μ.dipl") == expected,
        "The model must validate saves through the core even without GUI checks"
    );

    open(draft, standalone, "dependent");
    check(!draft.target()->literal && draft.value == "({?steps} * 2)", "The draft must retain the original expression");
    draft.set_value("7");
    draft.check(standalone);
    check(!draft.can_save(standalone), "Expression replacement must require explicit opt-in");
    draft.set_policy(ValueEditPolicy::ReplaceExpression);
    draft.check(standalone);
    check(draft.can_save(standalone), "Explicit expression replacement should validate");
    draft.set_policy(ValueEditPolicy::LiteralOnly);
    check(!draft.can_save(standalone), "Changing expression policy must invalidate preview");
    draft.set_policy(ValueEditPolicy::ReplaceExpression);
    draft.check(standalone);
    check(
        draft.save(standalone) && standalone.environment()["dependent"].as<int>() == 7,
        "Explicit expression replacement did not save"
    );

    open(draft, standalone, "array");
    draft.set_value("[3, 4, 5]");
    draft.check(standalone);
    check(!draft.can_save(standalone), "Array edits must enforce the declared shape");
    draft.set_value("[\n  3, # inside\n  4\n]");
    draft.check(standalone);
    check(
        draft.save(standalone) && standalone.environment()["array"].as<std::vector<int>>() == std::vector<int>({3, 4}),
        "Multiline array values should use core validation and saving"
    );
    open(draft, standalone, "text");
    draft.set_value("\"\"\"new\r\nμ text\"\"\"");
    draft.check(standalone);
    check(
        draft.save(standalone) &&
            directory.read("model μ.dipl").find("\"\"\"new\r\nμ text\"\"\" # keep\r\n") != std::string::npos,
        "Multiline strings must preserve surrounding source bytes"
    );

    open(draft, standalone, "steps");
    draft.set_value("100");
    draft.check(standalone);
    check(
        standalone.reload() && !draft.can_save(standalone) && !draft.save(standalone) && draft.value == "100",
        "A reload must invalidate the dialog without losing its draft"
    );

    // Both an override and its declaration remain explicit choices; includes and named sources use their real paths.
    std::filesystem::create_directory(directory.file("project μ"));
    const auto project_root = directory.file("project μ");
    std::filesystem::create_directory(project_root / "sources");
    test_file::write_text(
        project_root / "DIPfile",
        "code[]\n  file = \"sources/parameters.dip\"\noverrides[]\n  file = \"override.dip\"\n"
        "sources[]\n  name = \"lookup\"\n  filepath = \"named.dip\"\n"
    );
    test_file::write_text(
        project_root / "sources/parameters.dip",
        "speed float = 1 m/s\nresult float = ({?speed} * 2) m/s\ncopy int = {lookup?base}\n"
    );
    test_file::write_text(project_root / "override.dip", "speed = 2 m/s # retain\r\n");
    test_file::write_text(project_root / "named.dip", "base int = 5\n");
    ViewerModel project(std::filesystem::canonical(project_root / "DIPfile"));
    open(draft, project, "speed");
    check(
        draft.targets.size() == 2 && !draft.selected && !draft.can_preview(project),
        "Multiple assignments must require explicit selection"
    );
    draft.choose(0);
    check(
        draft.target()->location.role == snt::dip::SourceLocationRole::Override && draft.value == "2 m/s",
        "The chosen override must retain its source value and units"
    );
    draft.set_value("3 s");
    draft.check(project);
    check(!draft.can_save(project), "Incompatible override units must fail validation");
    draft.set_value("3 m/s");
    draft.check(project);
    check(draft.can_save(project), "Compatible replacement units should validate");
    draft.choose(1);
    check(!draft.preview && draft.value == "1 m/s", "Changing assignments must discard the previous preview");
    draft.set_value("4 m/s");
    draft.check(project);
    check(
        draft.save(project) && project.environment()["speed"].as<double>() == 2 &&
            test_file::read_text(project_root / "override.dip") == "speed = 2 m/s # retain\r\n" &&
            test_file::read_text(project_root / "sources/parameters.dip").find("speed float = 4 m/s") == 0,
        "Choosing the declaration must edit that occurrence even when an override remains effective"
    );

    const auto named_path = project.named_source_node_path("lookup", "base");
    open(draft, project, named_path);
    check(
        draft.target() && draft.target()->path == "lookup?base", "Named-source browser IDs must resolve to core paths"
    );
    draft.set_value("6");
    draft.check(project);
    check(
        draft.save(project) && project.environment()["copy"].as<int>() == 6 && project.selection() == named_path,
        "Named-source value edits must refresh readers and preserve the browser selection"
    );

    open(draft, project, "speed");
    draft.choose(0);
    draft.set_value("5 m/s");
    draft.check(project);
    test_file::write_text(project_root / "named.dip", "base int = 7\n");
    check(
        !draft.save(project) && draft.active && draft.value == "5 m/s" && !draft.preview && !draft.error.empty() &&
            test_file::read_text(project_root / "override.dip") == "speed = 2 m/s # retain\r\n",
        "Changes to another bundled input must reject saving and preserve the draft"
    );

    test_file::write_text(project_root / "DIPfile", "code[]\n  string = \"value int = 1\"\n");
    ViewerModel embedded(project_root / "DIPfile");
    open(draft, embedded, "value");
    check(
        draft.target() && !draft.target()->editable() && !draft.target()->unavailable_reason.empty() &&
            !draft.can_preview(embedded),
        "Uneditable assignments must display the core's reason"
    );
    embedded.environment().save(directory.file("saved μ.diph5"));
    ViewerModel archive(directory.file("saved μ.diph5"));
    check(!archive.value_edit_unavailable_reason().empty(), "Archives must not offer live assignment saves");

    open(draft, standalone, "steps");
    draft.set_value("100");
    draft.check(standalone);
    directory.write("model μ.dipl", "steps int = invalid\n");
    check(
        !standalone.reload() && !draft.can_save(standalone) && !standalone.value_edit_unavailable_reason().empty(),
        "A failed reload must block editing the retained model"
    );
}
