#ifndef SNT_VIEW_VALUE_EDIT_VIEW_H
#define SNT_VIEW_VALUE_EDIT_VIEW_H

#include "value_edit_state.h"

namespace snt::view {
    class NotificationCenter;
    struct SourceNavigationState;

    /** Draw the selected parameter's action; request the modal without changing source. */
    void draw_value_edit_action(ViewerModel& model, ValueEditState& state, bool source_dirty, bool setup_dirty);
    /** Draw the modal after the inspector has finished using model references. */
    void draw_value_edit_dialog(
        ViewerModel& model, ValueEditState& state, SourceNavigationState& navigation, NotificationCenter& notifications
    );
} // namespace snt::view
#endif
