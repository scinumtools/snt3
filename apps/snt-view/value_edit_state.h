#ifndef SNT_VIEW_VALUE_EDIT_STATE_H
#define SNT_VIEW_VALUE_EDIT_STATE_H

#include "viewer_model.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace snt::view {
    /** A single GUI draft. Parsing, source ranges, validation and writes belong to EditSession. */
    struct ValueEditState {
        bool active = false;
        bool open_requested = false;
        std::size_t revision = 0;
        std::string path;
        std::vector<dip::ValueEditTarget> targets;
        std::optional<std::size_t> selected;
        std::string value;
        dip::ValueEditPolicy policy = dip::ValueEditPolicy::LiteralOnly;
        std::optional<dip::PreviewResult> preview;
        std::string error;

        void open(ViewerModel& model, const ObjectInfo& object);
        void choose(std::size_t index);
        void set_value(std::string text);
        void set_policy(dip::ValueEditPolicy replacement_policy);
        void invalidate_preview();
        const dip::ValueEditTarget* target() const;
        bool current(const ViewerModel& model) const;
        bool can_preview(const ViewerModel& model) const;
        bool can_save(const ViewerModel& model) const;
        void check(const ViewerModel& model);
        bool save(ViewerModel& model);
    };
} // namespace snt::view
#endif
