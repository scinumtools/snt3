#ifndef SNT_API_DIP_SEMANTIC_H
#define SNT_API_DIP_SEMANTIC_H

#include <filesystem>
#include <memory>
#include <snt/dip/inspect/inspector.h>
#include <snt/dip/preview.h>
#include <string>
#include <utility>
#include <vector>

namespace snt::api {

    /** Application-facing entry points sharing one versioned JSON contract.
     * Descriptions and lists reuse one evaluated input; preview evaluates separately.
     */
    class DIPSemantic {
      public:
        explicit DIPSemantic(std::filesystem::path input, bool record_dependency_graph = false)
            : input_(std::move(input)), record_dependency_graph_(record_dependency_graph) {}

        std::string describe_json(const std::string& path, std::size_t max_value_elements = 16) const;
        std::string override_contract_json(const std::string& path) const;
        std::string schemas_json() const;
        std::string sources_json() const;
        /** Return immediate child names or list indices at an evaluated path. */
        std::vector<std::string> entry_names(const std::string& path) const;
        /** Serialize entry_names() as a JSON string array. */
        std::string entry_names_json(const std::string& path) const;
        std::string list_json(
            const std::string& query = "?",
            const dip::TagFilter& tags = {},
            std::size_t limit = 100,
            std::size_t max_value_elements = 0
        ) const;
        std::string records_json(const dip::RecordQuery& query) const;
        /** Format record fields using the same cached native environment as records_json(). */
        std::string records_text(const dip::RecordQuery& query, dip::RecordFormat format, bool header = false) const;
        std::string preview_json(
            const std::vector<dip::PreviewOverride>& overrides, std::size_t max_details = 50
        ) const;
        /** Reload the input after it changes; a failed reload preserves the current view. */
        void reload();

      private:
        const dip::Inspector& inspector() const;
        std::filesystem::path input_;
        bool record_dependency_graph_ = false;
        mutable std::unique_ptr<dip::Environment> environment_;
        mutable std::unique_ptr<dip::Inspector> inspector_;
    };

} // namespace snt::api

#endif
