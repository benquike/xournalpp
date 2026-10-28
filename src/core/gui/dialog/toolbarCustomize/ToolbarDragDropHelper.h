/*
 * Xournal++
 *
 * Toolbar drag and drop helpers
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gdk/gdk.h>  // for GdkAtom, GdkDragContext, _GdkAtom
#include <gtk/gtk.h>  // for GtkWidget, GtkTargetEntry

namespace ToolbarDragDropHelper {
void dragDestAddToolbar(GtkWidget* target);
void dragSourceAddToolbar(GtkWidget* widget);

#if GTK_MAJOR_VERSION == 3
auto gdk_context_set_icon_from_image(GdkDragContext* ctx, GtkWidget* image) -> bool;

extern const GdkAtom atomToolItem;
extern const GtkTargetEntry dropTargetEntry;
#endif
};  // namespace ToolbarDragDropHelper
