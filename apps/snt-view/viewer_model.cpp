#include "viewer_model.h"
#include "../../src/snt/core/path.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <functional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/stat.h>
#endif
#if defined(__linux__)
#include <fcntl.h>
#endif
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <snt/dip/artifact.h>
#include <snt/dip/project_init.h>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace snt::view {
    namespace {
        bool contains_case_insensitive(std::string_view value, std::string_view query) {
            if (query.empty())
                return true;
            const auto equal = [](char left, char right) {
                return std::tolower(static_cast<unsigned char>(left)) ==
                       std::tolower(static_cast<unsigned char>(right));
            };
            return std::search(value.begin(), value.end(), query.begin(), query.end(), equal) != value.end();
        }

        void read_file_metadata(ProjectFile& file, const std::filesystem::path& path) {
            std::error_code error;
            const auto size = std::filesystem::file_size(path, error);
            if (!error)
                file.size_bytes = size;
            error.clear();
            const auto modified = std::filesystem::last_write_time(path, error);
            if (!error) {
                const auto system_time = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                    modified - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now()
                );
                file.modified_at = std::chrono::system_clock::to_time_t(system_time);
            }
#if defined(__APPLE__)
            struct stat attributes {};
            if (::stat(path.c_str(), &attributes) == 0 && attributes.st_birthtimespec.tv_sec > 0)
                file.created_at = attributes.st_birthtimespec.tv_sec;
#elif defined(__linux__) && defined(STATX_BTIME)
            struct statx attributes {};
            if (::statx(AT_FDCWD, path.c_str(), AT_STATX_SYNC_AS_STAT, STATX_BTIME, &attributes) == 0 &&
                (attributes.stx_mask & STATX_BTIME) != 0 && attributes.stx_btime.tv_sec > 0)
                file.created_at = attributes.stx_btime.tv_sec;
#elif defined(_WIN32)
            WIN32_FILE_ATTRIBUTE_DATA attributes {};
            if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attributes)) {
                ULARGE_INTEGER ticks {};
                ticks.LowPart = attributes.ftCreationTime.dwLowDateTime;
                ticks.HighPart = attributes.ftCreationTime.dwHighDateTime;
                constexpr std::uint64_t windows_epoch = 116444736000000000ULL;
                if (ticks.QuadPart >= windows_epoch)
                    file.created_at = static_cast<std::time_t>((ticks.QuadPart - windows_epoch) / 10000000ULL);
            }
#endif
        }

        std::string parent_path(const std::string& path) {
            if (!path.empty() && path.back() == ']') {
                const auto bracket = path.rfind('[');
                if (bracket != std::string::npos)
                    return path.substr(0, bracket);
            }
            const auto dot = path.rfind('.');
            return dot == std::string::npos ? std::string{} : path.substr(0, dot);
        }

        std::string path_label(const std::string& path, const std::string& parent) {
            if (parent.empty())
                return path;
            return path.substr(parent.size() + (path[parent.size()] == '.' ? 1 : 0));
        }

        std::string parent_id(const std::string& id) {
            if (id == "@project" || id == "@dipfile" || id == "@setup" || id == "@local" || id == "@blocks" || id == "@sources" ||
                id == "@raw_sources" || id == "@overrides" || id == "@schemas" || id == "@units" ||
                id == "@named-nodes")
                return "";
            constexpr std::string_view named_nodes_prefix = "@named-nodes?";
            if (id.compare(0, named_nodes_prefix.size(), named_nodes_prefix) == 0) {
                const auto separator = id.find('?', named_nodes_prefix.size());
                if (separator == std::string::npos)
                    return "@named-nodes";
                const std::string group = id.substr(0, separator);
                const std::string node_path = id.substr(separator + 1);
                const std::string parent = parent_path(node_path);
                return parent.empty() ? group : group + "?" + parent;
            }
            if (id == "@dipfile-source")
                return "@local";
            if (id.compare(0, 9, "@dipfile?") == 0) {
                const auto next = id.find('?', 9);
                return next == std::string::npos ? "@dipfile" : id.substr(0, next);
            }
            if (id.compare(0, 10, "@override?") == 0)
                return "@overrides";
            if (id.compare(0, 6, "@code?") == 0)
                return "@local";
            if (id.compare(0, 7, "@block?") == 0)
                return "@blocks";
            if (id.compare(0, 8, "@schema?") == 0)
                return "@schemas";
            if (id.compare(0, 6, "@unit?") == 0)
                return "@units";
            const auto question = id.find('?');
            if (question != std::string::npos) {
                const std::string source = id.substr(0, question + 1);
                const std::string parent = parent_path(id.substr(question + 1));
                return parent.empty() ? (id == source ? "@sources" : source) : source + parent;
            }
            const std::string parent = parent_path(id);
            return parent.empty() ? "@project" : parent;
        }

        dip::Environment load_environment(const std::filesystem::path& artifact) {
            if (dip::detect_artifact(artifact) == dip::ArtifactKind::Project) {
                dip::DIP parser;
                parser.add_project(artifact);
                return parser.parse(true, true, true);
            }
            return dip::open_artifact(artifact, true, true);
        }

        std::unique_ptr<dip::EditSession> open_edit_session(const std::filesystem::path& artifact,
                                                             std::string& error) {
            const auto kind = dip::detect_artifact(artifact);
            if (kind != dip::ArtifactKind::Project && kind != dip::ArtifactKind::DIPL)
                return {};
            try {
                return std::make_unique<dip::EditSession>(artifact, true);
            } catch (const std::exception& exception) {
                error = std::string(kind == dip::ArtifactKind::Project
                                        ? "Project opened read-only: " : "Source opened read-only: ") +
                        exception.what();
                return {};
            }
        }

    } // namespace

    ViewerModel::ViewerModel(std::filesystem::path artifact)
        : input_path_(core::path_to_utf8(artifact)),
          artifact_(std::filesystem::absolute(std::move(artifact)).lexically_normal()) {
        environment_ = load_environment(artifact_);
        const auto kind = dip::detect_artifact(artifact_);
        if (kind == dip::ArtifactKind::Project)
            setup_session_ = std::make_unique<dip::SetupSession>(artifact_);
        edit_session_ = open_edit_session(artifact_, error_);
        if (kind == dip::ArtifactKind::DIPH5)
            archive_edit_session_ = std::make_unique<dip::ArchiveEditSession>(artifact_);
        rebuild_objects();
        history_.push_back(selection_);
    }

    std::string ViewerModel::display_file_path(const std::string& path) const {
        if (path.empty())
            return {};
        const auto file = core::path_from_utf8(path);
        if (!file.is_absolute())
            return core::generic_path_to_utf8(file);
        const auto relative = file.lexically_relative(artifact_.parent_path());
        return relative.empty() ? core::generic_path_to_utf8(file.filename()) : core::generic_path_to_utf8(relative);
    }

    void ViewerModel::rebuild_objects() {
        const dip::Inspector view{environment_};
        objects_.clear();
        project_files_.clear();
        objects_.emplace(
            "",
            ObjectInfo{"", core::path_to_utf8(artifact_.filename()), "", {}, false, dip::Path::Kind::None, ObjectRole::Artifact}
        );
        objects_.emplace(
            "@project",
            ObjectInfo{"@project", "Resolved nodes", "", {}, false, dip::Path::Kind::None, ObjectRole::Project}
        );
        objects_.at("").children.push_back("@project");
        if (setup_session_ && !setup_session_->questions().empty())
            objects_.emplace("@setup", ObjectInfo{"@setup", "Setup", "", {}, false, dip::Path::Kind::None, ObjectRole::Setup});
        if (dip::detect_artifact(artifact_) == dip::ArtifactKind::DIPL) {
            objects_.emplace(
                "@local",
                ObjectInfo{"@local", "Local sources", "", {}, false, dip::Path::Kind::None, ObjectRole::LocalSources}
            );
            objects_.at("").children.push_back("@local");
            ObjectInfo source{"@code?0", core::path_to_utf8(artifact_.filename()), "@local", {}, false,
                              dip::Path::Kind::None, ObjectRole::CodeSource};
            source.source_kind = "code";
            objects_.emplace("@code?0", std::move(source));
            objects_.at("@local").children.push_back("@code?0");
        }
        if (dip::detect_artifact(artifact_) == dip::ArtifactKind::DIPH5) {
            objects_.emplace("@local", ObjectInfo{"@local", "Archived sources", "", {}, false,
                                                    dip::Path::Kind::None, ObjectRole::LocalSources});
            objects_.at("").children.push_back("@local");
            for (const auto& source : archive_edit_session_->documents()) {
                const auto id = "@archive?" + source.name;
                ObjectInfo object{id, source.path.empty() ? source.name :
                                      core::path_to_utf8(core::path_from_utf8(source.path).filename()),
                                  "@local", {}, false, dip::Path::Kind::None, ObjectRole::CodeSource};
                object.source_name = source.name;
                object.source_kind = source.kind == dip::ArchivedDocumentKind::Override ? "override" : "code";
                objects_.emplace(id, std::move(object));
                objects_.at("@local").children.push_back(id);
            }
        }
        if (dip::detect_artifact(artifact_) == dip::ArtifactKind::Project) {
            objects_.emplace(
                "@dipfile", ObjectInfo{"@dipfile", "Project", "", {}, false, dip::Path::Kind::None, ObjectRole::DIPfile}
            );
            objects_.emplace(
                "@local",
                ObjectInfo{"@local", "Local sources", "", {}, false, dip::Path::Kind::None, ObjectRole::LocalSources}
            );
            objects_.at("").children.push_back("@local");
            ObjectInfo manifest_source{
                "@dipfile-source", "DIPfile", "@local", {}, false, dip::Path::Kind::None, ObjectRole::DIPfileSource
            };
            manifest_source.source_kind = "manifest";
            objects_.emplace("@dipfile-source", std::move(manifest_source));
            objects_.at("@local").children.push_back("@dipfile-source");
            for (std::size_t index = 0; index < environment_.project_entries().size(); ++index) {
                const auto& entry = environment_.project_entries()[index];
                const char* category = nullptr;
                switch (entry.kind) {
                case dip::ProjectEntry::Kind::Include:
                    category = "DIPfiles";
                    break;
                case dip::ProjectEntry::Kind::Unit:
                    category = "Units";
                    break;
                case dip::ProjectEntry::Kind::Source:
                    category = "Sources";
                    break;
                case dip::ProjectEntry::Kind::Schema:
                    category = "Schemas";
                    break;
                case dip::ProjectEntry::Kind::Code:
                    category = "Code";
                    break;
                case dip::ProjectEntry::Kind::Override:
                    category = "Overrides";
                    break;
                }
                const std::string category_id = std::string("@dipfile?") + category;
                if (objects_.find(category_id) == objects_.end()) {
                    objects_.emplace(
                        category_id,
                        ObjectInfo{
                            category_id,
                            category,
                            "@dipfile",
                            {},
                            false,
                            dip::Path::Kind::None,
                            ObjectRole::ManifestCategory
                        }
                    );
                    objects_.at("@dipfile").children.push_back(category_id);
                }
                const std::string id = category_id + "?" + std::to_string(index);
                const std::string label =
                    entry.name.empty() ? (entry.resolved_path.empty() ? "Inline text" : entry.value) : entry.name;
                ObjectInfo item{id, label, category_id, {}, false, dip::Path::Kind::None, ObjectRole::ManifestEntry};
                item.manifest_index = index;
                objects_.emplace(id, std::move(item));
                objects_.at(category_id).children.push_back(id);
            }
        }
        std::function<void(const std::string&, const std::string&)> ensure_object = [&](const std::string& path,
                                                                                        const std::string& source) {
            if (path.empty())
                return;
            const std::string id = source.empty() ? path : source + "?" + path;
            if (objects_.find(id) != objects_.end())
                return;
            const std::string parent = parent_path(path);
            if (!parent.empty())
                ensure_object(parent, source);
            const std::string parent_id =
                source.empty() ? (parent.empty() ? "@project" : parent) : source + "?" + parent;
            objects_.emplace(
                id,
                ObjectInfo{
                    id,
                    path_label(path, parent),
                    parent_id,
                    {},
                    false,
                    dip::Path::Kind::None,
                    ObjectRole::Path,
                    source,
                    path
                }
            );
            objects_.at(parent_id).children.push_back(id);
        };
        std::function<void(const std::string&, const std::string&)> ensure_named_source_object =
            [&](const std::string& path, const std::string& source) {
                if (path.empty())
                    return;
                const std::string group = "@named-nodes?" + source;
                const std::string id = group + "?" + path;
                if (objects_.find(id) != objects_.end())
                    return;
                const std::string parent = parent_path(path);
                if (!parent.empty())
                    ensure_named_source_object(parent, source);
                const std::string parent_entry = parent.empty() ? group : group + "?" + parent;
                objects_.emplace(
                    id,
                    ObjectInfo{
                        id,
                        path_label(path, parent),
                        parent_entry,
                        {},
                        false,
                        dip::Path::Kind::None,
                        ObjectRole::Path,
                        source,
                        path
                    }
                );
                objects_.at(parent_entry).children.push_back(id);
            };
        for (const auto& node : environment_.nodes.get_nodes()) {
            if (!node)
                continue;
            const std::string& full = node->path.name;
            if (full.empty())
                continue;
            ensure_object(full, "");
            objects_.at(full).has_value = node->value != nullptr;
            objects_.at(full).node_dtype = node->dtype;
            objects_.at(full).value_origin = node->value_origin;
            if (!node->table_path.empty()) {
                ensure_object(node->table_path, "");
                objects_.at(node->table_path).has_table = true;
            }
        }
        for (const auto& [path, collection] : environment_.hierarchy.get_collections()) {
            ensure_object(path, "");
            objects_.at(path).hierarchy_kind = collection.kind;
        }
        if (dip::detect_artifact(artifact_) != dip::ArtifactKind::DIPH5) {
            if (std::any_of(environment_.sources.entries().begin(), environment_.sources.entries().end(), [](const auto& entry) {
                    return entry.second.named_source;
                }) && objects_.find("@local") == objects_.end()) {
                objects_.emplace(
                    "@local",
                    ObjectInfo{"@local", "Local sources", "", {}, false, dip::Path::Kind::None, ObjectRole::LocalSources}
                );
                objects_.at("").children.push_back("@local");
            }
            for (const auto& [name, source] : environment_.sources.entries()) {
                if (!source.named_source)
                    continue;
                const std::string category = source.raw_text ? "@raw_sources" : "@sources";
                if (objects_.find(category) == objects_.end()) {
                    objects_.emplace(
                        category,
                        ObjectInfo{
                            category,
                            source.raw_text ? "Raw named sources" : "Named sources",
                            "",
                            {},
                            false,
                            dip::Path::Kind::None,
                            source.raw_text ? ObjectRole::RawSources : ObjectRole::Sources
                        }
                    );
                    objects_.at("").children.push_back(category);
                }
                const std::string root = name + "?";
                std::string kind = source.table_text ? "table" : "text";
                if (!source.table_text) {
                    for (const auto& node : environment_.nodes.get_nodes()) {
                        if (node && node->value_origin == dip::ValueOrigin::ReferenceRaw && !node->value_raw.empty() &&
                            node->value_raw.front() == name &&
                            (node->dtype == dip::NodeDtype::Boolean || node->dtype == dip::NodeDtype::Integer ||
                             node->dtype == dip::NodeDtype::Float) &&
                            !node->dimension.empty()) {
                            kind = "array";
                            break;
                        }
                    }
                }
                const std::string label = name;
                objects_.emplace(
                    root, ObjectInfo{root, label, category, {}, false, dip::Path::Kind::None, ObjectRole::Source, name}
                );
                objects_.at(root).source_kind = source.raw_text ? kind : "dipl";
                objects_.at(category).children.push_back(root);
                bool has_source_nodes = !source.nodes.get_nodes().empty() || !source.hierarchy.get_collections().empty();
                if (has_source_nodes && objects_.find("@named-nodes") == objects_.end()) {
                    objects_.emplace(
                        "@named-nodes",
                        ObjectInfo{
                            "@named-nodes",
                            "Named source nodes",
                            "",
                            {},
                            false,
                            dip::Path::Kind::None,
                            ObjectRole::NamedSourceNodes
                        }
                    );
                }
                if (has_source_nodes) {
                    const std::string node_group = "@named-nodes?" + name;
                    objects_.emplace(
                        node_group,
                        ObjectInfo{
                            node_group,
                            label,
                            "@named-nodes",
                            {},
                            false,
                            dip::Path::Kind::None,
                            ObjectRole::NamedSourceNodeGroup,
                            name
                        }
                    );
                    objects_.at("@named-nodes").children.push_back(node_group);
                }
                for (const auto& node : source.nodes.get_nodes()) {
                    if (!node || node->path.name.empty())
                        continue;
                    ensure_named_source_object(node->path.name, name);
                    objects_.at("@named-nodes?" + name + "?" + node->path.name).has_value = node->value != nullptr;
                    objects_.at("@named-nodes?" + name + "?" + node->path.name).node_dtype = node->dtype;
                    objects_.at("@named-nodes?" + name + "?" + node->path.name).value_origin = node->value_origin;
                }
                for (const auto& [path, collection] : source.hierarchy.get_collections()) {
                    ensure_named_source_object(path, name);
                    objects_.at("@named-nodes?" + name + "?" + path).hierarchy_kind = collection.kind;
                }
            }
        }
        for (std::size_t index = 0; index < environment_.project_entries().size(); ++index) {
            const auto& entry = environment_.project_entries()[index];
            const bool is_code = entry.kind == dip::ProjectEntry::Kind::Code;
            const bool is_override = entry.kind == dip::ProjectEntry::Kind::Override;
            if (!is_code && !is_override)
                continue;
            if (objects_.find("@local") == objects_.end()) {
                objects_.emplace(
                    "@local",
                    ObjectInfo{
                        "@local", "Local sources", "", {}, false, dip::Path::Kind::None, ObjectRole::LocalSources
                    }
                );
                objects_.at("").children.push_back("@local");
            }
            const std::string id = "@code?" + std::to_string(index);
            std::string label = entry.resolved_path.empty()
                                    ? "Inline code (DIPfile:" + std::to_string(entry.line) + ")"
                                    : display_file_path(entry.resolved_path);
            ObjectInfo item{id, label, "@local", {}, false, dip::Path::Kind::None, ObjectRole::CodeSource};
            item.manifest_index = index;
            item.source_kind = is_override ? "override" : "code";
            objects_.emplace(id, std::move(item));
            objects_.at("@local").children.push_back(id);
        }
        if (!view.block_inputs().empty()) {
            objects_.emplace(
                "@blocks",
                ObjectInfo{
                    "@blocks", "Block value sources", "", {}, false, dip::Path::Kind::None, ObjectRole::BlockSources
                }
            );
        }
        std::vector<std::string> block_paths;
        block_paths.reserve(view.block_inputs().size());
        for (const auto& entry : view.block_inputs())
            block_paths.push_back(entry.first);
        std::sort(block_paths.begin(), block_paths.end(), [&](const std::string& lhs, const std::string& rhs) {
            const auto left_kind = view.block_inputs().at(lhs).kind;
            const auto right_kind = view.block_inputs().at(rhs).kind;
            if (left_kind != right_kind)
                return left_kind == dip::BlockInput::Kind::Array;
            return lhs < rhs;
        });
        for (const auto& path : block_paths) {
            const auto& input = view.block_inputs().at(path);
            const std::string id = "@block?" + path;
            const std::string label = path;
            objects_.emplace(
                id,
                ObjectInfo{id, label, "@blocks", {}, false, dip::Path::Kind::None, ObjectRole::BlockSource, "", path}
            );
            objects_.at(id).source_kind = input.kind == dip::BlockInput::Kind::Table ? "table" : "array";
            objects_.at("@blocks").children.push_back(id);
        }
        for (const auto& node : environment_.nodes.get_nodes()) {
            if (!node || !node->override || !node->value)
                continue;
            if (objects_.find("@overrides") == objects_.end()) {
                objects_.emplace(
                    "@overrides",
                    ObjectInfo{
                        "@overrides", "Overrides", "", {}, false, dip::Path::Kind::None, ObjectRole::Overrides
                    }
                );
                objects_.at("").children.push_back("@overrides");
            }
            const std::string id = "@override?" + node->path.name;
            objects_.emplace(
                id,
                ObjectInfo{
                    id,
                    node->path.name,
                    "@overrides",
                    {},
                    true,
                    dip::Path::Kind::None,
                    ObjectRole::Override,
                    "",
                    node->path.name
                }
            );
            objects_.at("@overrides").children.push_back(id);
        }
        const auto schemas = environment_.get_schema_manifest();
        if (!schemas.empty()) {
            objects_.emplace(
                "@schemas", ObjectInfo{"@schemas", "Schemas", "", {}, false, dip::Path::Kind::None, ObjectRole::Schemas}
            );
            objects_.at("").children.push_back("@schemas");
            for (const auto& schema : schemas) {
                const std::string id = "@schema?" + schema.name;
                objects_.emplace(
                    id,
                    ObjectInfo{
                        id,
                        schema.name,
                        "@schemas",
                        {},
                        false,
                        dip::Path::Kind::None,
                        ObjectRole::Schema,
                        "",
                        schema.name
                    }
                );
                objects_.at("@schemas").children.push_back(id);
            }
        }
        if (!environment_.units.entries().empty()) {
            objects_.emplace(
                "@units", ObjectInfo{"@units", "Units", "", {}, false, dip::Path::Kind::None, ObjectRole::Units}
            );
            objects_.at("").children.push_back("@units");
            for (const auto& [name, unit] : environment_.units.entries()) {
                const std::string id = "@unit?" + name;
                objects_.emplace(
                    id, ObjectInfo{id, name, "@units", {}, false, dip::Path::Kind::None, ObjectRole::Unit, "", name}
                );
                objects_.at("@units").children.push_back(id);
            }
        }
        const auto artifact_kind = dip::detect_artifact(artifact_);
        if (edit_session_ && artifact_kind == dip::ArtifactKind::Project) {
            const auto root = artifact_.parent_path();
            for (const auto& bundled : edit_session_->bundle().files) {
                ProjectFile file{bundled.path, {}};
                const auto physical = (root / core::path_from_utf8(bundled.path)).lexically_normal();
                std::set<std::string> linked_objects;
                const auto add_link = [&](SourceTarget target) {
                    const auto browser_path = source_object_path(target);
                    if (!browser_path.empty() && linked_objects.insert(browser_path).second)
                        file.links.push_back(std::move(target));
                };
                add_link({bundled.path, physical, 1, {}});
                for (const auto& [name, source] : environment_.sources.entries()) {
                    if (!source.named_source || source.embedded || source.path.empty())
                        continue;
                    std::error_code error;
                    if (std::filesystem::weakly_canonical(core::path_from_utf8(source.path), error) !=
                        std::filesystem::weakly_canonical(physical, error))
                        continue;
                    const auto format = source.table_text ? SourceFormat::Table
                                       : source.raw_text ? SourceFormat::Plain : SourceFormat::DIPL;
                    add_link({name, physical, 1, name, format});
                }
                if (file.links.empty()) {
                    const std::string id = "@file?" + bundled.path;
                    ObjectInfo item{id, bundled.path, "@local", {}, false, dip::Path::Kind::None, ObjectRole::CodeSource};
                    item.node_path = bundled.path;
                    item.source_kind = "code";
                    objects_.emplace(id, std::move(item));
                    objects_.at("@local").children.push_back(id);
                    file.links.push_back({bundled.path, physical, 1, {}});
                }
                read_file_metadata(file, physical);
                project_files_.push_back(std::move(file));
            }
            std::sort(project_files_.begin(), project_files_.end(), [](const auto& left, const auto& right) {
                if (left.path == "DIPfile")
                    return right.path != "DIPfile";
                if (right.path == "DIPfile")
                    return false;
                return left.path < right.path;
            });
        }
        if (artifact_kind == dip::ArtifactKind::DIPL) {
            const auto file = core::path_to_utf8(artifact_.filename());
            ProjectFile entry{file, {{file, artifact_, 1, {}}}};
            read_file_metadata(entry, artifact_);
            project_files_.push_back(std::move(entry));
        }
        if (!project_files_.empty()) {
            objects_.emplace("@files", ObjectInfo{"@files", "Files", "", {}, false, dip::Path::Kind::None,
                                                   ObjectRole::ProjectFiles});
            for (std::size_t file_index = 0; file_index < project_files_.size(); ++file_index) {
                const auto& file = project_files_[file_index];
                const auto path = core::path_from_utf8(file.path);
                std::string parent = "@files";
                std::filesystem::path directory;
                for (const auto& part : path.parent_path()) {
                    directory /= part;
                    const std::string id = "@folder?" + core::generic_path_to_utf8(directory);
                    if (objects_.find(id) == objects_.end()) {
                        objects_.emplace(id, ObjectInfo{id, core::path_to_utf8(part), parent, {}, false,
                                                       dip::Path::Kind::None, ObjectRole::ProjectFolder});
                        objects_.at(parent).children.push_back(id);
                    }
                    parent = id;
                }
                const std::string id = "@project-file?" + file.path;
                ObjectInfo item{id, core::path_to_utf8(path.filename()), parent, {}, false, dip::Path::Kind::None,
                                ObjectRole::ProjectFile};
                item.project_file_index = file_index;
                if (file.links.size() == 1)
                    item.project_link_index = 0;
                objects_.emplace(id, std::move(item));
                objects_.at(parent).children.push_back(id);
            }
        }
        auto& root_sections = objects_.at("").children;
        root_sections.clear();
        for (const char* section :
             {"@files",
              "@dipfile",
              "@overrides",
              "@project",
              "@named-nodes",
              "@schemas",
              "@units",
              "@local",
              "@sources",
              "@blocks",
              "@raw_sources"})
            if (objects_.find(section) != objects_.end())
                root_sections.emplace_back(section);
        if (objects_.find(selection_) == objects_.end()) {
            while (!selection_.empty() && objects_.find(selection_) == objects_.end())
                selection_ = parent_id(selection_);
        }
        rebuild_source_relations();
    }

    void ViewerModel::rebuild_source_relations() {
        source_relations_.clear();
        const auto& graph = dip::Inspector{environment_}.graph();
        if (!graph.recorded)
            return;

        const auto normalized_file = [&](std::filesystem::path file) {
            if (file.is_relative())
                file = artifact_.parent_path() / file;
            std::error_code error;
            const auto canonical = std::filesystem::weakly_canonical(file, error);
            return core::generic_path_to_utf8(error ? file.lexically_normal() : canonical);
        };
        std::unordered_map<std::string, std::string> file_objects;
        for (const auto& file : project_files_)
            file_objects.emplace(normalized_file(core::path_from_utf8(file.path)), "@project-file?" + file.path);

        std::unordered_map<std::string, std::string> source_objects;
        for (const auto& [name, source] : environment_.sources.entries()) {
            const std::string path = name + "?";
            if (object(path))
                source_objects.emplace(name, path);
        }
        for (const auto& info : environment_.get_source_manifest()) {
            if (source_objects.find(info.name) != source_objects.end() || info.path.empty())
                continue;
            auto file = core::path_from_utf8(info.path);
            if (file.is_relative())
                file = artifact_.parent_path() / file;
            const std::string path = source_object_path({info.name, file, 1, {}});
            if (const auto* entry = object(path); entry &&
                (entry->role == ObjectRole::CodeSource || entry->role == ObjectRole::DIPfileSource))
                source_objects.emplace(info.name, path);
            else if (const auto found = file_objects.find(normalized_file(file)); found != file_objects.end())
                source_objects.emplace(info.name, found->second);
        }

        const auto source_for_event = [&](const dip::DependencyEvent& event) -> std::string {
            const auto separator = event.owner.find('?');
            if (separator != std::string::npos && separator > 0) {
                const std::string named = event.owner.substr(0, separator) + "?";
                if (object(named))
                    return named;
            }
            if (event.location) {
                const auto found = source_objects.find(event.location->source);
                if (found != source_objects.end())
                    return found->second;
            }
            return {};
        };

        std::unordered_map<std::string, const dip::DependencyEvent*> latest_values;
        for (auto it = graph.events.rbegin(); it != graph.events.rend(); ++it)
            if (it->kind == dip::DependencyEventKind::Value)
                latest_values.emplace(it->owner, &*it);
        const auto source_for_target = [&](const std::string& target) -> std::string {
            const auto separator = target.find('?');
            if (separator != std::string::npos && separator > 0) {
                const std::string named = target.substr(0, separator) + "?";
                if (object(named))
                    return named;
            }
            if (const auto found = latest_values.find(target); found != latest_values.end())
                return source_for_event(*found->second);
            if (!target.empty() && target.front() == '?') {
                if (const auto node = environment_.get_node(target.substr(1))) {
                    if (const auto found = source_objects.find(node->line.source.name);
                        found != source_objects.end())
                        return found->second;
                }
            }
            return {};
        };

        const auto navigation_target = [&](const std::string& path, std::size_t line)
            -> std::optional<SourceTarget> {
            const auto* entry = object(path);
            if (!entry)
                return std::nullopt;
            auto targets = source_targets(*entry);
            if (targets.empty())
                return std::nullopt;
            SourceTarget target = std::move(targets.front());
            if (line)
                target.line = line;
            return target;
        };
        const auto referenced_line = [&](const std::string& target) -> std::size_t {
            if (const auto found = latest_values.find(target); found != latest_values.end() &&
                found->second->location)
                return found->second->location->line;
            if (!target.empty() && target.front() == '?') {
                if (const auto node = environment_.get_node(target.substr(1)))
                    return node->line.source.line_number;
            }
            return 1;
        };

        std::unordered_set<std::string> seen_events;
        std::map<std::pair<std::string, std::string>, std::pair<SourceTarget, SourceTarget>> relationships;
        for (auto it = graph.events.rbegin(); it != graph.events.rend(); ++it) {
            const std::string event_key = std::to_string(static_cast<int>(it->kind)) + ":" + it->owner;
            if (!seen_events.insert(event_key).second)
                continue;
            const std::string from = source_for_event(*it);
            if (from.empty())
                continue;
            for (const auto& read : it->reads) {
                const std::string to = source_for_target(read.target);
                if (to.empty() || to == from)
                    continue;
                auto reader = navigation_target(from, it->location ? it->location->line : 1);
                auto dependency = navigation_target(to, referenced_line(read.target));
                if (reader && dependency)
                    relationships.try_emplace({from, to}, std::move(*reader), std::move(*dependency));
            }
        }
        for (const auto& [pair, targets] : relationships) {
            const auto& [from, to] = pair;
            source_relations_[from].depends_on.push_back(to);
            source_relations_[from].dependency_targets.emplace(to, targets.second);
            source_relations_[to].used_by.push_back(from);
            source_relations_[to].reader_targets.emplace(from, targets.first);
        }
        for (const auto& [source_path, relations] : source_relations_) {
            const auto* entry = object(source_path);
            if (!entry || (entry->role != ObjectRole::Source && entry->role != ObjectRole::CodeSource &&
                           entry->role != ObjectRole::DIPfileSource))
                continue;
            const auto targets = source_targets(*entry);
            if (targets.empty())
                continue;
            const auto file = file_objects.find(normalized_file(targets.front().file));
            if (file == file_objects.end() || file->second == source_path)
                continue;
            auto& file_relations = source_relations_[file->second];
            file_relations.depends_on.insert(
                file_relations.depends_on.end(), relations.depends_on.begin(), relations.depends_on.end()
            );
            file_relations.used_by.insert(
                file_relations.used_by.end(), relations.used_by.begin(), relations.used_by.end()
            );
            file_relations.dependency_targets.insert(
                relations.dependency_targets.begin(), relations.dependency_targets.end()
            );
            file_relations.reader_targets.insert(relations.reader_targets.begin(), relations.reader_targets.end());
        }
        for (auto& [path, relations] : source_relations_) {
            const auto deduplicate = [](std::vector<std::string>& entries) {
                std::sort(entries.begin(), entries.end());
                entries.erase(std::unique(entries.begin(), entries.end()), entries.end());
            };
            deduplicate(relations.depends_on);
            deduplicate(relations.used_by);
        }
    }

    const SourceRelations& ViewerModel::source_relations(const ObjectInfo& object) const {
        static const SourceRelations empty;
        const auto found = source_relations_.find(object.path);
        return found == source_relations_.end() ? empty : found->second;
    }

    bool ViewerModel::reload() {
        try {
            auto fresh = load_environment(artifact_);
            std::unique_ptr<dip::EditSession> fresh_session;
            std::unique_ptr<dip::ArchiveEditSession> fresh_archive;
            std::unique_ptr<dip::SetupSession> fresh_setup;
            std::string edit_error;
            const auto kind = dip::detect_artifact(artifact_);
            if (kind == dip::ArtifactKind::Project)
                fresh_setup = std::make_unique<dip::SetupSession>(artifact_);
            fresh_session = open_edit_session(artifact_, edit_error);
            if (kind == dip::ArtifactKind::DIPH5)
                fresh_archive = std::make_unique<dip::ArchiveEditSession>(artifact_);
            environment_ = std::move(fresh);
            edit_session_ = std::move(fresh_session);
            archive_edit_session_ = std::move(fresh_archive);
            setup_session_ = std::move(fresh_setup);
            rebuild_objects();
            ++revision_;
            error_ = std::move(edit_error);
            stale_ = false;
            history_.clear();
            history_.push_back(selection_);
            history_index_ = 0;
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            stale_ = true;
            return false;
        }
    }

    bool ViewerModel::select(const std::string& path) {
        if (objects_.find(path) == objects_.end())
            return false;
        if (selection_ == path)
            return true;
        selection_ = path;
        history_.resize(history_index_ + 1);
        history_.push_back(path);
        history_index_ = history_.size() - 1;
        return true;
    }

    bool ViewerModel::back() {
        if (history_index_ == 0)
            return false;
        selection_ = history_[--history_index_];
        return true;
    }

    bool ViewerModel::forward() {
        if (history_index_ + 1 >= history_.size())
            return false;
        selection_ = history_[++history_index_];
        return true;
    }

    const ObjectInfo* ViewerModel::object(const std::string& path) const {
        const auto it = objects_.find(path);
        return it == objects_.end() ? nullptr : &it->second;
    }

    bool ViewerModel::matches_search(const std::string& path, std::string_view query) const {
        const auto* entry = object(path);
        if (!entry)
            return false;
        if (query.empty() || contains_case_insensitive(entry->path, query) ||
            contains_case_insensitive(entry->label, query) ||
            contains_case_insensitive(entry->node_path, query) ||
            contains_case_insensitive(entry->source_name, query) ||
            contains_case_insensitive(entry->source_kind, query))
            return true;
        if (entry->role == ObjectRole::ManifestEntry && entry->manifest_index &&
            *entry->manifest_index < environment_.project_entries().size()) {
            const auto& project_entry = environment_.project_entries()[*entry->manifest_index];
            if (contains_case_insensitive(project_entry.name, query) ||
                contains_case_insensitive(project_entry.value, query) ||
                contains_case_insensitive(project_entry.resolved_path, query) ||
                contains_case_insensitive(project_entry.source_name, query))
                return true;
        }
        for (const auto& child : entry->children)
            if (matches_search(child, query))
                return true;
        return false;
    }

    dip::ValueNode::PointerType ViewerModel::value_node(const ObjectInfo& object) const {
        if (!object.has_value)
            return nullptr;
        if (object.source_name.empty())
            return environment_.get_node(object.node_path);
        for (const auto& node : environment_.sources.at(object.source_name).nodes.get_nodes())
            if (node && node->path.name == object.node_path)
                return node;
        return nullptr;
    }

    std::string ViewerModel::data_path(const ObjectInfo& object) const {
        if (object.role != ObjectRole::Source)
            return object.source_name.empty() ? object.node_path : object.path;
        const auto source = environment_.sources.entries().find(object.source_name);
        if (source == environment_.sources.entries().end() || !source->second.raw_text)
            return {};
        if (source->second.table_text)
            return source->second.table_path;
        for (const auto& node : environment_.nodes.get_nodes())
            if (node && node->value_origin == dip::ValueOrigin::ReferenceRaw && !node->value_raw.empty() &&
                node->value_raw.front() == object.source_name && node->value &&
                (node->dtype == dip::NodeDtype::Table ||
                 ((node->dtype == dip::NodeDtype::Boolean || node->dtype == dip::NodeDtype::Integer ||
                   node->dtype == dip::NodeDtype::Float) &&
                  !node->dimension.empty())))
                return node->path.name;
        return {};
    }

    std::vector<SourceTarget> ViewerModel::source_targets(const ObjectInfo& object) const {
        const dip::Inspector view{environment_};
        if (dip::detect_artifact(artifact_) == dip::ArtifactKind::DIPH5) {
            std::string name = object.source_name;
            std::size_t line = 1;
            if (name.empty() && object.role == ObjectRole::Path) {
                if (const auto node = value_node(object)) {
                    name = node->line.source.name;
                    line = node->line.source.line_number;
                }
            }
            if (name.empty())
                return {};
            const auto document = archive_edit_session_->document(name);
            if (!document)
                return {};
            name = document->name;
            const auto file = artifact_.parent_path() /
                              core::path_from_utf8(core::path_to_utf8(artifact_.filename()) + ".source-" + name);
            const auto format = document->kind == dip::ArchivedDocumentKind::Table ? SourceFormat::Table
                              : document->kind == dip::ArchivedDocumentKind::Plain ? SourceFormat::Plain
                                                                                   : SourceFormat::DIPL;
            return {{document->kind == dip::ArchivedDocumentKind::Override ? "Archived override" : "Archived source",
                     file, line, name, format}};
        }
        if (object.role == ObjectRole::ProjectFile && object.project_file_index &&
            *object.project_file_index < project_files_.size())
            return project_files_[*object.project_file_index].links;
        if (object.role == ObjectRole::DIPfileSource)
            return {{"DIPfile", artifact_, 1, {}}};
        if (object.role == ObjectRole::CodeSource && dip::detect_artifact(artifact_) == dip::ArtifactKind::DIPL)
            return {{"Source", artifact_, 1, {}}};
        if (object.role == ObjectRole::CodeSource && !object.manifest_index && !object.node_path.empty())
            return {{"Source", artifact_.parent_path() / core::path_from_utf8(object.node_path), 1, {}}};
        if (object.role == ObjectRole::Artifact || object.role == ObjectRole::Project ||
            object.role == ObjectRole::DIPfile)
            return {{"Source", artifact_, 1, {}}};
        if (object.role == ObjectRole::CodeSource && object.manifest_index) {
            const auto& entry = environment_.project_entries().at(*object.manifest_index);
            return {
                {"Source",
                 entry.resolved_path.empty() ? artifact_ : core::path_from_utf8(entry.resolved_path),
                 entry.resolved_path.empty() ? entry.line : 1,
                 {}}
            };
        }
        if (object.role == ObjectRole::BlockSource) {
            const auto& input = view.block_inputs().at(object.node_path);
            const auto& source = environment_.sources.at(input.source_name);
            auto file = core::path_from_utf8(source.path);
            std::size_t line = input.source_line;
            if (source.embedded) {
                file = core::path_from_utf8(environment_.sources.at(source.parent.name).path);
                line = source.parent.line_number;
            }
            if (file.is_relative())
                file = std::filesystem::absolute(file);
            const auto format = input.kind == dip::BlockInput::Kind::Table ? SourceFormat::Table : SourceFormat::Plain;
            return {{"Block value", std::move(file), line, {}, format, input.path}};
        }

        dip::SourceEntity entity{dip::SourceEntityKind::Path, object.node_path, object.source_name};
        if (object.role == ObjectRole::ManifestEntry && object.manifest_index) {
            entity.kind = dip::SourceEntityKind::ProjectEntry;
            entity.index = *object.manifest_index;
        } else if (object.role == ObjectRole::Source) {
            entity.kind = dip::SourceEntityKind::NamedSource;
            entity.name = object.source_name;
        } else if (object.role == ObjectRole::Schema) {
            entity.kind = dip::SourceEntityKind::Schema;
        } else if (object.role == ObjectRole::Unit) {
            entity.kind = dip::SourceEntityKind::Unit;
        } else if (object.role != ObjectRole::Path && object.role != ObjectRole::Override) {
            return {};
        }

        std::vector<SourceTarget> targets;
        SourceFormat format = SourceFormat::DIPL;
        if (object.role == ObjectRole::Source) {
            const auto& source = environment_.sources.at(object.source_name);
            if (source.table_text)
                format = SourceFormat::Table;
            else if (source.raw_text)
                format = SourceFormat::Plain;
        }
        for (const auto& location : view.source_locations(entity)) {
            if (!location.source_text_available || location.source.path.empty())
                continue;
            auto file = core::path_from_utf8(location.source.path);
            if (file.is_relative())
                file = std::filesystem::absolute(file);
            if (format == SourceFormat::DIPL && file.filename() != "DIPfile" && file.extension() != ".dip" &&
                file.extension() != ".dipl")
                continue;
            const auto duplicate = std::find_if(targets.begin(), targets.end(), [&](const auto& target) {
                return target.file == file && target.line == location.line;
            });
            if (duplicate != targets.end())
                continue;
            std::string label;
            if (location.embedded_registration)
                label = "Embedded source registration";
            else
                switch (location.role) {
                case dip::SourceLocationRole::Source:
                    label = "Source";
                    break;
                case dip::SourceLocationRole::Declaration:
                    label = "Declaration";
                    break;
                case dip::SourceLocationRole::Modification:
                    label = "Modification " + std::to_string(location.modification_index);
                    break;
                case dip::SourceLocationRole::Override:
                    label = "Effective override";
                    break;
                case dip::SourceLocationRole::Definition:
                    label = "Definition";
                    break;
                case dip::SourceLocationRole::Registration:
                    label = "Registration";
                    break;
                }
            targets.push_back({std::move(label), std::move(file), location.line, location.source.name, format});
        }
        return targets;
    }

    std::string ViewerModel::source_object_path(const SourceTarget& target) const {
        if (archive_edit_session_ && !target.source_name.empty()) {
            const auto path = "@archive?" + target.source_name;
            if (object(path))
                return path;
        }
        if (target.block_path) {
            const std::string path = "@block?" + *target.block_path;
            if (object(path))
                return path;
        }
        if (!target.source_name.empty()) {
            const std::string path = target.source_name + "?";
            if (const auto* entry = object(path); entry && entry->role == ObjectRole::Source)
                return path;
        }
        const auto normalized = [](const std::filesystem::path& path) {
            std::error_code error;
            const auto canonical = std::filesystem::weakly_canonical(path, error);
            return error ? std::filesystem::absolute(path).lexically_normal() : canonical;
        };
        const auto target_file = normalized(target.file);
        if (dip::detect_artifact(artifact_) == dip::ArtifactKind::DIPL && target_file == normalized(artifact_))
            return "@code?0";
        if (object("@dipfile-source") && target_file == normalized(artifact_))
            return "@dipfile-source";
        for (const auto& [path, entry] : objects_) {
            if (entry.role != ObjectRole::CodeSource || !entry.manifest_index)
                {
                    if (entry.role == ObjectRole::CodeSource && !entry.node_path.empty() &&
                        normalized(artifact_.parent_path() / core::path_from_utf8(entry.node_path)) == target_file)
                        return path;
                    continue;
                }
            const auto& project_entry = environment_.project_entries().at(*entry.manifest_index);
            if (!project_entry.resolved_path.empty() &&
                normalized(core::path_from_utf8(project_entry.resolved_path)) == target_file)
                return path;
        }
        return {};
    }

    std::optional<SourceTarget> ViewerModel::project_file_target(const ObjectInfo& object) const {
        if (!object.project_file_index || !object.project_link_index ||
            *object.project_file_index >= project_files_.size())
            return std::nullopt;
        const auto& links = project_files_[*object.project_file_index].links;
        if (*object.project_link_index >= links.size())
            return std::nullopt;
        return links[*object.project_link_index];
    }

    std::string ViewerModel::named_source_node_path(const std::string& source, const std::string& node_path) const {
        const std::string path = "@named-nodes?" + source + "?" + node_path;
        return object(path) ? path : std::string{};
    }

    std::optional<std::string> ViewerModel::editable_document_path(const std::filesystem::path& file) const {
        if (archive_edit_session_) {
            const auto prefix = core::path_to_utf8(artifact_.filename()) + ".source-";
            const auto filename = core::path_to_utf8(file.filename());
            if (file.parent_path() == artifact_.parent_path() && filename.rfind(prefix, 0) == 0) {
                const auto name = filename.substr(prefix.size());
                if (archive_edit_session_->document(name))
                    return name;
            }
        }
        if (!edit_session_ || file.empty())
            return std::nullopt;
        try {
            const auto root = std::filesystem::canonical(artifact_).parent_path();
            const auto resolved = std::filesystem::canonical(file);
            const auto relative = resolved.lexically_relative(root);
            if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
                return std::nullopt;
            const std::string path = core::generic_path_to_utf8(relative);
            return edit_session_->contains_document(path) ? std::optional<std::string>(path) : std::nullopt;
        } catch (const std::filesystem::filesystem_error&) {
            return std::nullopt;
        }
    }

    const std::string& ViewerModel::document_text(const std::string& path) const {
        if (archive_edit_session_)
            return archive_edit_session_->document_text(path);
        if (!edit_session_)
            throw std::logic_error("No editable project session is active.");
        return edit_session_->document_text(path);
    }

    dip::PreviewResult ViewerModel::preview_document(const std::string& path, const std::string& text) const {
        if (archive_edit_session_)
            return archive_edit_session_->preview_document(path, text);
        if (!edit_session_)
            throw std::logic_error("No editable project session is active.");
        return edit_session_->preview_document(path, text);
    }

    dip::PreviewResult ViewerModel::preview_block(const std::string& path, const std::string& text) const {
        if (!edit_session_)
            throw std::logic_error("No editable project session is active.");
        return edit_session_->preview_block(path, text);
    }

    std::string ViewerModel::value_edit_unavailable_reason() const {
        if (stale_)
            return "Reload the project successfully before editing a value.";
        if (archive_edit_session_)
            return "Individual value editing requires a live DIPL file or DIPfile project. "
                   "Archived sources can be edited in Source.";
        if (!edit_session_)
            return "No live source editing session is available.";
        return {};
    }

    std::vector<dip::ValueEditTarget> ViewerModel::value_edit_targets(const ObjectInfo& object) {
        const auto reason = value_edit_unavailable_reason();
        if (!reason.empty())
            throw std::logic_error(reason);
        const std::string path = object.source_name.empty() ? object.node_path
                                                           : object.source_name + "?" + object.node_path;
        return edit_session_->value_edit_targets(path);
    }

    dip::PreviewResult ViewerModel::preview_value(
        std::uint64_t target, const std::string& value, dip::ValueEditPolicy policy
    ) const {
        const auto reason = value_edit_unavailable_reason();
        if (!reason.empty())
            throw std::logic_error(reason);
        return edit_session_->preview_value(target, value, policy);
    }

    bool ViewerModel::save_value(std::uint64_t target, const std::string& value, dip::ValueEditPolicy policy) {
        error_ = value_edit_unavailable_reason();
        if (!error_.empty())
            return false;
        try {
            edit_session_->save_value(target, value, policy);
            reload(); // A successful write remains successful if the subsequent reload fails.
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::save_document(const std::string& path, const std::string& text) {
        if (archive_edit_session_) {
            try {
                const auto selected_name = archive_edit_session_->save_document(path, text);
                if (!reload())
                    return false;
                if (object("@archive?" + selected_name))
                    select("@archive?" + selected_name);
                return true;
            } catch (const std::exception& error) {
                error_ = error.what();
                return false;
            }
        }
        if (!edit_session_) {
            error_ = "No editable project session is active.";
            return false;
        }
        try {
            edit_session_->save_document(path, text);
            reload(); // Preserve the last valid environment if the saved candidate is not valid yet.
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::save_block(const std::string& path, const std::string& text) {
        if (!edit_session_) {
            error_ = "No editable project session is active.";
            return false;
        }
        try {
            edit_session_->save_block(path, text);
            reload();
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::create_code_source(const std::string& filename) {
        if (!edit_session_ || !can_export_diph5()) {
            error_ = "New Source is available only for an editable DIPfile project.";
            return false;
        }
        try {
            edit_session_->create_code_source(filename);
            if (!reload())
                return false;
            const auto target = artifact_.parent_path() / core::path_from_utf8(filename);
            const auto& entries = environment_.project_entries();
            for (std::size_t index = 0; index < entries.size(); ++index) {
                if (entries[index].kind == dip::ProjectEntry::Kind::Code &&
                    core::path_from_utf8(entries[index].resolved_path) == target) {
                    select("@code?" + std::to_string(index));
                    break;
                }
            }
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::create_named_source(const std::string& name, const std::string& filename) {
        if (!edit_session_ || !can_export_diph5()) {
            error_ = "New Source is available only for an editable DIPfile project.";
            return false;
        }
        try {
            edit_session_->create_named_source(name, filename);
            if (!reload())
                return false;
            select(name + "?");
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::convert_to_project() {
        if (!can_convert_to_project()) {
            error_ = "Convert to Project is available only for a standalone .dip or .dipl file.";
            return false;
        }
        try {
            const auto manifest = dip::create_project_from_source(artifact_);
            artifact_ = manifest;
            input_path_ = core::path_to_utf8(manifest);
            return reload();
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    const std::vector<dip::SetupQuestion>& ViewerModel::setup_questions() const {
        static const std::vector<dip::SetupQuestion> empty;
        return setup_session_ ? setup_session_->questions() : empty;
    }

    bool ViewerModel::commit_setup(
        const std::map<std::string, std::string>& answers,
        const std::map<std::string, std::size_t>& choices,
        const std::string& output_name
    ) {
        setup_error_path_.clear();
        if (!setup_session_) {
            error_ = "Guided setup is available only for a DIPfile project.";
            return false;
        }
        try {
            const auto output = core::path_from_utf8(output_name);
            if (output_name.empty() || output.filename() != output || output == "." || output == ".." ||
                output.extension() != ".dip") {
                setup_error_path_ = "@setup-file";
                throw std::invalid_argument("Setup file name must be a .dip filename in the project directory.");
            }
            dip::SetupSession candidate(artifact_);
            candidate.answer_batch(answers, choices);
            try {
                candidate.save_and_register(artifact_.parent_path() / output);
            } catch (...) {
                setup_error_path_ = "@setup-file";
                throw;
            }
            return reload();
        } catch (const dip::SetupInputError& error) {
            setup_error_path_ = error.path();
            error_ = error.what();
            return false;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::remove_setup_override(const std::string& output_name) {
        try {
            if (!output_name.empty()) {
                const auto& entries = environment_.project_entries();
                for (std::size_t index = 0; index < entries.size(); ++index) {
                    const auto& entry = entries[index];
                    if (entry.kind == dip::ProjectEntry::Kind::Override && !entry.resolved_path.empty() &&
                        core::path_from_utf8(entry.value).filename() == core::path_from_utf8(output_name))
                        return delete_override_source(index);
                }
                error_ = "No registered override named `" + output_name + "` is present in " + core::path_to_utf8(artifact_) + ".";
                return false;
            }
            dip::SetupSession candidate(artifact_);
            candidate.remove_registered_overrides();
            return reload();
        } catch (const std::exception& error) {
            const std::string message = error.what();
            reload();
            error_ = message;
            return false;
        }
    }

    bool ViewerModel::delete_override_source(const std::size_t project_entry_index) {
        if (!edit_session_) {
            error_ = "No editable project session is active.";
            return false;
        }
        try {
            edit_session_->delete_override(project_entry_index);
            return reload();
        } catch (const std::exception& error) {
            const std::string message = error.what();
            reload();
            error_ = message;
            return false;
        }
    }

    bool ViewerModel::save_as(
        const std::filesystem::path& destination_directory,
        const std::optional<std::string>& edited_path,
        const std::string& edited_text
    ) {
        if (!edit_session_) {
            error_ = "Save As is available only for file-backed DIP projects.";
            return false;
        }
        try {
            if (!edit_session_->save_as(destination_directory, edited_path, edited_text)) {
                error_ = "Cannot create the copy until the candidate project evaluates successfully. Check and fix its errors first.";
                return false;
            }
            artifact_ = std::filesystem::absolute(destination_directory / core::path_from_utf8(edit_session_->bundle().entry));
            input_path_ = core::path_to_utf8(artifact_);
            if (!reload())
                return false;
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

    bool ViewerModel::can_export_diph5() const {
        return dip::detect_artifact(artifact_) == dip::ArtifactKind::Project;
    }

    bool ViewerModel::export_diph5(const std::filesystem::path& destination_file) {
        if (!can_export_diph5()) {
            error_ = "Export DIPH5 is available only for a DIPfile project.";
            return false;
        }
        if (stale_) {
            error_ = "Reload and resolve the project error before exporting a DIPH5 snapshot.";
            return false;
        }
        try {
            if (destination_file.empty() || destination_file.filename().empty() ||
                destination_file.extension() != ".diph5")
                throw std::invalid_argument("Choose a destination file ending in .diph5.");
            const auto destination = std::filesystem::absolute(destination_file).lexically_normal();
            if (!std::filesystem::is_directory(destination.parent_path()))
                throw std::invalid_argument("Choose an existing destination directory.");
            if (std::filesystem::symlink_status(destination).type() != std::filesystem::file_type::not_found)
                throw std::runtime_error("Refusing to replace existing file: " + core::path_to_utf8(destination));
            environment_.save(destination);
            error_.clear();
            return true;
        } catch (const std::exception& error) {
            error_ = error.what();
            return false;
        }
    }

} // namespace snt::view
