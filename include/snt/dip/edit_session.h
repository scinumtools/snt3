#ifndef SNT_DIP_EDIT_SESSION_H
#define SNT_DIP_EDIT_SESSION_H

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <snt/dip/environment.h>
#include <snt/dip/inspect/inspection.h>
#include <snt/dip/preview.h>
#include <snt/dip/project_bundle.h>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip {

    /** LiteralOnly protects both the existing RHS and its replacement. */
    enum class ValueEditPolicy { LiteralOnly, ReplaceExpression };

    /** One source assignment, selected explicitly rather than by path precedence.
     * IDs belong to the issuing session revision; display fields are not edit authority.
     */
    struct ValueEditTarget {
        std::uint64_t id = 0;
        std::string path;
        InspectedSourceLocation location;
        std::string document; ///< Bundled project-relative document, when available.
        SourceRange range;
        std::string value_text; ///< Original RHS, including units and string delimiters.
        bool literal = false;
        std::string unavailable_reason;
        bool editable() const { return unavailable_reason.empty(); }
    };

    /**
     * A source editing session for a file-backed DIP project or standalone DIPL file.
     *
     * The session retains the project as an in-memory bundle. Candidate text is
     * evaluated by replaying that bundle, so relative includes and normal DIP
     * phase ordering are identical to a regular project load. The viewer can
     * use this API without implementing parsing, evaluation, or diff logic.
     */
    class EditSession {
      public:
        /** Load a project or standalone .dip/.dipl file for editing. */
        explicit EditSession(const std::filesystem::path& artifact, bool allow_unset_setup_values = false);

        /** Return the original packaged project. */
        const ProjectBundle& bundle() const { return bundle_; }

        /** Test whether a normalized project-relative path is in the bundle. */
        bool contains_document(const std::string& path) const;

        /** Return the current session text for a bundled document. */
        const std::string& document_text(const std::string& path) const;

        /** List the applied override, modifications, and declaration for a path.
         * Named-source paths use source?path. Uneditable locations carry a reason.
         * Repeated queries reuse IDs until any successful session mutation.
         */
        std::vector<ValueEditTarget> value_edit_targets(const std::string& path);

        /** Replace exactly one complete RHS in memory and validate the resulting project.
         * Errors, including stale targets and policy violations, are returned as diagnostics.
         */
        PreviewResult preview_value(
            std::uint64_t target, const std::string& value, ValueEditPolicy policy = ValueEditPolicy::LiteralOnly
        ) const;

        /** Validate and atomically save one RHS. Failure leaves the source unchanged.
         * All bundled files must still match the session. Successful saves invalidate all target IDs.
         */
        void save_value(
            std::uint64_t target, const std::string& value, ValueEditPolicy policy = ValueEditPolicy::LiteralOnly
        );

        /**
         * Evaluate a candidate replacement for an existing project-relative
         * document, returning baseline/candidate diagnostics and a comparison.
         * The path must name a file already present in the packaged project.
         */
        PreviewResult preview_document(const std::string& path, const std::string& text) const;

        /** Validate edited text using the recorded array or table block format. */
        PreviewResult preview_block(const std::string& path, const std::string& text) const;

        /**
         * Write a document back only if its on-disk contents still match the
         * version loaded by this session. The path must be an existing bundled
         * document. Invalid drafts may be saved; the comparison baseline is
         * updated only when evaluation succeeds. Use save_value() for strict edits.
         */
        void save_document(const std::string& path, const std::string& text);

        /** Replace and save one block value inside its original bundled source document. */
        void save_block(const std::string& path, const std::string& text);

        /** Create a new project-root .dip source and register it as a code[] entry. */
        void create_code_source(const std::string& filename);

        /** Create a new project-root .dip source and register it as a named sources[] entry. */
        void create_named_source(const std::string& name, const std::string& filename);

        /** Delete one file-backed override and its DIPfile registration after validating the remaining project. */
        void delete_override(std::size_t project_entry_index);

        /**
         * Copy the bundled project into a new directory. The destination must
         * not exist. An optional document replacement is included in the copy.
         * Throws on filesystem errors; returns false without creating a copy
         * when its candidate project does not evaluate successfully.
         */
        bool save_as(
            const std::filesystem::path& destination_directory,
            const std::optional<std::string>& edited_path = std::nullopt,
            const std::string& edited_text = {}
        );

      private:
        std::pair<std::string, std::string> document_for_value(
            std::uint64_t target, const std::string& value, ValueEditPolicy policy
        ) const;
        void check_bundle_unchanged() const;
        void commit_document(const std::string& path, const std::string& text, std::optional<Environment> candidate);
        void create_source(const std::string& filename, const std::optional<std::string>& name);
        std::pair<std::string, std::string> document_for_block(const std::string& path,
                                                               const std::string& text) const;
        ProjectBundle bundle_;
        std::filesystem::path root_;
        bool standalone_ = false;
        bool allow_unset_setup_values_ = false;
        Environment baseline_;
        std::map<std::uint64_t, ValueEditTarget> value_targets_;
    };

} // namespace snt::dip

#endif
