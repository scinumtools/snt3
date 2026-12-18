#include "browser_view.h"

#include <algorithm>
#include <cstring>
#include <imgui.h>
#include <string>
#include <unordered_set>

namespace snt::view {

    namespace {
        bool represents_value(const ObjectInfo& object) {
            switch (object.node_dtype) {
            case dip::NodeDtype::Boolean:
            case dip::NodeDtype::Integer:
            case dip::NodeDtype::Float:
            case dip::NodeDtype::String:
            case dip::NodeDtype::Link:
            case dip::NodeDtype::Table:
            case dip::NodeDtype::Deferred:
                return true;
            default:
                return object.has_value;
            }
        }
    } // namespace

    const char* object_kind_name(const ObjectInfo& object) {
        if (object.role == ObjectRole::Project)
            return "Resolved nodes";
        if (object.role == ObjectRole::DIPfile)
            return "Project manifest";
        if (object.role == ObjectRole::ProjectFiles)
            return "Project files";
        if (object.role == ObjectRole::ProjectFolder)
            return "Project folder";
        if (object.role == ObjectRole::ProjectFile)
            return "Project file";
        if (object.role == ObjectRole::ManifestCategory)
            return "DIPfile category";
        if (object.role == ObjectRole::ManifestEntry)
            return "DIPfile entry";
        if (object.role == ObjectRole::LocalSources)
            return "Local sources";
        if (object.role == ObjectRole::NamedSourceNodes)
            return "Named source nodes";
        if (object.role == ObjectRole::NamedSourceNodeGroup)
            return "Named source node group";
        if (object.role == ObjectRole::BlockSources)
            return "Block value sources";
        if (object.role == ObjectRole::Sources)
            return "Named sources";
        if (object.role == ObjectRole::RawSources)
            return "Raw named sources";
        if (object.role == ObjectRole::Source)
            return "Named source";
        if (object.role == ObjectRole::CodeSource)
            return "Local source";
        if (object.role == ObjectRole::DIPfileSource)
            return "DIPfile source";
        if (object.role == ObjectRole::BlockSource)
            return "Block value source";
        if (object.role == ObjectRole::Overrides)
            return "Overrides";
        if (object.role == ObjectRole::Override)
            return "Overridden node";
        if (object.role == ObjectRole::Schemas)
            return "Schemas";
        if (object.role == ObjectRole::Schema)
            return "Schema";
        if (object.role == ObjectRole::Units)
            return "Custom units";
        if (object.role == ObjectRole::Unit)
            return "Custom unit";
        if (object.has_table)
            return "Table";
        if (represents_value(object) && !object.children.empty())
            return "Value and children";
        if (object.value_origin == dip::ValueOrigin::None)
            return "Value (none)";
        if (represents_value(object))
            return "Value";
        if (object.hierarchy_kind == dip::Path::Kind::Map)
            return "Map collection";
        if (object.hierarchy_kind == dip::Path::Kind::List)
            return "List collection";
        if (object.hierarchy_kind == dip::Path::Kind::Item)
            return "Collection item";
        return "Group";
    }

    namespace {

        ImVec4 source_kind_color(const std::string& kind) {
            if (kind == "code")
                return ImVec4(0.22f, 0.43f, 0.61f, 1.0f);
            if (kind == "override")
                return ImVec4(0.66f, 0.34f, 0.29f, 1.0f);
            if (kind == "manifest")
                return ImVec4(0.42f, 0.43f, 0.59f, 1.0f);
            if (kind == "dipl")
                return ImVec4(0.45f, 0.39f, 0.66f, 1.0f);
            if (kind == "array")
                return ImVec4(0.14f, 0.48f, 0.52f, 1.0f);
            if (kind == "table")
                return ImVec4(0.27f, 0.49f, 0.35f, 1.0f);
            if (kind == "text")
                return ImVec4(0.59f, 0.45f, 0.20f, 1.0f);
            return ImGui::GetStyleColorVec4(ImGuiCol_Text);
        }

        ImVec4 object_icon_color(const ObjectInfo& object) {
            if (!object.source_kind.empty())
                return source_kind_color(object.source_kind);
            if (object.role == ObjectRole::ProjectFiles || object.role == ObjectRole::ProjectFolder ||
                object.role == ObjectRole::ProjectFile)
                return ImVec4(0.34f, 0.47f, 0.59f, 1.0f);
            if (object.role == ObjectRole::DIPfile || object.role == ObjectRole::ManifestCategory ||
                object.role == ObjectRole::ManifestEntry)
                return ImVec4(0.39f, 0.47f, 0.56f, 1.0f);
            if (object.role == ObjectRole::Schemas || object.role == ObjectRole::Schema)
                return ImVec4(0.47f, 0.39f, 0.66f, 1.0f);
            if (object.role == ObjectRole::Overrides || object.role == ObjectRole::Override)
                return source_kind_color("override");
            if (object.role == ObjectRole::Units || object.role == ObjectRole::Unit)
                return ImVec4(0.61f, 0.45f, 0.22f, 1.0f);
            if (object.role == ObjectRole::LocalSources || object.role == ObjectRole::Sources ||
                object.role == ObjectRole::NamedSourceNodes || object.role == ObjectRole::NamedSourceNodeGroup ||
                object.role == ObjectRole::CodeSource || object.role == ObjectRole::DIPfileSource)
                return ImVec4(0.29f, 0.47f, 0.61f, 1.0f);
            if (object.role == ObjectRole::RawSources)
                return source_kind_color("text");
            if (object.role == ObjectRole::BlockSources || object.role == ObjectRole::BlockSource)
                return source_kind_color(object.role == ObjectRole::BlockSource ? object.source_kind : "array");
            if (object.has_table)
                return source_kind_color("table");
            if (represents_value(object))
                return ImVec4(0.24f, 0.48f, 0.54f, 1.0f);
            return ImVec4(0.39f, 0.46f, 0.53f, 1.0f);
        }

        void draw_kind_icon(const ObjectInfo& object, ImVec2 pos, float size) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImU32 color = ImGui::ColorConvertFloat4ToU32(object_icon_color(object));
            const auto point = [&](float x, float y) {
                return ImVec2(pos.x + x * size, pos.y + y * size);
            };
            if (object.role == ObjectRole::ProjectFile) {
                draw->AddRect(point(0.22f, 0.08f), point(0.78f, 0.92f), color, 0.0f, 0, 1.3f);
                draw->AddLine(point(0.33f, 0.45f), point(0.67f, 0.45f), color, 1.1f);
                draw->AddLine(point(0.33f, 0.63f), point(0.67f, 0.63f), color, 1.1f);
            } else if (object.role == ObjectRole::DIPfile || object.role == ObjectRole::ManifestCategory ||
                object.role == ObjectRole::ManifestEntry) {
                for (float x : {0.27f, 0.73f})
                    for (float y : {0.27f, 0.73f})
                        draw->AddCircle(point(x, y), size * 0.17f, color, 12, 1.2f);
                for (float x : {0.40f, 0.60f})
                    draw->AddLine(point(x, 0.27f), point(x, 0.73f), color, 1.2f);
                for (float y : {0.40f, 0.60f})
                    draw->AddLine(point(0.27f, y), point(0.73f, y), color, 1.2f);
            } else if (object.role == ObjectRole::Schemas || object.role == ObjectRole::Schema) {
                draw->PathLineTo(point(0.06f, 0.36f));
                draw->PathLineTo(point(0.23f, 0.24f));
                draw->PathLineTo(point(0.39f, 0.28f));
                draw->PathLineTo(point(0.5f, 0.42f));
                draw->PathLineTo(point(0.61f, 0.28f));
                draw->PathLineTo(point(0.77f, 0.24f));
                draw->PathLineTo(point(0.94f, 0.36f));
                draw->PathLineTo(point(0.8f, 0.72f));
                draw->PathLineTo(point(0.61f, 0.62f));
                draw->PathLineTo(point(0.5f, 0.86f));
                draw->PathLineTo(point(0.39f, 0.62f));
                draw->PathLineTo(point(0.2f, 0.72f));
                draw->PathStroke(color, 1.2f, ImDrawFlags_Closed);
                draw->AddCircleFilled(point(0.31f, 0.46f), size * 0.085f, color, 6);
                draw->AddCircleFilled(point(0.69f, 0.46f), size * 0.085f, color, 6);
            } else if (
                object.role == ObjectRole::LocalSources || object.role == ObjectRole::CodeSource ||
                object.role == ObjectRole::DIPfileSource ||
                object.role == ObjectRole::BlockSources || object.role == ObjectRole::BlockSource ||
                object.role == ObjectRole::Sources || object.role == ObjectRole::RawSources ||
                object.role == ObjectRole::Source
            ) {
                draw->AddLine(point(0.29f, 0.24f), point(0.06f, 0.50f), color, 1.2f);
                draw->AddLine(point(0.06f, 0.50f), point(0.29f, 0.76f), color, 1.2f);
                draw->AddLine(point(0.59f, 0.15f), point(0.40f, 0.85f), color, 1.2f);
                draw->AddLine(point(0.71f, 0.24f), point(0.94f, 0.50f), color, 1.2f);
                draw->AddLine(point(0.94f, 0.50f), point(0.71f, 0.76f), color, 1.2f);
            } else if (object.role == ObjectRole::Units || object.role == ObjectRole::Unit) {
                draw->AddRect(point(0.08f, 0.28f), point(0.92f, 0.76f), color);
                for (int tick = 0; tick < 4; ++tick) {
                    const float x = 0.24f + tick * 0.17f;
                    draw->AddLine(point(x, 0.28f), point(x, tick % 2 ? 0.48f : 0.57f), color);
                }
            } else if (object.has_table) {
                draw->AddRect(point(0.08f, 0.12f), point(0.92f, 0.88f), color, 1.2f);
                draw->AddLine(point(0.08f, 0.36f), point(0.92f, 0.36f), color, 1.2f);
                draw->AddLine(point(0.08f, 0.62f), point(0.92f, 0.62f), color, 1.2f);
                draw->AddLine(point(0.49f, 0.12f), point(0.49f, 0.88f), color, 1.2f);
            } else if (represents_value(object) && object.children.empty()) {
                draw->AddQuadFilled(
                    point(0.5f, 0.06f), point(0.94f, 0.5f), point(0.5f, 0.94f), point(0.06f, 0.5f), color
                );
            } else if (!object.has_value && object.hierarchy_kind == dip::Path::Kind::Map) {
                for (int row = 0; row < 2; ++row)
                    for (int column = 0; column < 2; ++column)
                        draw->AddRect(
                            point(0.08f + column * 0.47f, 0.08f + row * 0.47f),
                            point(0.45f + column * 0.47f, 0.45f + row * 0.47f),
                            color
                        );
            } else if (!object.has_value && object.hierarchy_kind == dip::Path::Kind::List) {
                for (int row = 0; row < 3; ++row) {
                    const float y = 0.2f + row * 0.3f;
                    draw->AddCircleFilled(point(0.15f, y), size * 0.055f, color);
                    draw->AddLine(point(0.35f, y), point(0.92f, y), color);
                }
            } else {
                draw->AddLine(point(0.08f, 0.25f), point(0.08f, 0.39f), color);
                draw->AddLine(point(0.08f, 0.25f), point(0.39f, 0.25f), color);
                draw->AddLine(point(0.39f, 0.25f), point(0.5f, 0.39f), color);
                draw->AddLine(point(0.5f, 0.39f), point(0.92f, 0.39f), color);
                draw->AddRect(point(0.08f, 0.39f), point(0.92f, 0.88f), color, size * 0.1f);
                if (represents_value(object))
                    draw->AddCircleFilled(point(0.76f, 0.69f), size * 0.13f, color);
            }
        }

        const char* source_kind_label(const std::string& kind) {
            if (kind == "code")
                return "Code source";
            if (kind == "override")
                return "Override source";
            if (kind == "dipl")
                return "DIPL source";
            if (kind == "array")
                return "Array data";
            if (kind == "table")
                return "Table data";
            if (kind == "text")
                return "Plain text";
            return "";
        }

        void draw_source_kind_icon(const std::string& kind, ImVec2 pos, float size) {
            if (kind.empty())
                return;
            auto* draw = ImGui::GetWindowDrawList();
            const ImU32 color = ImGui::ColorConvertFloat4ToU32(source_kind_color(kind));
            const auto point = [&](float x, float y) { return ImVec2(pos.x + x * size, pos.y + y * size); };
            if (kind == "array") {
                for (int row = 0; row < 2; ++row)
                    for (int column = 0; column < 2; ++column)
                        draw->AddRect(
                            point(0.08f + column * 0.46f, 0.08f + row * 0.46f),
                            point(0.43f + column * 0.46f, 0.43f + row * 0.46f),
                            color
                        );
            } else if (kind == "table") {
                draw->AddRect(point(0.08f, 0.08f), point(0.92f, 0.92f), color);
                draw->AddLine(point(0.08f, 0.37f), point(0.92f, 0.37f), color);
                draw->AddLine(point(0.08f, 0.64f), point(0.92f, 0.64f), color);
                draw->AddLine(point(0.43f, 0.08f), point(0.43f, 0.92f), color);
            } else if (kind == "text" || kind == "dipl") {
                draw->AddRect(point(0.18f, 0.06f), point(0.82f, 0.94f), color);
                if (kind == "dipl") {
                    draw->AddLine(point(0.31f, 0.36f), point(0.24f, 0.48f), color);
                    draw->AddLine(point(0.24f, 0.48f), point(0.31f, 0.60f), color);
                    draw->AddLine(point(0.69f, 0.36f), point(0.76f, 0.48f), color);
                    draw->AddLine(point(0.76f, 0.48f), point(0.69f, 0.60f), color);
                } else {
                    for (float y : {0.34f, 0.51f, 0.68f})
                        draw->AddLine(point(0.30f, y), point(0.70f, y), color);
                }
            } else if (kind == "override") {
                draw->AddLine(point(0.18f, 0.76f), point(0.70f, 0.24f), color, 1.5f);
                draw->AddLine(point(0.60f, 0.20f), point(0.78f, 0.38f), color, 1.5f);
                draw->AddLine(point(0.15f, 0.84f), point(0.35f, 0.80f), color, 1.5f);
                draw->AddLine(point(0.15f, 0.84f), point(0.20f, 0.64f), color, 1.5f);
            } else if (kind == "code") {
                draw->AddLine(point(0.32f, 0.20f), point(0.10f, 0.50f), color, 1.5f);
                draw->AddLine(point(0.10f, 0.50f), point(0.32f, 0.80f), color, 1.5f);
                draw->AddLine(point(0.68f, 0.20f), point(0.90f, 0.50f), color, 1.5f);
                draw->AddLine(point(0.90f, 0.50f), point(0.68f, 0.80f), color, 1.5f);
                draw->AddLine(point(0.59f, 0.12f), point(0.41f, 0.88f), color, 1.2f);
            }
        }

        void mark_tree_nodes(
            const ViewerModel& model, const ObjectInfo& object, std::unordered_set<std::string>& paths
        ) {
            for (const auto& path : object.children) {
                const auto* item = model.object(path);
                if (!item || item->children.empty())
                    continue;
                paths.insert(path);
                mark_tree_nodes(model, *item, paths);
            }
        }

        bool draw_expansion_button(const char* id, bool expand) {
            const float size = ImGui::GetFrameHeight();
            const bool clicked = ImGui::Button(id, ImVec2(size, size));
            const ImVec2 pos = ImGui::GetItemRectMin();
            const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
            auto* draw = ImGui::GetWindowDrawList();
            const auto point = [&](float x, float y) {
                return ImVec2(pos.x + x * size, pos.y + y * size);
            };
            draw->AddRect(point(0.2f, 0.2f), point(0.8f, 0.8f), color);
            draw->AddLine(point(0.34f, 0.5f), point(0.66f, 0.5f), color);
            if (expand)
                draw->AddLine(point(0.5f, 0.34f), point(0.5f, 0.66f), color);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s all branches", expand ? "Expand" : "Collapse");
            return clicked;
        }

        bool draw_history_button(const char* id, bool forward, bool enabled) {
            const float size = ImGui::GetFrameHeight();
            ImGui::BeginDisabled(!enabled);
            const bool clicked = ImGui::Button(id, ImVec2(size, size));
            const ImVec2 pos = ImGui::GetItemRectMin();
            const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
            auto* draw = ImGui::GetWindowDrawList();
            const auto point = [&](float x, float y) {
                return ImVec2(pos.x + x * size, pos.y + y * size);
            };
            const float tip = forward ? 0.74f : 0.26f;
            const float tail = forward ? 0.26f : 0.74f;
            const float shoulder = forward ? 0.54f : 0.46f;
            draw->AddLine(point(tail, 0.5f), point(tip, 0.5f), color, 1.5f);
            draw->AddLine(point(shoulder, 0.3f), point(tip, 0.5f), color, 1.5f);
            draw->AddLine(point(shoulder, 0.7f), point(tip, 0.5f), color, 1.5f);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s in browsing history", forward ? "Forward" : "Back");
            ImGui::EndDisabled();
            return clicked;
        }

        void draw_tree(ViewerModel& model, const ObjectInfo& object, const std::string& query,
                       TreeExpansionState& expansion) {
            for (const auto& path : object.children) {
                const auto* item = model.object(path);
                if (!item || !model.matches_search(item->path, query))
                    continue;
                ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
                                           ImGuiTreeNodeFlags_SpanAvailWidth;
                if (item->children.empty())
                    flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
                if (model.selection() == path)
                    flags |= ImGuiTreeNodeFlags_Selected;
                if (!query.empty())
                    flags |= ImGuiTreeNodeFlags_DefaultOpen;
                if (item->role == ObjectRole::Project || item->role == ObjectRole::DIPfile ||
                    item->role == ObjectRole::ProjectFiles ||
                    item->role == ObjectRole::LocalSources || item->role == ObjectRole::BlockSources ||
                    item->role == ObjectRole::Sources || item->role == ObjectRole::RawSources ||
                    item->role == ObjectRole::NamedSourceNodes || item->role == ObjectRole::NamedSourceNodeGroup ||
                    item->role == ObjectRole::Overrides || item->role == ObjectRole::Schemas ||
                    item->role == ObjectRole::Units)
                    flags |= ImGuiTreeNodeFlags_DefaultOpen;
                if (expansion.pending.erase(path) > 0) {
                    ImGui::SetNextItemOpen(expansion.open, ImGuiCond_Always);
                } else if (!expansion.suppress_selection_open) {
                    const auto* selected = model.object(model.selection());
                    for (std::string ancestor = selected ? selected->parent : std::string{}; !ancestor.empty();) {
                        if (ancestor == path) {
                            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
                            break;
                        }
                        const auto* parent = model.object(ancestor);
                        ancestor = parent ? parent->parent : std::string{};
                    }
                }
                const ImVec2 cursor = ImGui::GetCursorScreenPos();
                const bool open = ImGui::TreeNodeEx(item->path.c_str(), flags, "   %s", item->label.c_str());
                const float icon_size = ImGui::GetFontSize() * 0.72f;
                const auto& style = ImGui::GetStyle();
                const ImVec2 icon_pos(
                    cursor.x + ImGui::GetFontSize() + 2.0f * style.FramePadding.x + 1.0f,
                    ImGui::GetItemRectMin().y + (ImGui::GetItemRectSize().y - icon_size) * 0.5f
                );
                draw_object_icon(*item, icon_pos, icon_size);
                if (!item->source_kind.empty()) {
                    const float text_start = cursor.x + ImGui::GetFontSize() + 2.0f * style.FramePadding.x +
                                             ImGui::CalcTextSize("   ").x;
                    const float badge_x = text_start + ImGui::CalcTextSize(item->label.c_str()).x + 5.0f;
                    const ImVec2 badge_pos(
                        badge_x,
                        ImGui::GetItemRectMin().y + (ImGui::GetItemRectSize().y - icon_size) * 0.5f
                    );
                    draw_source_kind_icon(item->source_kind, badge_pos, icon_size);
                }
                if (ImGui::IsItemHovered()) {
                    const char* source_kind = source_kind_label(item->source_kind);
                    if (*source_kind)
                        ImGui::SetTooltip("%s · %s", source_kind, object_kind_name(*item));
                    else
                        ImGui::SetTooltip("%s", object_kind_name(*item));
                }
                if (ImGui::IsItemClicked())
                    model.select(path);
                if (open && !item->children.empty()) {
                    draw_tree(model, *item, query, expansion);
                    ImGui::TreePop();
                }
            }
        }

    } // namespace

    void draw_object_icon(const ObjectInfo& object, ImVec2 position, float size) {
        draw_kind_icon(object, position, size);
    }

    void draw_browser(ViewerModel& model, BrowserViewState& state) {
        state.follow_selection(model);
        const auto tabs = browser_tabs(model);
        const auto& style = ImGui::GetStyle();
        const float available = (std::max)(1.0f, ImGui::GetContentRegionAvail().x);
        float row_width = 0.0f;
        ImGui::PushID("Browser tabs");
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, style.TabRounding);
        for (const auto& tab : tabs) {
            const float width = (std::min)(available, ImGui::CalcTextSize(tab.label.c_str()).x + 2.0f * style.FramePadding.x);
            if (row_width > 0.0f && row_width + style.ItemSpacing.x + width <= available) {
                ImGui::SameLine();
                row_width += style.ItemSpacing.x;
            } else {
                row_width = 0.0f;
            }
            const bool selected = state.active_tab == tab.label;
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(selected ? ImGuiCol_TabActive : ImGuiCol_Tab));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_TabHovered));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImGui::GetStyleColorVec4(ImGuiCol_TabActive));
            if (ImGui::Button(tab.label.c_str(), ImVec2(width, 0.0f)))
                state.activate(model, tab.label);
            ImGui::PopStyleColor(3);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", tab.label.c_str());
            row_width += width;
        }
        ImGui::PopStyleVar();
        ImGui::PopID();
        ImGui::Separator();
        for (const auto& tab : tabs) {
            if (tab.label != state.active_tab)
                continue;
            auto& panel = state.tabs[tab.label];
            auto& expansion = panel.expansion;
            if (expansion.suppress_selection_open && model.selection() != expansion.selection_at_collapse)
                expansion.suppress_selection_open = false;
            ImGui::PushID(tab.label.c_str());
            const float button_size = ImGui::GetFrameHeight();
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            ImGui::SetNextItemWidth((std::max)(1.0f, ImGui::GetContentRegionAvail().x - 4.0f * (button_size + spacing)));
            panel.search.reserve((std::max<std::size_t>)(panel.search.capacity(), 256));
            const auto resize_search = [](ImGuiInputTextCallbackData* data) {
                if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
                    auto* text = static_cast<std::string*>(data->UserData);
                    text->resize(static_cast<std::size_t>(data->BufTextLen));
                    data->Buf = text->data();
                }
                return 0;
            };
            if (ImGui::InputTextWithHint("##search", "Search this tab", panel.search.data(), panel.search.capacity() + 1,
                                         ImGuiInputTextFlags_CallbackResize, resize_search, &panel.search)) {
                panel.search.resize(std::strlen(panel.search.c_str()));
                model.set_search(panel.search);
            }
            ImGui::SameLine();
            if (draw_history_button("##history_back", false, model.can_back()))
                model.back();
            ImGui::SameLine();
            if (draw_history_button("##history_forward", true, model.can_forward()))
                model.forward();
            ImGui::SameLine();
            const bool expand_all = draw_expansion_button("##expand_all", true);
            ImGui::SameLine();
            const bool collapse_all = draw_expansion_button("##collapse_all", false);
            if (expand_all || collapse_all) {
                expansion.pending.clear();
                for (const auto& section : tab.sections)
                    mark_tree_nodes(model, *model.object(section), expansion.pending);
                expansion.open = expand_all;
                expansion.suppress_selection_open = collapse_all;
                expansion.selection_at_collapse = model.selection();
            }
            ImGui::BeginChild("Browser tree", ImVec2(0.0f, 0.0f));
            bool matches = false;
            for (const auto& section_path : tab.sections) {
                const auto* section = model.object(section_path);
                if (!section || !model.matches_search(section_path, panel.search))
                    continue;
                if (tab.sections.size() > 1) {
                    ImGui::Separator();
                    if (ImGui::Selectable(section->label.c_str(), model.selection() == section_path))
                        model.select(section_path);
                }
                for (const auto& child : section->children)
                    matches = matches || model.matches_search(child, panel.search);
                draw_tree(model, *section, panel.search, expansion);
            }
            if (!matches)
                ImGui::TextDisabled("%s", panel.search.empty() ? "No items in this tab." : "No matches in this tab.");
            ImGui::EndChild();
            ImGui::PopID();
        }
        state.follow_selection(model);
    }

} // namespace snt::view
