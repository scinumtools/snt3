#ifndef SNT_VIEW_BROWSER_STATE_H
#define SNT_VIEW_BROWSER_STATE_H

#include "viewer_model.h"

#include <cstddef>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

namespace snt::view {
    struct BrowserTab {
        std::string label;
        std::vector<std::string> sections;
    };

    /** Existing model sections grouped for display; the model hierarchy and identities stay intact. */
    std::vector<BrowserTab> browser_tabs(const ViewerModel& model);
    /** Find the tab containing a model object, including named nodes and source-navigation targets. */
    std::string browser_tab_for(const ViewerModel& model, const std::string& path);

    struct TreeExpansionState {
        std::unordered_set<std::string> pending;
        bool open = true;
        bool suppress_selection_open = false;
        std::string selection_at_collapse;
    };

    struct BrowserTabState {
        std::string selection;
        std::string search;
        TreeExpansionState expansion;
    };

    /** Per-window tab state. Cross-panel links follow the model's selection. */
    struct BrowserViewState {
        std::string active_tab = "Parameters";
        std::map<std::string, BrowserTabState> tabs;
        std::string observed_selection;
        std::string observed_search;
        std::size_t revision = static_cast<std::size_t>(-1);

        void follow_selection(ViewerModel& model);
        void activate(ViewerModel& model, const std::string& tab);
    };
} // namespace snt::view
#endif
