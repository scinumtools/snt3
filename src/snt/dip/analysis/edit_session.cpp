#include "../helpers.h"
#include "../input/utf8.h"
#include "../parsers.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <fstream>
#include <queue>
#include <snt/dip/artifact.h>
#include <snt/dip/comparison.h>
#include <snt/dip/dip.h>
#include <snt/dip/edit_session.h>
#include <snt/dip/inspect/diagnostic.h>
#include <snt/dip/inspect/inspector.h>
#include <stdexcept>
#include <system_error>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <stdio.h>
#include <sys/stdio.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace snt::dip {
    namespace {

        bool literal_value(const Node& node) {
            switch (node.value_origin) {
            case ValueOrigin::None:
            case ValueOrigin::Keyword:
            case ValueOrigin::Boolean:
            case ValueOrigin::Number:
            case ValueOrigin::String:
            case ValueOrigin::Array:
                return true;
            case ValueOrigin::Concatenation:
                return std::none_of(
                    node.string_parts_formatted.begin(), node.string_parts_formatted.end(), [](bool formatted) {
                        return formatted;
                    }
                );
            default:
                return false;
            }
        }

        BaseNode::PointerType replacement_value(const std::string& value) {
            if (!valid_utf8(value))
                throw std::invalid_argument("Replacement must be valid UTF-8 source without embedded NUL bytes.");
            const std::string prefix = "_edit = ";
            const auto first = value.find_first_not_of(" \t\r\n");
            const auto last = value.find_last_not_of(" \t\r\n");
            if (first == std::string::npos)
                throw std::invalid_argument("Replacement must contain one complete DIPL value.");
            std::queue<Line> lines;
            parse_lines(lines, prefix + value, "value edit");
            const auto nodes = parse_code_nodes(lines, nullptr, 100, true);
            if (nodes.size() != 1 || !nodes.front()->line.value_range ||
                nodes.front()->line.value_range->begin != prefix.size() + first ||
                nodes.front()->line.value_range->end != prefix.size() + last + 1)
                throw std::invalid_argument(
                    "Replacement must contain exactly one value, without comments or declarations."
                );
            return nodes.front();
        }

        std::filesystem::path checked_path(const std::string& spelling) {
            const std::filesystem::path path = path_from_utf8(spelling);
            if (spelling.empty() || path.is_absolute() || spelling.find('\\') != std::string::npos)
                throw std::invalid_argument("Edit path must be a nonempty project-relative path using '/'.");
            for (const auto& part : path)
                if (part == "." || part == "..")
                    throw std::invalid_argument("Edit path cannot contain '.' or '..' segments.");
            if (path.filename().empty())
                throw std::invalid_argument("Edit path must name a file.");
            return path.lexically_normal();
        }

        const ProjectBundleFile& find_file(const ProjectBundle& bundle, const std::string& path) {
            for (const auto& file : bundle.files)
                if (file.path == path)
                    return file;
            throw std::invalid_argument("Document is not part of the packaged project: " + path);
        }

        ProjectBundle load_edit_bundle(const std::filesystem::path& artifact, const bool allow_unset_setup_values) {
            if (detect_artifact(artifact) == ArtifactKind::Project)
                return package_project(artifact, {}, allow_unset_setup_values);
            if (detect_artifact(artifact) == ArtifactKind::DIPL) {
                const auto filename = generic_path_to_utf8(std::filesystem::canonical(artifact).filename());
                return {filename, {{filename, read_project_file(artifact)}}};
            }
            throw std::invalid_argument("Only a DIPfile project or standalone .dip/.dipl file can be edited.");
        }

        Environment evaluate(const ProjectBundle& bundle, const bool allow_unset_setup_values,
                             const bool standalone, const std::filesystem::path& root) {
            for (const auto& file : bundle.files)
                if (!valid_utf8(file.text))
                    throw std::invalid_argument("Source document is not valid UTF-8 text: " + file.path);
            DIP parser;
            if (standalone) {
                const auto source = root / path_from_utf8(bundle.entry);
                parser.set_project_file_reader(
                    [source, text = find_file(bundle, bundle.entry).text](const std::filesystem::path& requested) {
                        if (std::filesystem::weakly_canonical(requested) == source)
                            return text;
                        return read_project_file(requested);
                    }
                );
                parser.add_file(source);
            } else {
                // Replay bundled bytes at their real project paths so source
                // provenance remains usable by editors and relative includes.
                parser.set_project_file_reader([bundle, root](const std::filesystem::path& requested) {
                    const auto absolute = (requested.is_absolute() ? requested : root / requested).lexically_normal();
                    const auto relative = checked_path(generic_path_to_utf8(absolute.lexically_relative(root)));
                    return find_file(bundle, generic_path_to_utf8(relative)).text;
                });
                parser.add_project(root / path_from_utf8(bundle.entry));
            }
            return parser.parse(false, true, allow_unset_setup_values);
        }

        void validate_block(const BlockInput& input, const std::string& text) {
            if (input.kind == BlockInput::Kind::Array) {
                std::string normalized = text;
                normalized.erase(std::remove(normalized.begin(), normalized.end(), '\n'), normalized.end());
                trim(normalized);
                val::Array::StringType values;
                val::Array::ShapeType shape;
                const std::string parsed = parse_array(normalized, values, shape);
                const auto trailing = normalized.substr(parsed.size());
                if (std::any_of(trailing.begin(), trailing.end(), [](unsigned char ch) { return !std::isspace(ch); }))
                    throw std::invalid_argument("Unexpected text after the closing array bracket.");
                return;
            }

            std::queue<Line> lines;
            lines = parse_lines(lines, text, input.source_name);
            bool has_separator = false;
            auto remaining = lines;
            while (!remaining.empty()) {
                std::string line = remaining.front().code;
                remaining.pop();
                trim(line);
                if (line == "---") {
                    has_separator = true;
                    break;
                }
            }
            if (!has_separator)
                throw std::invalid_argument("Table block value is missing the `---` header separator.");
            ValueMetadata metadata;
            const auto columns = parse_table_nodes(lines, metadata, input.delimiter);
            if (columns.empty())
                throw std::invalid_argument("Table block value must define at least one column.");
        }

        std::filesystem::path canonical_or_absolute(const std::filesystem::path& path) {
            std::error_code error;
            const auto canonical = std::filesystem::weakly_canonical(path, error);
            if (!error)
                return canonical;
            error.clear();
            const auto absolute = std::filesystem::absolute(path, error);
            return error ? path.lexically_normal() : absolute.lexically_normal();
        }

        PreviewResult evaluate_candidate(const Environment& baseline, const ProjectBundle& candidate_bundle,
                                         const bool allow_unset_setup_values, const bool standalone,
                                         const std::filesystem::path& root) {
            PreviewResult result;
            Environment candidate;
            result.baseline_valid = true;
            try {
                candidate = evaluate(candidate_bundle, allow_unset_setup_values, standalone, root);
                result.candidate_valid = true;
            } catch (const std::exception& error) {
                result.candidate_diagnostics.push_back(diagnostic_from_exception(error));
            }
            if (result.candidate_valid)
                result.comparison = compare(baseline, candidate);
            return result;
        }

        std::string read_file(const std::filesystem::path& path) {
            std::ifstream input(path, std::ios::binary);
            if (!input)
                throw std::runtime_error("Cannot read source document: " + path_to_utf8(path));
            std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            if (input.bad())
                throw std::runtime_error("Failed while reading source document: " + path_to_utf8(path));
            return contents;
        }

        std::string without_override_registration(const std::string& manifest, const std::size_t file_line) {
            std::vector<std::size_t> starts{0};
            for (std::size_t index = 0; index < manifest.size(); ++index)
                if (manifest[index] == '\n' && index + 1 < manifest.size())
                    starts.push_back(index + 1);
            if (file_line < 2 || file_line > starts.size())
                throw std::runtime_error("The override registration line is outside the DIPfile.");
            const auto line_text = [&](const std::size_t index) {
                const auto first = starts[index];
                const auto last = index + 1 < starts.size() ? starts[index + 1] : manifest.size();
                std::string text = manifest.substr(first, last - first);
                trim(text);
                return text;
            };
            if (line_text(file_line - 2) != "overrides[]" ||
                line_text(file_line - 1).rfind("file", 0) != 0)
                throw std::runtime_error("The override registration has changed; reload before deleting it.");
            std::string result = manifest;
            const auto begin = starts[file_line - 2];
            const auto end = file_line < starts.size() ? starts[file_line] : manifest.size();
            result.erase(begin, end - begin);
            return result;
        }

        std::filesystem::path staging_directory(const std::filesystem::path& parent, const std::string& prefix) {
            static std::atomic<unsigned long long> sequence{0};
            for (int attempt = 0; attempt < 100; ++attempt) {
                const auto directory =
                    parent / path_from_utf8(prefix + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
                std::error_code error;
                if (std::filesystem::create_directory(directory, error))
                    return directory;
                if (error && error != std::errc::file_exists)
                    throw std::filesystem::filesystem_error("Cannot create edit staging directory", directory, error);
            }
            throw std::runtime_error("Cannot reserve an edit staging directory.");
        }

        void atomic_write(const std::filesystem::path& target, const std::string& text) {
            const auto staging =
                staging_directory(target.parent_path(), path_to_utf8(target.filename()) + ".snt-edit-");
            const auto temporary = staging / "source";
            try {
                {
                    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
                    if (!output)
                        throw std::runtime_error(
                            "Cannot create temporary source document: " + path_to_utf8(temporary)
                        );
                    output.write(text.data(), static_cast<std::streamsize>(text.size()));
                    output.flush();
                    if (!output)
                        throw std::runtime_error(
                            "Failed while writing temporary source document: " + path_to_utf8(temporary)
                        );
                }
                const auto permissions = std::filesystem::status(target).permissions();
                std::filesystem::permissions(temporary, permissions);
#ifdef _WIN32
                if (!MoveFileExW(
                        temporary.wstring().c_str(),
                        target.wstring().c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
                    ))
                    throw std::filesystem::filesystem_error(
                        "Unable to atomically replace source document",
                        temporary,
                        target,
                        std::error_code(static_cast<int>(GetLastError()), std::system_category())
                    );
#else
                std::filesystem::rename(temporary, target);
#endif
            } catch (...) {
                std::error_code ignored;
                std::filesystem::remove_all(staging, ignored);
                throw;
            }
            std::error_code ignored;
            std::filesystem::remove(staging, ignored);
        }

        void rename_new_directory(const std::filesystem::path& source, const std::filesystem::path& target) {
#ifdef _WIN32
            if (!MoveFileExW(source.wstring().c_str(), target.wstring().c_str(), MOVEFILE_WRITE_THROUGH))
                throw std::filesystem::filesystem_error(
                    "Unable to create Save As destination",
                    source,
                    target,
                    std::error_code(static_cast<int>(GetLastError()), std::system_category())
                );
#elif defined(__APPLE__)
            if (renamex_np(source.c_str(), target.c_str(), RENAME_EXCL) != 0)
                throw std::filesystem::filesystem_error(
                    "Unable to create Save As destination",
                    source,
                    target,
                    std::error_code(errno, std::generic_category())
                );
#elif defined(__linux__)
            if (syscall(SYS_renameat2, AT_FDCWD, source.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE) != 0)
                throw std::filesystem::filesystem_error(
                    "Unable to create Save As destination",
                    source,
                    target,
                    std::error_code(errno, std::generic_category())
                );
#else
            if (std::filesystem::exists(target))
                throw std::filesystem::filesystem_error(
                    "Save As destination already exists", source, target, std::make_error_code(std::errc::file_exists)
                );
            std::filesystem::rename(source, target);
#endif
        }

    } // namespace

    EditSession::EditSession(const std::filesystem::path& artifact, const bool allow_unset_setup_values)
        : bundle_(load_edit_bundle(artifact, allow_unset_setup_values)),
          root_(std::filesystem::canonical(artifact).parent_path()),
          standalone_(detect_artifact(artifact) == ArtifactKind::DIPL),
          allow_unset_setup_values_(allow_unset_setup_values),
          baseline_(evaluate(bundle_, allow_unset_setup_values_, standalone_, root_)) {}

    bool EditSession::contains_document(const std::string& spelling) const {
        try {
            (void)find_file(bundle_, generic_path_to_utf8(checked_path(spelling)));
            return true;
        } catch (const std::invalid_argument&) {
            return false;
        }
    }

    const std::string& EditSession::document_text(const std::string& spelling) const {
        return find_file(bundle_, generic_path_to_utf8(checked_path(spelling))).text;
    }

    std::vector<ValueEditTarget> EditSession::value_edit_targets(const std::string& path) {
        SourceEntity entity{SourceEntityKind::Path, path, {}};
        const auto separator = path.find('?');
        if (separator != std::string::npos) {
            entity.source_name = path.substr(0, separator);
            entity.name = path.substr(separator + 1);
        }
        Inspector inspector(baseline_);
        const auto locations = inspector.source_locations(entity);
        std::string unavailable;
        if (inspector.capabilities(path).hasValue && !inspector.value_summary(path).table_path.empty())
            unavailable = "A table column has no independent source assignment; edit the table block instead.";
        std::vector<ValueEditTarget> result;
        std::map<std::string, BaseNode::ListType> parsed_documents;
        for (const auto& location : locations) {
            if (location.role != SourceLocationRole::Declaration && location.role != SourceLocationRole::Modification &&
                location.role != SourceLocationRole::Override)
                continue;
            ValueEditTarget target;
            target.path = path;
            target.location = location;
            target.unavailable_reason = unavailable;
            if (target.unavailable_reason.empty() && location.embedded_registration)
                target.unavailable_reason =
                    "The assignment belongs to embedded source, not a directly editable document.";
            const ProjectBundleFile* document = nullptr;
            if (!location.source.path.empty()) {
                const auto source = path_from_utf8(location.source.path);
                const auto absolute = canonical_or_absolute(source.is_absolute() ? source : root_ / source);
                for (const auto& file : bundle_.files)
                    if (canonical_or_absolute(root_ / path_from_utf8(file.path)) == absolute) {
                        document = &file;
                        target.document = file.path;
                        break;
                    }
            }
            if (target.unavailable_reason.empty() && !document)
                target.unavailable_reason = "The assignment has no source document in this session.";
            if (target.unavailable_reason.empty()) {
                auto parsed = parsed_documents.find(document->path);
                if (parsed == parsed_documents.end()) {
                    std::queue<Line> lines;
                    parse_lines(lines, document->text, location.logical_source_name);
                    parsed =
                        parsed_documents.emplace(document->path, parse_code_nodes(lines, nullptr, 100, true)).first;
                }
                const auto node = std::find_if(parsed->second.begin(), parsed->second.end(), [&](const auto& item) {
                    return item->line.source.line_number == location.logical_line;
                });
                if (node == parsed->second.end() || !(*node)->line.value_range)
                    target.unavailable_reason = "This source occurrence has no explicit value assignment.";
                else {
                    target.range = *(*node)->line.value_range;
                    target.value_text =
                        document->text.substr(target.range.begin, target.range.end - target.range.begin);
                    target.literal = literal_value(**node);
                }
            }
            const auto existing = std::find_if(value_targets_.begin(), value_targets_.end(), [&](const auto& item) {
                const auto& previous = item.second;
                return previous.path == path && previous.location.role == location.role &&
                       previous.location.logical_source_name == location.logical_source_name &&
                       previous.location.logical_line == location.logical_line &&
                       previous.location.modification_index == location.modification_index;
            });
            if (existing != value_targets_.end())
                target.id = existing->first;
            else {
                static std::atomic<std::uint64_t> sequence{1};
                target.id = sequence.fetch_add(1, std::memory_order_relaxed);
                value_targets_.emplace(target.id, target);
            }
            result.push_back(std::move(target));
        }
        return result;
    }

    std::pair<std::string, std::string> EditSession::document_for_value(
        std::uint64_t id, const std::string& value, ValueEditPolicy policy
    ) const {
        const auto found = value_targets_.find(id);
        if (found == value_targets_.end())
            throw std::invalid_argument("Unknown or stale value edit target; select the assignment again.");
        const auto& target = found->second;
        if (!target.editable())
            throw std::invalid_argument(target.unavailable_reason);
        const auto replacement = replacement_value(value);
        if (policy == ValueEditPolicy::LiteralOnly && (!target.literal || !literal_value(*replacement)))
            throw std::invalid_argument(
                "Replacing a reference, expression, or function requires ReplaceExpression policy."
            );
        if (policy != ValueEditPolicy::LiteralOnly && policy != ValueEditPolicy::ReplaceExpression)
            throw std::invalid_argument("Unknown value edit policy.");
        std::string document = document_text(target.document);
        if (target.range.begin > target.range.end || target.range.end > document.size() ||
            document.substr(target.range.begin, target.range.end - target.range.begin) != target.value_text)
            throw std::invalid_argument("The selected assignment changed; select it again.");
        const auto first = value.find_first_not_of(" \t\r\n");
        const auto last = value.find_last_not_of(" \t\r\n");
        document.replace(
            target.range.begin, target.range.end - target.range.begin, value.substr(first, last - first + 1)
        );
        return {target.document, std::move(document)};
    }

    PreviewResult EditSession::preview_value(
        std::uint64_t target, const std::string& value, ValueEditPolicy policy
    ) const {
        try {
            const auto replacement = document_for_value(target, value, policy);
            return preview_document(replacement.first, replacement.second);
        } catch (const std::exception& error) {
            PreviewResult result;
            result.baseline_valid = true;
            result.candidate_diagnostics.push_back(diagnostic_from_exception(error));
            return result;
        }
    }

    void EditSession::check_bundle_unchanged() const {
        for (const auto& file : bundle_.files) {
            const auto target = root_ / path_from_utf8(file.path);
            if (std::filesystem::is_symlink(target) || read_file(target) != file.text)
                throw std::runtime_error("Project input changed on disk; reload before saving: " + file.path);
        }
    }

    void EditSession::save_value(std::uint64_t target, const std::string& value, ValueEditPolicy policy) {
        const auto replacement = document_for_value(target, value, policy);
        check_bundle_unchanged();
        ProjectBundle candidate = bundle_;
        for (auto& file : candidate.files)
            if (file.path == replacement.first)
                file.text = replacement.second;
        auto environment = evaluate(candidate, allow_unset_setup_values_, standalone_, root_);
        check_bundle_unchanged();
        commit_document(replacement.first, replacement.second, std::move(environment));
    }

    PreviewResult EditSession::preview_document(const std::string& spelling, const std::string& text) const {
        const auto path = generic_path_to_utf8(checked_path(spelling));
        (void)find_file(bundle_, path);
        ProjectBundle candidate = bundle_;
        for (auto& file : candidate.files)
            if (file.path == path) {
                file.text = text;
                break;
            }
        return evaluate_candidate(baseline_, candidate, allow_unset_setup_values_, standalone_, root_);
    }

    PreviewResult EditSession::preview_block(const std::string& path, const std::string& text) const {
        PreviewResult result;
        result.baseline_valid = true;
        try {
            const auto input = baseline_.block_inputs().find(path);
            if (input == baseline_.block_inputs().end())
                throw std::invalid_argument("The selected block value is not available in this edit session.");
            validate_block(input->second, text);
            result.candidate_valid = true;
        } catch (const std::exception& error) {
            result.candidate_diagnostics.push_back(diagnostic_from_exception(error));
        }
        return result;
    }

    std::pair<std::string, std::string> EditSession::document_for_block(
        const std::string& path, const std::string& text
    ) const {
        const auto input = baseline_.block_inputs().find(path);
        if (input == baseline_.block_inputs().end())
            throw std::invalid_argument("The selected block value is no longer available.");
        const auto source = baseline_.sources.entries().find(input->second.source_name);
        if (source == baseline_.sources.entries().end())
            throw std::invalid_argument("The source document for this block value is unavailable.");

        std::filesystem::path source_path = path_from_utf8(source->second.path);
        std::size_t source_line = input->second.source_line;
        if (source->second.embedded) {
            const auto parent = baseline_.sources.entries().find(source->second.parent.name);
            if (parent == baseline_.sources.entries().end())
                throw std::invalid_argument("The parent document for this embedded block value is unavailable.");
            source_path = path_from_utf8(parent->second.path);
            source_line = source->second.parent.line_number;
        }
        if (source_path.empty())
            throw std::invalid_argument("The source document for this block value has no file path.");

        const auto source_absolute = source_path.is_absolute() ? source_path : root_ / source_path;
        const auto canonical_source = canonical_or_absolute(source_absolute);
        const ProjectBundleFile* document_file = nullptr;
        for (const auto& file : bundle_.files) {
            const auto bundled_path = canonical_or_absolute(root_ / path_from_utf8(file.path));
            if (bundled_path == canonical_source) {
                document_file = &file;
                break;
            }
        }
        if (!document_file)
            throw std::invalid_argument("The source document for this block value is not part of the project bundle.");

        std::string document = document_file->text;
        std::size_t offset = 0;
        for (std::size_t line = 1; line < source_line; ++line) {
            const auto newline = document.find('\n', offset);
            if (newline == std::string::npos)
                throw std::invalid_argument("The block value source line is outside its document.");
            offset = newline + 1;
        }
        const auto position = document.find(input->second.code, offset);
        if (position == std::string::npos)
            throw std::invalid_argument("Cannot locate the original block value in its source document.");
        document.replace(position, input->second.code.size(), text);
        return {document_file->path, std::move(document)};
    }

    void EditSession::save_block(const std::string& path, const std::string& text) {
        const auto replacement = document_for_block(path, text);
        save_document(replacement.first, replacement.second);
    }

    void EditSession::create_code_source(const std::string& filename) {
        create_source(filename, std::nullopt);
    }

    void EditSession::create_named_source(const std::string& name, const std::string& filename) {
        if (name.empty() || !(std::isalpha(static_cast<unsigned char>(name.front())) || name.front() == '_') ||
            !std::all_of(name.begin() + 1, name.end(), [](unsigned char ch) {
                return std::isalnum(ch) || ch == '_';
            }))
            throw std::invalid_argument("Named source name must start with a letter or '_' and contain only letters, digits, and '_'.");
        if (baseline_.sources.entries().find(name) != baseline_.sources.entries().end())
            throw std::runtime_error("Source name is already used in the project: " + name);
        create_source(filename, name);
    }

    void EditSession::create_source(const std::string& filename, const std::optional<std::string>& source_name) {
        if (standalone_)
            throw std::logic_error("Creating sources requires a DIPfile project.");
        const auto relative = checked_path(filename);
        if (relative.has_parent_path() || relative.extension() != ".dip" ||
            relative.filename() == ".dip")
            throw std::invalid_argument("New source must be a .dip filename in the project directory.");
        const auto name = generic_path_to_utf8(relative);
        if (!std::all_of(name.begin(), name.end(), [](unsigned char ch) {
                return std::isalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == ' ';
            }))
            throw std::invalid_argument("Source filename may contain only letters, digits, spaces, '.', '-' and '_'.");
        if (contains_document(name))
            throw std::runtime_error("Source is already registered in the project: " + name);
        const auto target = root_ / relative;
        if (std::filesystem::exists(target) || std::filesystem::is_symlink(target))
            throw std::runtime_error("Refusing to replace existing file: " + path_to_utf8(target));

        const auto manifest_file = root_ / path_from_utf8(bundle_.entry);
        const auto& original_manifest = find_file(bundle_, bundle_.entry).text;
        std::string edited_manifest = original_manifest;
        if (!edited_manifest.empty() && edited_manifest.back() != '\n')
            edited_manifest.push_back('\n');
        if (source_name)
            edited_manifest += "sources[]\n  name = \"" + *source_name + "\"\n  filepath = \"" + name + "\"\n";
        else
            edited_manifest += "code[]\n  file = \"" + name + "\"\n";
        const std::string initial_text = source_name ? "# New named source\n" : "# New source\n";
        ProjectBundle candidate_bundle = bundle_;
        for (auto& file : candidate_bundle.files)
            if (file.path == bundle_.entry) {
                file.text = edited_manifest;
                break;
            }
        candidate_bundle.files.push_back({name, initial_text});
        Environment candidate = evaluate(candidate_bundle, allow_unset_setup_values_, standalone_, root_);
        if (read_file(manifest_file) != original_manifest)
            throw std::runtime_error("DIPfile changed on disk; reload before creating a source.");

        static std::atomic<unsigned long long> sequence{0};
        const auto temporary = root_ /
            (name + ".snt-new-" + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)) + ".tmp");
        try {
            {
                std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
                if (!output)
                    throw std::runtime_error("Cannot create temporary source file: " + path_to_utf8(temporary));
                output << initial_text;
                output.flush();
                if (!output)
                    throw std::runtime_error("Cannot write temporary source file: " + path_to_utf8(temporary));
            }
            rename_new_directory(temporary, target);
            try {
                if (read_file(manifest_file) != original_manifest)
                    throw std::runtime_error("DIPfile changed on disk; reload before creating a source.");
                atomic_write(manifest_file, edited_manifest);
            } catch (...) {
                std::filesystem::remove(target);
                throw;
            }
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
        bundle_ = std::move(candidate_bundle);
        baseline_ = std::move(candidate);
        value_targets_.clear();
    }

    void EditSession::delete_override(const std::size_t project_entry_index) {
        if (standalone_)
            throw std::logic_error("Deleting overrides requires a DIPfile project.");
        const auto& entries = baseline_.project_entries();
        if (project_entry_index >= entries.size() || entries[project_entry_index].kind != ProjectEntry::Kind::Override ||
            entries[project_entry_index].resolved_path.empty())
            throw std::invalid_argument("The selected source is not a file-backed project override.");
        const auto& entry = entries[project_entry_index];
        const auto declared_file = path_from_utf8(entry.value);
        const auto source_file = declared_file.is_absolute() ? declared_file : root_ / declared_file;
        const auto override_file = canonical_or_absolute(source_file);
        const auto relative = override_file.lexically_relative(root_);
        if (relative.empty() || relative.is_absolute() || *relative.begin() == ".." ||
            std::filesystem::is_symlink(source_file))
            throw std::invalid_argument("The override file must be a regular file inside the project directory.");
        const auto manifest_file = root_ / path_from_utf8(bundle_.entry);
        const auto& original_manifest = find_file(bundle_, bundle_.entry).text;
        const auto& original_override = find_file(bundle_, generic_path_to_utf8(relative)).text;
        const std::string edited_manifest = without_override_registration(original_manifest, entry.line);
        ProjectBundle candidate_bundle = bundle_;
        for (auto& file : candidate_bundle.files)
            if (file.path == bundle_.entry) {
                file.text = edited_manifest;
                break;
            }
        candidate_bundle.files.erase(
            std::remove_if(candidate_bundle.files.begin(), candidate_bundle.files.end(),
                           [&](const ProjectBundleFile& file) {
                               return file.path == generic_path_to_utf8(relative);
                           }),
            candidate_bundle.files.end()
        );
        Environment candidate = evaluate(candidate_bundle, allow_unset_setup_values_, standalone_, root_);
        if (read_file(manifest_file) != original_manifest || read_file(override_file) != original_override)
            throw std::runtime_error("The DIPfile or override changed on disk; reload before deleting it.");
        atomic_write(manifest_file, edited_manifest);
        std::filesystem::remove(override_file);
        bundle_ = std::move(candidate_bundle);
        baseline_ = std::move(candidate);
        value_targets_.clear();
    }

    void EditSession::save_document(const std::string& spelling, const std::string& text) {
        const auto relative = checked_path(spelling);
        const auto path = generic_path_to_utf8(relative);
        const auto& original = find_file(bundle_, path);
        ProjectBundle candidate_bundle = bundle_;
        for (auto& file : candidate_bundle.files)
            if (file.path == path) {
                file.text = text;
                break;
            }
        std::optional<Environment> candidate_environment;
        try {
            candidate_environment = evaluate(candidate_bundle, allow_unset_setup_values_, standalone_, root_);
        } catch (const std::exception&) {
            // Invalid text can still be saved; keep the last valid comparison baseline.
        }
        commit_document(path, text, std::move(candidate_environment));
    }

    void EditSession::commit_document(
        const std::string& path, const std::string& text, std::optional<Environment> candidate_environment
    ) {
        const auto relative = checked_path(path);
        const auto& original = find_file(bundle_, path);
        const auto target = root_ / relative;
        const auto resolved_parent = std::filesystem::canonical(target.parent_path());
        const auto parent_relative = resolved_parent.lexically_relative(root_);
        if (resolved_parent != root_ &&
            (parent_relative.empty() || parent_relative.is_absolute() ||
             (*parent_relative.begin() == "..")))
            throw std::invalid_argument("Edit target resolves outside the project directory.");
        if (std::filesystem::is_symlink(target) || read_file(target) != original.text)
            throw std::runtime_error("Source document changed on disk since it was loaded; reload before saving.");
        atomic_write(target, text);
        for (auto& file : bundle_.files)
            if (file.path == path) {
                file.text = text;
                if (candidate_environment)
                    baseline_ = std::move(*candidate_environment);
                value_targets_.clear();
                return;
            }
    }

    bool EditSession::save_as(
        const std::filesystem::path& destination_directory,
        const std::optional<std::string>& edited_path,
        const std::string& edited_text
    ) {
        if (standalone_)
            throw std::logic_error("Save As requires a DIPfile project.");
        if (destination_directory.empty() || destination_directory.filename().empty() ||
            destination_directory.filename() == "." || destination_directory.filename() == "..")
            throw std::invalid_argument("Save As requires a new project directory path.");
        const auto absolute_destination = std::filesystem::absolute(destination_directory).lexically_normal();
        const auto parent = std::filesystem::canonical(absolute_destination.parent_path());
        const auto destination = parent / absolute_destination.filename();
        if (std::filesystem::exists(destination) || std::filesystem::is_symlink(destination))
            throw std::runtime_error("Save As destination already exists: " + path_to_utf8(destination));

        ProjectBundle candidate_bundle = bundle_;
        if (edited_path) {
            const auto path = generic_path_to_utf8(checked_path(*edited_path));
            (void)find_file(candidate_bundle, path);
            for (auto& file : candidate_bundle.files)
                if (file.path == path) {
                    file.text = edited_text;
                    break;
                }
        }
        std::optional<Environment> candidate_environment;
        try {
            candidate_environment = evaluate(candidate_bundle, allow_unset_setup_values_, standalone_, destination);
        } catch (const std::exception&) {
            return false;
        }

        const auto staging = staging_directory(parent, "." + path_to_utf8(destination.filename()) + ".snt-save-");

        try {
            for (const auto& file : candidate_bundle.files) {
                const auto relative = checked_path(file.path);
                const auto output_path = staging / relative;
                std::filesystem::create_directories(output_path.parent_path());
                std::ofstream output(output_path, std::ios::binary | std::ios::trunc);
                if (!output)
                    throw std::runtime_error("Cannot create project document: " + path_to_utf8(output_path));
                output.write(file.text.data(), static_cast<std::streamsize>(file.text.size()));
                output.flush();
                if (!output)
                    throw std::runtime_error("Failed while writing project document: " + path_to_utf8(output_path));
            }
            rename_new_directory(staging, destination);
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove_all(staging, ignored);
            throw;
        }

        bundle_ = std::move(candidate_bundle);
        root_ = destination;
        baseline_ = std::move(*candidate_environment);
        value_targets_.clear();
        return true;
    }

} // namespace snt::dip
