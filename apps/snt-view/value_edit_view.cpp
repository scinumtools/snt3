#include "value_edit_view.h"

#include "inspector_view.h"
#include "notifications.h"

#include <algorithm>
#include <cstring>
#include <imgui.h>
#include <string>

namespace snt::view {
    namespace {
        std::string assignment_label(const dip::ValueEditTarget& target) {
            const char* role = "Assignment";
            switch (target.location.role) {
            case dip::SourceLocationRole::Declaration:
                role = "Declaration";
                break;
            case dip::SourceLocationRole::Modification:
                role = "Modification";
                break;
            case dip::SourceLocationRole::Override:
                role = "Override";
                break;
            default:
                break;
            }
            const auto& file = target.document.empty() ? target.location.source.path : target.document;
            return std::string(role) + " - " + file + ":" + std::to_string(target.location.line);
        }

        int resize_value(ImGuiInputTextCallbackData* data) {
            if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
                auto* text = static_cast<std::string*>(data->UserData);
                text->resize(static_cast<std::size_t>(data->BufTextLen));
                data->Buf = text->data();
            }
            return 0;
        }
    } // namespace

    void draw_value_edit_action(ViewerModel& model, ValueEditState& state, bool source_dirty, bool setup_dirty) {
        const auto* object = model.object(model.selection());
        if (!object || (object->role != ObjectRole::Path && object->role != ObjectRole::Override) ||
            object->node_path.empty() ||
            (!object->has_value &&
             (object->node_dtype == dip::NodeDtype::None || object->node_dtype == dip::NodeDtype::Group)))
            return;
        std::string reason = model.value_edit_unavailable_reason();
        if (source_dirty)
            reason = "Save or discard the source draft before editing a value.";
        else if (setup_dirty)
            reason = "Commit or reset the pending setup answers before editing a value.";
        ImGui::BeginDisabled(!reason.empty());
        if (ImGui::Button("Edit value..."))
            state.open(model, *object);
        ImGui::EndDisabled();
        if (!reason.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", reason.c_str());
    }

    void draw_value_edit_dialog(
        ViewerModel& model, ValueEditState& state, SourceNavigationState& navigation, NotificationCenter& notifications
    ) {
        if (state.open_requested) {
            ImGui::OpenPopup("Edit value");
            state.open_requested = false;
        }
        ImGui::SetNextWindowSize(ImVec2(660.0f, 540.0f), ImGuiCond_Appearing);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (!ImGui::BeginPopupModal("Edit value", nullptr, ImGuiWindowFlags_NoSavedSettings))
            return;
        ImGui::TextWrapped("Parameter: %s", state.path.c_str());
        ImGui::TextUnformatted("Source assignment");
        ImGui::SetNextItemWidth(-1.0f);
        const auto* target = state.target();
        const auto selected_label = target ? assignment_label(*target) : "Choose an assignment";
        if (ImGui::BeginCombo("##assignment", selected_label.c_str())) {
            for (std::size_t index = 0; index < state.targets.size(); ++index) {
                ImGui::PushID(static_cast<int>(index));
                if (ImGui::Selectable(assignment_label(state.targets[index]).c_str(), state.selected == index))
                    state.choose(index);
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        target = state.target();
        if (target && !target->editable())
            ImGui::TextWrapped("%s", target->unavailable_reason.c_str());
        if (!state.current(model))
            ImGui::TextWrapped("The project changed. Cancel and reopen this editor to select a current assignment.");
        ImGui::TextUnformatted("Value (DIPL, including units and string quotes)");
        auto& draft = state.value;
        draft.reserve((std::max<std::size_t>)(draft.capacity(), 256));
        ImGui::BeginDisabled(!state.can_preview(model));
        if (ImGui::InputTextMultiline(
                "##value",
                draft.data(),
                draft.capacity() + 1,
                ImVec2(-1.0f, ImGui::GetTextLineHeight() * 6.0f),
                ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_AllowTabInput,
                resize_value,
                &draft
            )) {
            draft.resize(std::strlen(draft.c_str()));
            state.invalidate_preview();
        }
        bool replace_expression = state.policy == dip::ValueEditPolicy::ReplaceExpression;
        if (ImGui::Checkbox("Replace expression", &replace_expression))
            state.set_policy(
                replace_expression ? dip::ValueEditPolicy::ReplaceExpression : dip::ValueEditPolicy::LiteralOnly
            );
        ImGui::EndDisabled();
        if (target && !target->literal && target->editable())
            ImGui::TextWrapped(
                "This assignment contains an expression or reference. Enable Replace expression to change it."
            );
        ImGui::BeginDisabled(!state.can_preview(model));
        if (ImGui::Button("Preview"))
            state.check(model);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!state.can_save(model));
        const bool save = ImGui::Button("Save");
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel");
        ImGui::Separator();
        ImGui::BeginChild("Value edit result", ImVec2(0.0f, 0.0f));
        if (!state.error.empty())
            ImGui::TextWrapped("%s", state.error.c_str());
        if (state.preview)
            ImGui::TextWrapped("%s", preview_report(*state.preview).c_str());
        ImGui::EndChild();
        if (save && state.save(model)) {
            navigation.clear();
            notifications.notify(
                model.stale() ? "Value saved, but reload failed: " + model.error()
                              : "Value saved and project reloaded.",
                model.stale() ? NoticeLevel::Warning : NoticeLevel::Info
            );
            ImGui::CloseCurrentPopup();
        } else if (cancel) {
            state = {};
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
} // namespace snt::view
