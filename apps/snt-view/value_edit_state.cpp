#include "value_edit_state.h"

#include <exception>
#include <utility>

namespace snt::view {
    void ValueEditState::open(ViewerModel& model, const ObjectInfo& object) {
        *this = {};
        active = open_requested = true;
        revision = model.revision();
        path = object.source_name.empty() ? object.node_path : object.source_name + "?" + object.node_path;
        try {
            targets = model.value_edit_targets(object);
            if (targets.size() == 1)
                choose(0);
            else if (targets.empty())
                error = "This parameter has no retained source assignment to edit.";
        } catch (const std::exception& exception) {
            error = exception.what();
        }
    }

    void ValueEditState::choose(std::size_t index) {
        const auto& choice = targets.at(index);
        selected = index;
        value = choice.value_text;
        policy = dip::ValueEditPolicy::LiteralOnly;
        preview.reset();
        error.clear();
    }

    void ValueEditState::set_value(std::string text) {
        if (value == text)
            return;
        value = std::move(text);
        invalidate_preview();
    }

    void ValueEditState::set_policy(dip::ValueEditPolicy replacement_policy) {
        if (policy == replacement_policy)
            return;
        policy = replacement_policy;
        invalidate_preview();
    }

    void ValueEditState::invalidate_preview() {
        preview.reset();
        error.clear();
    }

    const dip::ValueEditTarget* ValueEditState::target() const {
        return selected && *selected < targets.size() ? &targets[*selected] : nullptr;
    }

    bool ValueEditState::current(const ViewerModel& model) const {
        return active && revision == model.revision() && model.value_edit_unavailable_reason().empty();
    }

    bool ValueEditState::can_preview(const ViewerModel& model) const {
        return current(model) && target() && target()->editable();
    }

    bool ValueEditState::can_save(const ViewerModel& model) const {
        return can_preview(model) && preview && preview->candidate_valid;
    }

    void ValueEditState::check(const ViewerModel& model) {
        preview.reset();
        error.clear();
        if (!can_preview(model)) {
            error = "Choose an editable assignment from the current project revision.";
            return;
        }
        try {
            preview = model.preview_value(target()->id, value, policy);
        } catch (const std::exception& exception) {
            error = exception.what();
        }
    }

    bool ValueEditState::save(ViewerModel& model) {
        if (!can_save(model)) {
            error = "Preview the current value successfully before saving.";
            return false;
        }
        if (!model.save_value(target()->id, value, policy)) {
            error = model.error();
            preview.reset();
            return false;
        }
        active = false;
        return true;
    }
} // namespace snt::view
