#include "Menubar.h"

#include "control/Control.h"
#include "gui/GladeSearchpath.h"
#include "gui/MainWindow.h"
#include "util/Assert.h"
#include "util/XojMsgBox.h"
#include "util/i18n.h"
#include "util/raii/GVariantSPtr.h"

#include "PageTypeSubmenu.h"
#include "PluginsSubmenu.h"
#include "RecentDocumentsSubmenu.h"
#include "ToolbarSelectionSubmenu.h"
#include "config-features.h"  // for ENABLE_PLUGINS

constexpr auto MENU_XML_FILE = "mainmenubar.xml";
constexpr auto MENU_ID = "menubar";
constexpr auto UNDO_REDO_SECTION_ID = "sectionUndoRedo";

#if GTK_MAJOR_VERSION == 4
constexpr auto HELP_SECTION_ID = "sectionHelp";

// Invariant: Checks if a menu item at index matches targetAction and replaces its label in place.
// Why: Separates single-item inspection/replacement from loop iteration to keep guard clauses flat.
// Example: tryUpdateActionLabelAt(section, 1, "win.demo", "Run Gtk4 demo") -> true
static auto tryUpdateActionLabelAt(GMenu* section, int index, const char* targetAction, const char* newLabel) -> bool {
    xoj::util::GVariantSPtr act(
            g_menu_model_get_item_attribute_value(G_MENU_MODEL(section), index, "action", G_VARIANT_TYPE_STRING),
            xoj::util::adopt);
    const bool isTarget = act && std::string_view(g_variant_get_string(act.get(), nullptr)) == targetAction;
    // Invariant: Returns early if the item at index does not bind to targetAction.
    // Why: Skips non-matching menu items without altering their properties.
    // Example: Passing index 0 ("win.help") when seeking "win.demo" returns false.
    if (!isTarget) {
        return false;
    }

    xoj::util::GObjectSPtr<GMenuItem> item(g_menu_item_new_from_model(G_MENU_MODEL(section), index),
                                           xoj::util::adopt);
    g_menu_item_set_label(item.get(), newLabel);
    g_menu_remove(section, index);
    g_menu_insert_item(section, index, item.get());
    return true;
}

// Invariant: Iterates through section items to update the label of targetAction.
// Why: When compiled with GTK4, updates "Run Gtk3 demo" to "Run Gtk4 demo" to match the active toolkit.
// Example: updateActionLabel(helpSection, "win.demo", _("Run Gtk4 demo"))
static void updateActionLabel(GMenu* section, const char* targetAction, const char* newLabel) {
    // Invariant: Guards against a null menu section.
    // Why: Avoids null dereference if the section is not found in the builder.
    // Example: Passing nullptr returns immediately without error.
    if (!section) {
        return;
    }
    const int count = g_menu_model_get_n_items(G_MENU_MODEL(section));
    bool found = false;
    for (int i = 0; i < count && !found; ++i) {
        found = tryUpdateActionLabelAt(section, i, targetAction, newLabel);
    }
}
#endif

Menubar::Menubar() = default;
Menubar::~Menubar() noexcept = default;

/// @brief Recursively removes all items with attribute "class" with value classname
static void removeItemsWithClass(GMenu* menu, const char* classname) {
    int N = g_menu_model_get_n_items(G_MENU_MODEL(menu));
    for (int n = 0; n < N; ++n) {
        xoj::util::GVariantSPtr c(
                g_menu_model_get_item_attribute_value(G_MENU_MODEL(menu), n, "class", G_VARIANT_TYPE_STRING),
                xoj::util::adopt);
        if (c && std::string_view(g_variant_get_string(c.get(), nullptr)) == classname) {
            g_menu_remove(menu, n--);
            N--;
        } else {
            xoj::util::GObjectSPtr<GMenuLinkIter> it(g_menu_model_iterate_item_links(G_MENU_MODEL(menu), n),
                                                     xoj::util::adopt);
            while (g_menu_link_iter_next(it.get())) {
                xoj::util::GObjectSPtr<GMenuModel> sub(g_menu_link_iter_get_value(it.get()), xoj::util::adopt);
                if (sub && G_IS_MENU(sub.get())) {
                    removeItemsWithClass(G_MENU(sub.get()), classname);
                }
            }
        }
    }
}

void Menubar::populate(const GladeSearchpath* gladeSearchPath, MainWindow* win) {
    builder.reset(gtk_builder_new(), xoj::util::adopt);

    auto filepath = gladeSearchPath->findFile("", MENU_XML_FILE);
    GError* error = nullptr;

    if (auto u8fp = filepath.u8string(); !gtk_builder_add_from_file(builder.get(), char_cast(u8fp.c_str()), &error)) {
        std::string msg = FS(_F("Error loading menubar XML file (try to load \"{1}\")") % u8fp);

        if (error != nullptr) {
            msg += "\n";
            msg += error->message;
            g_error_free(error);
        }
        XojMsgBox::showErrorToUser(nullptr, msg);
        return;
    }

    menu = G_MENU_MODEL(gtk_builder_get_object(builder.get(), MENU_ID));

    Control* ctrl = win->getControl();

    recentDocumentsSubmenu = std::make_unique<RecentDocumentsSubmenu>(ctrl, GTK_APPLICATION_WINDOW(win->getWindow()));
    toolbarSelectionSubmenu =
            std::make_unique<ToolbarSelectionSubmenu>(win, ctrl->getSettings(), win->getToolMenuHandler());
    pageTypeSubmenu = std::make_unique<PageTypeSubmenu>(ctrl->getPageTypes(), ctrl->getPageBackgroundChangeController(),
                                                        ctrl->getSettings(), GTK_APPLICATION_WINDOW(win->getWindow()));
#ifdef ENABLE_PLUGINS
    pluginsSubmenu =
            std::make_unique<PluginsSubmenu>(ctrl->getPluginController(), GTK_APPLICATION_WINDOW(win->getWindow()));
#endif

    forEachSubmenu([&](auto& subm) { subm.addToMenubar(*this); });

    if (!ctrl->getAudioController()) {
        removeItemsWithClass(G_MENU(menu), "audio");
    }

    undoRedoSection = G_MENU(gtk_builder_get_object(builder.get(), UNDO_REDO_SECTION_ID));

#if GTK_MAJOR_VERSION == 4
    GObject* helpSection = gtk_builder_get_object(builder.get(), HELP_SECTION_ID);
    if (!helpSection) {
        helpSection = gtk_builder_get_object(builder.get(), "menu3");
    }
    // Invariant: Updates the demo action label in the Help section to match GTK4.
    // Why: The menubar XML defines "Run Gtk3 demo" by default; on GTK4 builds it must display "Run Gtk4 demo".
    // Example: updateActionLabel(sectionHelp, "win.demo", _("Run Gtk4 demo"))
    if (G_IS_MENU(helpSection)) {
        updateActionLabel(G_MENU(helpSection), "win.demo", _("Run Gtk4 demo"));
    }
#endif
}

void Menubar::setUndoDescription(const std::string& description) {
    xoj_assert(undoRedoSection);
    g_menu_remove(undoRedoSection, 0);
    g_menu_prepend(undoRedoSection, description.c_str(), "win.undo");
}

void Menubar::setRedoDescription(const std::string& description) {
    xoj_assert(undoRedoSection);
    g_menu_remove(undoRedoSection, 1);
    g_menu_append(undoRedoSection, description.c_str(), "win.redo");
}

void Menubar::setDisabled(bool disabled) {
    forEachSubmenu([&](auto& subm) { subm.setDisabled(disabled); });
}
