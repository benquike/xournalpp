#include "util/gtk4_helper.h"

#if GTK_MAJOR_VERSION == 3

#include <gtk/gtk.h>

#include "util/Assert.h"
#include "util/raii/CStringWrapper.h"

namespace {
void set_child(GtkContainer* c, GtkWidget* child) {
    gtk_container_foreach(
            c, +[](GtkWidget* child, gpointer c) { gtk_container_remove(GTK_CONTAINER(c), child); }, c);
    if (child) {
        gtk_container_add(c, child);
    }
}
};  // namespace

/**** GtkBox ****/

void gtk_box_append(GtkBox* box, GtkWidget* child) {
    constexpr auto default_expand = false;
    gtk_box_pack_start(GTK_BOX(box), child, default_expand, true, 0);
}

void gtk_box_prepend(GtkBox* box, GtkWidget* child) {
    gtk_box_append(box, child);
    gtk_box_reorder_child(box, child, 0);
}

void gtk_box_remove(GtkBox* box, GtkWidget* child) { gtk_container_remove(GTK_CONTAINER(box), child); }

/**** GtkWindow ****/

void gtk_window_destroy(GtkWindow* win) { gtk_widget_destroy(GTK_WIDGET(win)); }
void gtk_window_set_child(GtkWindow* win, GtkWidget* child) { set_child(GTK_CONTAINER(win), child); }

/**** GtkWidget ****/

void gtk_widget_add_css_class(GtkWidget* widget, const char* css_class) {
    gtk_style_context_add_class(gtk_widget_get_style_context(widget), css_class);
}

void gtk_widget_remove_css_class(GtkWidget* widget, const char* css_class) {
    gtk_style_context_remove_class(gtk_widget_get_style_context(widget), css_class);
}

int gtk_widget_get_width(GtkWidget* widget) {
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    if (allocation.width <= 1 && allocation.height <= 1) {
        return 0;
    } else {
        return allocation.width;
    }
}

GtkClipboard* gtk_widget_get_clipboard(GtkWidget* widget) {
    return gtk_widget_get_clipboard(widget, GDK_SELECTION_CLIPBOARD);
}

/*** GtkDrawingArea ****/

void gtk_drawing_area_set_draw_func(GtkDrawingArea* area, GtkDrawingAreaDrawFunc draw_func, gpointer user_data,
                                    GDestroyNotify destroy) {
    xoj_assert(draw_func != nullptr);
    struct Data {
        gpointer data;
        GtkDrawingAreaDrawFunc draw_func;
        GDestroyNotify destroy;
    };
    Data* data = new Data{user_data, draw_func, destroy};
    g_signal_connect_data(area, "draw", G_CALLBACK(+[](GtkDrawingArea* self, cairo_t* cr, Data* d) {
                              GtkAllocation alloc;
                              gtk_widget_get_allocation(GTK_WIDGET(self), &alloc);
                              d->draw_func(self, cr, alloc.width, alloc.height, d->data);
                          }),
                          data, GClosureNotify(+[](gpointer d, GClosure*) {
                              auto* data = static_cast<Data*>(d);
                              if (data && data->destroy) {
                                  data->destroy(data->data);
                              }
                              delete data;
                          }),
                          GConnectFlags(0U));  // 0 = G_CONNECT_DEFAULT only introduced in GObject 2.74
}

/**** GtkScale ****/

void gtk_scale_set_format_value_func(GtkScale* scale, GtkScaleFormatValueFunc func, gpointer user_data,
                                     GDestroyNotify destroy_notify) {
    xoj_assert(func != nullptr);
    struct Data {
        gpointer data;
        GtkScaleFormatValueFunc func;
        GDestroyNotify destroy;
    };
    Data* data = new Data{user_data, func, destroy_notify};
    g_signal_connect_data(scale, "format-value", G_CALLBACK(+[](GtkScale* self, gdouble value, gpointer user_data) {
                              auto* data = static_cast<Data*>(user_data);
                              return data->func(self, value, data->data);
                          }),
                          data, GClosureNotify(+[](gpointer d, GClosure*) {
                              auto* data = static_cast<Data*>(d);
                              if (data && data->destroy) {
                                  data->destroy(data->data);
                              }
                              delete data;
                          }),
                          GConnectFlags(0U));  // 0 = G_CONNECT_DEFAULT only introduced in GObject 2.74
}

/**** GtkScrolledWindow ****/

GtkWidget* gtk_scrolled_window_new() { return gtk_scrolled_window_new(nullptr, nullptr); }
void gtk_scrolled_window_set_child(GtkScrolledWindow* win, GtkWidget* child) { set_child(GTK_CONTAINER(win), child); }
GtkWidget* gtk_scrolled_window_get_child(GtkScrolledWindow* win) { return gtk_bin_get_child(GTK_BIN(win)); }

/**** GtkCheckButton ****/

void gtk_check_button_set_child(GtkCheckButton* button, GtkWidget* child) { set_child(GTK_CONTAINER(button), child); }

void gtk_check_button_set_label(GtkCheckButton* button, const char* label) {
    gtk_check_button_set_child(GTK_CHECK_BUTTON(button), gtk_label_new(label));
}

bool gtk_check_button_get_active(GtkCheckButton* bt) { return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bt)); }

void gtk_check_button_set_active(GtkCheckButton* bt, bool state) {
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bt), state);
}

/**** GtkMenuButton ****/

void gtk_menu_button_set_label(GtkMenuButton* button, const char* label) {
    set_child(GTK_CONTAINER(button), gtk_label_new(label));
}

void gtk_menu_button_set_child(GtkMenuButton* button, GtkWidget* child) {
    set_child(GTK_CONTAINER(button), child);
}

/**** GtkButton ****/

void gtk_button_set_child(GtkButton* button, GtkWidget* child) { set_child(GTK_CONTAINER(button), child); }
GtkWidget* gtk_button_get_child(GtkButton* button) { return gtk_bin_get_child(GTK_BIN(button)); }

void gtk_button_set_icon_name(GtkButton* button, const char* iconName) {
    // Is GTK_ICON_SIZE_LARGE_TOOLBAR i the right size??
    gtk_button_set_image(button, gtk_image_new_from_icon_name(iconName, GTK_ICON_SIZE_LARGE_TOOLBAR));
}

GtkWidget* gtk_button_new_from_icon_name(const char* iconName) {
    return gtk_button_new_from_icon_name(iconName, GTK_ICON_SIZE_LARGE_TOOLBAR);
}


/**** GtkPopover ****/

GtkWidget* gtk_popover_new() { return gtk_popover_new(nullptr); }
void gtk_popover_set_child(GtkPopover* popover, GtkWidget* child) { set_child(GTK_CONTAINER(popover), child); }
GtkWidget* gtk_popover_menu_new_from_model(GMenuModel* model) { return gtk_popover_new_from_model(nullptr, model); }
void gtk_popover_set_autohide(GtkPopover* popover, gboolean autohide) { gtk_popover_set_modal(popover, autohide); }

/**** GtkLabel ****/
void gtk_label_set_wrap(GtkLabel* label, gboolean wrap) { gtk_label_set_line_wrap(label, wrap); }
void gtk_label_set_wrap_mode(GtkLabel* label, PangoWrapMode wrap_mode) {
    gtk_label_set_line_wrap_mode(label, wrap_mode);
}

/**** GtkIMContext ****/
void gtk_im_context_set_client_widget(GtkIMContext* context, GtkWidget* widget) {
    gtk_im_context_set_client_window(context, widget ? gtk_widget_get_parent_window(widget) : nullptr);
}
gboolean gtk_im_context_filter_keypress(GtkIMContext* context, GdkEvent* event) {
    return gtk_im_context_filter_keypress(context, (GdkEventKey*)event);
}


/**** GtkFileChooserDialog ****/
gboolean gtk_file_chooser_add_shortcut_folder(GtkFileChooser* chooser, GFile* file, GError** error) {
    auto uri = xoj::util::OwnedCString::assumeOwnership(g_file_get_uri(file));
    return gtk_file_chooser_add_shortcut_folder(chooser, uri.get(), error);
}
gboolean gtk_file_chooser_set_current_folder(GtkFileChooser* chooser, GFile* file, GError** error) {
    return gtk_file_chooser_set_current_folder_file(chooser, file, error);
}

/**** GtkFixed ****/
void gtk_fixed_remove(GtkFixed* fixed, GtkWidget* child) { gtk_container_remove(GTK_CONTAINER(fixed), child); }

/**** GtkListBox ****/
void gtk_list_box_append(GtkListBox* box, GtkWidget* widget) { gtk_container_add(GTK_CONTAINER(box), widget); }
void gtk_list_box_row_set_child(GtkListBoxRow* row, GtkWidget* w) { set_child(GTK_CONTAINER(row), w); }
GtkWidget* gtk_list_box_row_get_child(GtkListBoxRow* row) { return gtk_bin_get_child(GTK_BIN(row)); }

/**** GtkEventController ****/
GdkEvent* gtk_event_controller_get_current_event(GtkEventController*) { return gtk_get_current_event(); }

/**** GtkEditable ****/
const char* gtk_editable_get_text(GtkEditable* e) {
    xoj_assert(GTK_IS_ENTRY(e));
    return gtk_entry_get_text(GTK_ENTRY(e));
}
void gtk_editable_set_text(GtkEditable* e, const char* text) {
    xoj_assert(GTK_IS_ENTRY(e));
    return gtk_entry_set_text(GTK_ENTRY(e), text);
}

/**** GtkImage ****/
GtkWidget* gtk_image_new_from_icon_name(const char* name) {
    return gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_LARGE_TOOLBAR);
}

/**** GtkOverlay ***/
void gtk_overlay_remove_overlay(GtkOverlay* overlay, GtkWidget* widget) {
    gtk_container_remove(GTK_CONTAINER(overlay), widget);
}

/**** GtkPaned ****/
GtkWidget* gtk_paned_get_start_child(GtkPaned* paned) { return gtk_paned_get_child1(paned); }
GtkWidget* gtk_paned_get_end_child(GtkPaned* paned) { return gtk_paned_get_child2(paned); }

#else

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <libxml/parser.h>
#include <libxml/tree.h>

namespace {

const std::unordered_map<std::string_view, const char*>& getClassMap() {
    static const std::unordered_map<std::string_view, const char*> map = {
            {"GtkToolbar", "GtkBox"},
            {"GtkToolItem", "GtkBox"},
            {"GtkSeparatorToolItem", "GtkSeparator"},
            {"GtkEventBox", "GtkBox"},
            {"GtkAlignment", "GtkBox"},
            {"GtkFileChooserButton", "GtkButton"},
            {"GtkRadioButton", "GtkCheckButton"},
            {"GtkButtonBox", "GtkBox"},
            {"GtkHButtonBox", "GtkBox"},
            {"GtkVButtonBox", "GtkBox"},
    };
    return map;
}

const std::unordered_set<std::string_view>& getRemovedProps() {
    static const std::unordered_set<std::string_view> props = {
            "skip-taskbar-hint",
            "skip-pager-hint",
            "type-hint",
            "gravity",
            "window-position",
            "urgency-hint",
            "startup-id",
            "icon",
            "has-resize-grip",
            "border-width",
            "shadow-type",
            "relief",
            "can-default",
            "has-default",
            "has-focus",
            "is-focus",
            "receives-default",
            "always-show-image",
            "image",
            "image-position",
            "use-stock",
            "stock",
            "pixbuf",
            "xpad",
            "ypad",
            "caps-lock-warning",
            "invisible-char",
            "invisible-char-set",
            "primary-icon-activatable",
            "secondary-icon-activatable",
            "primary-icon-sensitive",
            "secondary-icon-sensitive",
            "primary-icon-name",
            "draw-indicator",
            "no-show-all",
            "show-style",
            "input-purpose",
            "top-padding",
            "bottom-padding",
            "left-padding",
            "right-padding",
            "xscale",
            "yscale",
            "xalign",
            "yalign",
            "toolbar-style",
            "show-arrow",
            "icon-size",
            "homogeneous",
            "layout-style",
            "double-buffered",
            "app-paintable",
            "events",
            "extension-events",
            "composite-child",
    };
    return props;
}

std::string getAttr(xmlNodePtr node, const char* attrName) {
    xmlChar* val = xmlGetProp(node, reinterpret_cast<const xmlChar*>(attrName));
    if (!val) {
        return {};
    }
    std::string res(reinterpret_cast<const char*>(val));
    xmlFree(val);
    return res;
}

std::string getContent(xmlNodePtr node) {
    xmlChar* val = xmlNodeGetContent(node);
    if (!val) {
        return {};
    }
    std::string res(reinterpret_cast<const char*>(val));
    xmlFree(val);
    return res;
}

bool isTrueVal(std::string_view val) {
    return val == "True" || val == "true" || val == "1" || val == "yes";
}

void transformNode(xmlNodePtr node, std::string_view parentClass = "", bool parentVertical = false) {
    std::string currentClass(parentClass);
    bool isVertical = parentVertical;

    if (node->type == XML_ELEMENT_NODE && std::strcmp(reinterpret_cast<const char*>(node->name), "object") == 0) {
        currentClass = getAttr(node, "class");
        bool isToolbar = (currentClass == "GtkToolbar");
        const auto& classMap = getClassMap();
        if (auto it = classMap.find(currentClass); it != classMap.end()) {
            xmlSetProp(node, reinterpret_cast<const xmlChar*>("class"), reinterpret_cast<const xmlChar*>(it->second));
            if (currentClass == "GtkVButtonBox") {
                xmlNewTextChild(node, nullptr, reinterpret_cast<const xmlChar*>("property"),
                                reinterpret_cast<const xmlChar*>("vertical"));
                xmlSetProp(node->last, reinterpret_cast<const xmlChar*>("name"),
                           reinterpret_cast<const xmlChar*>("orientation"));
            }
        }
        if (isToolbar) {
            xmlNodePtr styleNode = nullptr;
            for (xmlNodePtr c = node->children; c; c = c->next) {
                if (c->type == XML_ELEMENT_NODE && std::strcmp(reinterpret_cast<const char*>(c->name), "style") == 0) {
                    styleNode = c;
                    break;
                }
            }
            if (!styleNode) {
                styleNode = xmlNewChild(node, nullptr, reinterpret_cast<const xmlChar*>("style"), nullptr);
            }
            xmlNodePtr classNode = xmlNewChild(styleNode, nullptr, reinterpret_cast<const xmlChar*>("class"), nullptr);
            xmlSetProp(classNode, reinterpret_cast<const xmlChar*>("name"), reinterpret_cast<const xmlChar*>("toolbar"));
        }

        bool hasVisible = false;
        isVertical = false;
        for (xmlNodePtr child = node->children; child; child = child->next) {
            if (child->type == XML_ELEMENT_NODE &&
                std::strcmp(reinterpret_cast<const char*>(child->name), "property") == 0) {
                std::string propName = getAttr(child, "name");
                std::replace(propName.begin(), propName.end(), '_', '-');
                if (propName == "visible") {
                    hasVisible = true;
                }
                if (propName == "orientation" && getContent(child) == "vertical") {
                    isVertical = true;
                }
            }
        }

        static const std::unordered_set<std::string_view> nonWidgetClasses = {
                "GtkAdjustment", "GtkFileFilter", "GtkSizeGroup", "GtkTextBuffer", "GtkListStore",
                "GtkTreeStore", "GtkTreeSelection", "GtkCellRenderer", "GtkCellRendererText",
                "GtkCellRendererPixbuf", "GtkCellRendererToggle",
        };
        if (!hasVisible && currentClass.rfind("Gtk", 0) == 0 && !nonWidgetClasses.count(currentClass)) {
            xmlNodePtr vis = xmlNewTextChild(node, nullptr, reinterpret_cast<const xmlChar*>("property"),
                                             reinterpret_cast<const xmlChar*>("0"));
            xmlSetProp(vis, reinterpret_cast<const xmlChar*>("name"), reinterpret_cast<const xmlChar*>("visible"));
        }
    }

    std::vector<xmlNodePtr> toRemove;
    const auto& removedProps = getRemovedProps();

    for (xmlNodePtr child = node->children; child; child = child->next) {
        if (child->type != XML_ELEMENT_NODE) {
            continue;
        }
        const char* tagName = reinterpret_cast<const char*>(child->name);
        if (std::strcmp(tagName, "property") == 0) {
            std::string propName = getAttr(child, "name");
            std::replace(propName.begin(), propName.end(), '_', '-');
            xmlSetProp(child, reinterpret_cast<const xmlChar*>("name"),
                       reinterpret_cast<const xmlChar*>(propName.c_str()));

            if (removedProps.count(propName) > 0) {
                toRemove.push_back(child);
            } else if (currentClass == "GtkFileChooserButton" &&
                       (propName == "action" || propName == "filter" || propName == "title" ||
                        propName == "create-folders" || propName == "local-only")) {
                toRemove.push_back(child);
            } else if (currentClass == "GtkStatusbar" && (propName == "orientation" || propName == "spacing")) {
                toRemove.push_back(child);
            } else if (propName == "margin-left") {
                xmlSetProp(child, reinterpret_cast<const xmlChar*>("name"),
                           reinterpret_cast<const xmlChar*>("margin-start"));
            } else if (propName == "margin-right") {
                xmlSetProp(child, reinterpret_cast<const xmlChar*>("name"),
                           reinterpret_cast<const xmlChar*>("margin-end"));
            }
        } else if (std::strcmp(tagName, "accelerator") == 0 || std::strcmp(tagName, "placeholder") == 0) {
            toRemove.push_back(child);
        } else if (std::strcmp(tagName, "packing") == 0) {
            // Check if parent is <child> and has a sibling <object>
            xmlNodePtr siblingObj = nullptr;
            for (xmlNodePtr sib = node->children; sib; sib = sib->next) {
                if (sib->type == XML_ELEMENT_NODE &&
                    std::strcmp(reinterpret_cast<const char*>(sib->name), "object") == 0) {
                    siblingObj = sib;
                    break;
                }
            }
            if (siblingObj) {
                if (currentClass == "GtkGrid") {
                    xmlNodePtr layoutNode =
                            xmlNewChild(siblingObj, nullptr, reinterpret_cast<const xmlChar*>("layout"), nullptr);
                    for (xmlNodePtr p = child->children; p; p = p->next) {
                        if (p->type == XML_ELEMENT_NODE &&
                            std::strcmp(reinterpret_cast<const char*>(p->name), "property") == 0) {
                            std::string pname = getAttr(p, "name");
                            std::replace(pname.begin(), pname.end(), '_', '-');
                            std::string pval = getContent(p);
                            const char* newName = nullptr;
                            if (pname == "left-attach") {
                                newName = "column";
                            } else if (pname == "top-attach") {
                                newName = "row";
                            } else if (pname == "width") {
                                newName = "column-span";
                            } else if (pname == "height") {
                                newName = "row-span";
                            }
                            if (newName) {
                                xmlNodePtr lp = xmlNewTextChild(layoutNode, nullptr,
                                                                reinterpret_cast<const xmlChar*>("property"),
                                                                reinterpret_cast<const xmlChar*>(pval.c_str()));
                                xmlSetProp(lp, reinterpret_cast<const xmlChar*>("name"),
                                           reinterpret_cast<const xmlChar*>(newName));
                            }
                        }
                    }
                } else {
                    for (xmlNodePtr p = child->children; p; p = p->next) {
                        if (p->type == XML_ELEMENT_NODE &&
                            std::strcmp(reinterpret_cast<const char*>(p->name), "property") == 0) {
                            std::string pname = getAttr(p, "name");
                            std::replace(pname.begin(), pname.end(), '_', '-');
                            std::string pval = getContent(p);
                            if ((pname == "expand" || pname == "resize") && isTrueVal(pval)) {
                                if (currentClass == "GtkPaned") {
                                    xmlNodePtr hp = xmlNewTextChild(siblingObj, nullptr,
                                                                    reinterpret_cast<const xmlChar*>("property"),
                                                                    reinterpret_cast<const xmlChar*>("True"));
                                    xmlSetProp(hp, reinterpret_cast<const xmlChar*>("name"),
                                               reinterpret_cast<const xmlChar*>("hexpand"));
                                    xmlNodePtr vp = xmlNewTextChild(siblingObj, nullptr,
                                                                    reinterpret_cast<const xmlChar*>("property"),
                                                                    reinterpret_cast<const xmlChar*>("True"));
                                    xmlSetProp(vp, reinterpret_cast<const xmlChar*>("name"),
                                               reinterpret_cast<const xmlChar*>("vexpand"));
                                } else {
                                    std::string sibId = getAttr(siblingObj, "id");
                                    std::string sibClass = getAttr(siblingObj, "class");
                                    if (isVertical && (sibClass == "GtkToolbar" || sibId.find("Toolbar") != std::string::npos ||
                                                       sibId.rfind("tb", 0) == 0)) {
                                        // Do not set vexpand on toolbars inside vertical boxes
                                    } else {
                                        const char* expProp = isVertical ? "vexpand" : "hexpand";
                                        xmlNodePtr ep = xmlNewTextChild(siblingObj, nullptr,
                                                                        reinterpret_cast<const xmlChar*>("property"),
                                                                        reinterpret_cast<const xmlChar*>("True"));
                                        xmlSetProp(ep, reinterpret_cast<const xmlChar*>("name"),
                                                   reinterpret_cast<const xmlChar*>(expProp));
                                    }
                                }
                            }
                        }
                    }
                }
            }
            toRemove.push_back(child);
        } else {
            transformNode(child, currentClass, isVertical);
            // If <child> is now empty (e.g. only had <placeholder/>), remove it
            if (std::strcmp(tagName, "child") == 0) {
                bool hasElem = false;
                for (xmlNodePtr gc = child->children; gc; gc = gc->next) {
                    if (gc->type == XML_ELEMENT_NODE) {
                        hasElem = true;
                        break;
                    }
                }
                if (!hasElem) {
                    toRemove.push_back(child);
                }
            }
        }
    }

    for (xmlNodePtr rem: toRemove) {
        xmlUnlinkNode(rem);
        xmlFreeNode(rem);
    }
}

}  // namespace

bool xoj_gtk4_builder_add_from_file(GtkBuilder* builder, const char* filename, GError** error) {
    xmlDocPtr doc = xmlReadFile(filename, nullptr, XML_PARSE_NONET);
    if (!doc) {
        return gtk_builder_add_from_file(builder, filename, error);
    }
    xmlNodePtr root = xmlDocGetRootElement(doc);
    if (root) {
        transformNode(root);
    }
    xmlChar* xmlBuff = nullptr;
    int bufferSize = 0;
    xmlDocDumpMemoryEnc(doc, &xmlBuff, &bufferSize, "UTF-8");
    xmlFreeDoc(doc);

    if (!xmlBuff) {
        return gtk_builder_add_from_file(builder, filename, error);
    }
    gboolean ok = gtk_builder_add_from_string(builder, reinterpret_cast<const char*>(xmlBuff), bufferSize, error);
    xmlFree(xmlBuff);
    return ok;
}

GtkBuilder* xoj_gtk4_builder_new_from_file(const char* filename) {
    GtkBuilder* builder = gtk_builder_new();
    GError* error = nullptr;
    if (!xoj_gtk4_builder_add_from_file(builder, filename, &error)) {
        g_warning("xoj_gtk4_builder_new_from_file: failed to load '%s': %s", filename,
                  error ? error->message : "unknown error");
        if (error) {
            g_error_free(error);
        }
    }
    return builder;
}

#endif
