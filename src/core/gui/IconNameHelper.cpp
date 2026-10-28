#include "IconNameHelper.h"

#include <gtk/gtk.h>  // for gtk_icon_theme_get_default

#include "control/settings/Settings.h"  // for Settings

IconNameHelper::IconNameHelper(Settings* settings): settings(settings) {}

auto IconNameHelper::iconName(const char* icon) const -> std::string {
    std::string xoppName = std::string("xopp-") + icon;
#if GTK_MAJOR_VERSION == 3
    GtkIconTheme* theme = gtk_icon_theme_get_default();
#else
    GtkIconTheme* theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
#endif
    auto iconName = this->settings->areStockIconsUsed() && gtk_icon_theme_has_icon(theme, icon) ?
                            std::string(icon) :
                            xoppName;
    return iconName;
}
