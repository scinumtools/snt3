#include "browser_state.h"

#include <algorithm>

namespace snt::view {
    std::vector<BrowserTab> browser_tabs(const ViewerModel& model) {
        std::vector<BrowserTab> tabs{
            {"Files", {"@files"}},
            {"Project", {"@dipfile"}},
            {"Parameters", {"@project", "@overrides", "@named-nodes"}},
            {"Schemas", {"@schemas"}},
            {"Units", {"@units"}},
            {"Sources", {"@local", "@sources", "@blocks", "@raw_sources"}}
        };
        for (auto& tab : tabs)
            tab.sections.erase(
                std::remove_if(
                    tab.sections.begin(), tab.sections.end(), [&](const auto& path) { return !model.object(path); }
                ),
                tab.sections.end()
            );
        tabs.erase(
            std::remove_if(tabs.begin(), tabs.end(), [](const auto& tab) { return tab.sections.empty(); }), tabs.end()
        );
        return tabs;
    }

    std::string browser_tab_for(const ViewerModel& model, const std::string& path) {
        const auto tabs = browser_tabs(model);
        for (const auto* object = model.object(path); object && !object->path.empty();
             object = model.object(object->parent))
            for (const auto& tab : tabs)
                if (std::find(tab.sections.begin(), tab.sections.end(), object->path) != tab.sections.end())
                    return tab.label;
        return {};
    }

    void BrowserViewState::follow_selection(ViewerModel& model) {
        const auto available = browser_tabs(model);
        if (available.empty())
            return;
        if (revision == static_cast<std::size_t>(-1) && model.selection().empty())
            for (const auto& tab : available)
                if (tab.label == active_tab)
                    model.select(tab.sections.front());
        // Keep externally configured searches, including searches restored with the model.
        if (observed_search != model.search())
            tabs[active_tab].search = model.search();
        const bool changed = revision != model.revision() || observed_selection != model.selection();
        if (changed) {
            const auto destination = browser_tab_for(model, model.selection());
            if (!destination.empty())
                active_tab = destination;
            else if (std::none_of(available.begin(), available.end(), [&](const auto& tab) {
                         return tab.label == active_tab;
                     }))
                active_tab = available.front().label;
            auto& current = tabs[active_tab];
            if (!destination.empty()) {
                current.selection = model.selection();
                if (!model.matches_search(current.selection, current.search))
                    current.search.clear();
            }
        }
        model.set_search(tabs[active_tab].search);
        observed_selection = model.selection();
        observed_search = model.search();
        revision = model.revision();
    }

    void BrowserViewState::activate(ViewerModel& model, const std::string& label) {
        const auto available = browser_tabs(model);
        const auto tab =
            std::find_if(available.begin(), available.end(), [&](const auto& item) { return item.label == label; });
        if (tab == available.end() || label == active_tab)
            return;
        tabs[active_tab].search = model.search();
        active_tab = label;
        auto& current = tabs[label];
        if (!current.selection.empty() && browser_tab_for(model, current.selection) == label)
            model.select(current.selection);
        else
            model.select(tab->sections.front());
        model.set_search(current.search);
        observed_search = model.search();
        observed_selection = model.selection();
        current.selection = model.selection();
        revision = model.revision();
    }
} // namespace snt::view
