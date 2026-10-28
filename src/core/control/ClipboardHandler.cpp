#include "ClipboardHandler.h"

#include <set>      // for multiset, operator!=
#include <utility>  // for move
#include <vector>   // for vector

#include <cairo-svg.h>      // for cairo_svg_surface_c...
#include <cairo.h>          // for cairo_create, cairo...
#if GTK_MAJOR_VERSION == 3
#include <gdk/gdkpixbuf.h>  // for gdk_pixbuf_get_from_surface
#endif
#include <glib-object.h>    // for g_object_unref, g_s...

#include "control/tools/EditSelection.h"          // for EditSelection
#include "model/Element.h"                        // for Element, ELEMENT_TEXT
#include "model/Text.h"                           // for Text
#include "util/Util.h"                            // for DPI_NORMALIZATION_F...
#include "util/gtk4_helper.h"                     // for gtk_widget_get_clipboard
#include "util/safe_casts.h"                      // for as_unsigned
#include "util/serializing/BinObjectEncoding.h"   // for BinObjectEncoding
#include "util/serializing/ObjectInputStream.h"   // for ObjectInputStream
#include "util/serializing/ObjectOutputStream.h"  // for ObjectOutputStream
#include "view/ElementContainerView.h"            // for ElementContainerView
#include "view/View.h"                            // for Context

#include "config.h"  // for PROJECT_STRING

using std::string;

ClipboardListener::~ClipboardListener() = default;

ClipboardHandler::ClipboardHandler(ClipboardListener* listener, GtkWidget* widget) {
    this->listener = listener;
    this->clipboard = gtk_widget_get_clipboard(widget);

#if GTK_MAJOR_VERSION == 3
    this->handlerId = g_signal_connect(this->clipboard, "owner-change", G_CALLBACK(&ownerChangedCallback), this);

    this->listener->clipboardCutCopyEnabled(false);

    gtk_clipboard_request_contents(clipboard, gdk_atom_intern_static_string("TARGETS"),
                                   reinterpret_cast<GtkClipboardReceivedFunc>(receivedClipboardContents), this);
#else
    auto updateFormats = [](GdkClipboard* clip, gpointer data) {
        auto* self = static_cast<ClipboardHandler*>(data);
        GdkContentFormats* formats = gdk_clipboard_get_formats(clip);
        self->containsText = formats && gdk_content_formats_contain_gtype(formats, G_TYPE_STRING);
        self->containsXournal = formats && gdk_content_formats_contain_mime_type(formats, "application/xournal");
        self->containsImage =
                formats && (gdk_content_formats_contain_gtype(formats, GDK_TYPE_TEXTURE) ||
                            gdk_content_formats_contain_gtype(formats, GDK_TYPE_PIXBUF));
        self->listener->clipboardPasteEnabled(self->containsText || self->containsXournal || self->containsImage);
    };
    this->handlerId = g_signal_connect(this->clipboard, "changed", G_CALLBACK(+updateFormats), this);
    this->listener->clipboardCutCopyEnabled(false);
    updateFormats(this->clipboard, this);
#endif
}

ClipboardHandler::~ClipboardHandler() { g_signal_handler_disconnect(this->clipboard, this->handlerId); }

#if GTK_MAJOR_VERSION == 3
static GdkAtom atomXournal = gdk_atom_intern_static_string("application/xournal");
#endif

auto ClipboardHandler::paste() -> bool {
#if GTK_MAJOR_VERSION == 3
    /* The content flags below may be outdated: the owner-change signal is not emitted at all on MacOS and under X11
     * with no XFIXES extension, and is unreliable on Windows as well. So request the target list again and dispatch
     * the paste from receivedClipboardContents, once the fresh flags are available.
     * See https://docs.gtk.org/gdk3/struct.EventOwnerChange.html and
     * https://gitlab.gnome.org/GNOME/gtk/-/issues/1757 */
    this->pastePending = true;
    gtk_clipboard_request_contents(clipboard, gdk_atom_intern_static_string("TARGETS"),
                                   reinterpret_cast<GtkClipboardReceivedFunc>(receivedClipboardContents), this);
    return true;
#else
    if (this->containsXournal) {
        const char* mimeTypes[] = {"application/xournal", nullptr};
        gdk_clipboard_read_async(
                this->clipboard, mimeTypes, G_PRIORITY_DEFAULT, nullptr,
                +[](GObject* src, GAsyncResult* res, gpointer data) {
                    auto* self = static_cast<ClipboardHandler*>(data);
                    GInputStream* stream =
                            gdk_clipboard_read_finish(GDK_CLIPBOARD(src), res, nullptr, nullptr);
                    if (!stream) {
                        return;
                    }
                    GBytes* bytes = g_input_stream_read_bytes(stream, 64 * 1024 * 1024, nullptr, nullptr);
                    g_object_unref(stream);
                    if (!bytes) {
                        return;
                    }
                    gsize len = 0;
                    const auto* raw = static_cast<const char*>(g_bytes_get_data(bytes, &len));
                    ObjectInputStream in;
                    if (raw && in.read(raw, len)) {
                        self->listener->clipboardPasteXournal(in);
                    }
                    g_bytes_unref(bytes);
                },
                this);
    } else if (this->containsText) {
        gdk_clipboard_read_text_async(
                this->clipboard, nullptr,
                +[](GObject* src, GAsyncResult* res, gpointer data) {
                    auto* self = static_cast<ClipboardHandler*>(data);
                    char* text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(src), res, nullptr);
                    if (text) {
                        self->listener->clipboardPasteText(text);
                        g_free(text);
                    }
                },
                this);
    } else if (this->containsImage) {
        gdk_clipboard_read_texture_async(
                this->clipboard, nullptr,
                +[](GObject* src, GAsyncResult* res, gpointer data) {
                    auto* self = static_cast<ClipboardHandler*>(data);
                    GdkTexture* texture = gdk_clipboard_read_texture_finish(GDK_CLIPBOARD(src), res, nullptr);
                    if (texture) {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
                        GdkPixbuf* pixbuf = gdk_pixbuf_get_from_texture(texture);
#pragma GCC diagnostic pop
                        g_object_unref(texture);
                        if (pixbuf) {
                            self->listener->clipboardPasteImage(pixbuf);
                            g_object_unref(pixbuf);
                        }
                    }
                },
                this);
    }
    return true;
#endif
}

auto ClipboardHandler::cut() -> bool {
    bool result = this->copy();
    this->listener->deleteSelection();

    return result;
}

auto ElementCompareFunc(const Element* a, const Element* b) -> bool {
    const auto& pa = a->getOrigin();
    const auto& pb = b->getOrigin();
    return pa.y < pb.y || (pa.y == pb.y && pa.x < pb.x);
}

#if GTK_MAJOR_VERSION == 3
static GdkAtom atomSvg1 = gdk_atom_intern_static_string("image/svg");
static GdkAtom atomSvg2 = gdk_atom_intern_static_string("image/svg+xml");

// The contents of the clipboard
class ClipboardContents {
public:
    ClipboardContents(string text, GdkPixbuf* image, string svg, GString* str) {
        this->text = std::move(text);
        this->image = image;
        this->svg = std::move(svg);
        this->str = str;
    }

    ~ClipboardContents() {
        g_object_unref(this->image);
        g_string_free(this->str, true);
    }


    static void getFunction(GtkClipboard* clipboard, GtkSelectionData* selection, guint info,
                            ClipboardContents* contents) {
        GdkAtom target = gtk_selection_data_get_target(selection);

        if (target == gdk_atom_intern_static_string("UTF8_STRING")) {
            gtk_selection_data_set_text(selection, contents->text.c_str(), -1);
        } else if (target == gdk_atom_intern_static_string("image/png") ||
                   target == gdk_atom_intern_static_string("image/jpeg") ||
                   target == gdk_atom_intern_static_string("image/gif")) {
            gtk_selection_data_set_pixbuf(selection, contents->image);
        } else if (atomSvg1 == target || atomSvg2 == target) {
            gtk_selection_data_set(selection, target, 8, reinterpret_cast<guchar const*>(contents->svg.c_str()),
                                   static_cast<gint>(contents->svg.length()));
        } else if (atomXournal == target) {
            gtk_selection_data_set(selection, target, 8, reinterpret_cast<guchar*>(contents->str->str),
                                   static_cast<gint>(contents->str->len));
        }
    }

    static void clearFunction(GtkClipboard* clipboard, ClipboardContents* contents) { delete contents; }

private:
    string text;
    GdkPixbuf* image;
    string svg;
    GString* str;
};
#endif

static auto svgWriteFunction(GString* string, const unsigned char* data, unsigned int length) -> cairo_status_t {
    g_string_append_len(string, reinterpret_cast<const gchar*>(data), length);
    return CAIRO_STATUS_SUCCESS;
}

auto ClipboardHandler::copy() -> bool {
    if (!this->selection) {
        return false;
    }

    /////////////////////////////////////////////////////////////////
    // prepare xournal contents
    /////////////////////////////////////////////////////////////////

    ObjectOutputStream out(new BinObjectEncoding());

    out.writeString(PROJECT_STRING);

    this->selection->serialize(out);

    /////////////////////////////////////////////////////////////////
    // prepare text contents
    /////////////////////////////////////////////////////////////////

    std::multiset<const Text*, decltype(&ElementCompareFunc)> textElements(ElementCompareFunc);

    for (const Element* e: this->selection->getElementsView()) {
        if (e->getType() == ELEMENT_TEXT) {
            textElements.insert(dynamic_cast<const Text*>(e));
        }
    }

    string text{};
    for (const Text* t: textElements) {
        if (!text.empty()) {
            text += "\n";
        }
        text += t->getText();
    }

    /////////////////////////////////////////////////////////////////
    // prepare image contents: PNG
    /////////////////////////////////////////////////////////////////

    double dpiFactor = 1.0 / Util::DPI_NORMALIZATION_FACTOR * 300.0;

    int width = static_cast<int>(selection->getWidth() * dpiFactor);
    int height = static_cast<int>(selection->getHeight() * dpiFactor);
    cairo_surface_t* surfacePng = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* crPng = cairo_create(surfacePng);
    cairo_scale(crPng, dpiFactor, dpiFactor);

    cairo_translate(crPng, -selection->getOriginalXOnView(), -selection->getOriginalYOnView());

    xoj::view::ElementContainerView view(this->selection);
    view.draw(xoj::view::Context::createDefault(crPng));

    cairo_destroy(crPng);

#if GTK_MAJOR_VERSION == 3
    GdkPixbuf* image = gdk_pixbuf_get_from_surface(surfacePng, 0, 0, width, height);
#endif

    cairo_surface_destroy(surfacePng);

    /////////////////////////////////////////////////////////////////
    // prepare image contents: SVG
    /////////////////////////////////////////////////////////////////

    GString* svgString = g_string_sized_new(1048576);  // 1MB

    cairo_surface_t* surfaceSVG =
            cairo_svg_surface_create_for_stream(reinterpret_cast<cairo_write_func_t>(svgWriteFunction), svgString,
                                                selection->getWidth(), selection->getHeight());
    cairo_t* crSVG = cairo_create(surfaceSVG);

    cairo_translate(crSVG, -selection->getOriginalXOnView(), -selection->getOriginalYOnView());
    view.draw(xoj::view::Context::createDefault(crSVG));

    cairo_surface_destroy(surfaceSVG);
    cairo_destroy(crSVG);

    /////////////////////////////////////////////////////////////////
    // copy to clipboard
    /////////////////////////////////////////////////////////////////

#if GTK_MAJOR_VERSION == 3
    GtkTargetList* list = gtk_target_list_new(nullptr, 0);
    GtkTargetEntry* targets = nullptr;
    int n_targets = 0;

    // if we have text elements...
    if (!text.empty()) {
        gtk_target_list_add_text_targets(list, 0);
    }
    // we always copy an image to clipboard
    gtk_target_list_add_image_targets(list, 0, true);
    gtk_target_list_add(list, atomSvg1, 0, 0);
    gtk_target_list_add(list, atomSvg2, 0, 0);
    gtk_target_list_add(list, atomXournal, 0, 0);

    targets = gtk_target_table_new_from_list(list, &n_targets);

    auto* contents = new ClipboardContents(text, image, svgString->str, out.stealData());

    gtk_clipboard_set_with_data(this->clipboard, targets, static_cast<guint>(n_targets),
                                reinterpret_cast<GtkClipboardGetFunc>(ClipboardContents::getFunction),
                                reinterpret_cast<GtkClipboardClearFunc>(ClipboardContents::clearFunction), contents);
    gtk_clipboard_set_can_store(this->clipboard, nullptr, 0);

    gtk_target_table_free(targets, n_targets);
    gtk_target_list_unref(list);

    g_string_free(svgString, true);
#else
    GString* xojData = out.stealData();
    GBytes* xojBytes = g_bytes_new_take(xojData->str, xojData->len);
    g_string_free(xojData, false);

    GBytes* svgBytes = g_bytes_new_take(svgString->str, svgString->len);
    g_string_free(svgString, false);

    std::vector<GdkContentProvider*> providers;
    providers.push_back(gdk_content_provider_new_for_bytes("application/xournal", xojBytes));
    providers.push_back(gdk_content_provider_new_for_bytes("image/svg+xml", svgBytes));
    if (!text.empty()) {
        providers.push_back(gdk_content_provider_new_typed(G_TYPE_STRING, text.c_str()));
    }
    g_bytes_unref(xojBytes);
    g_bytes_unref(svgBytes);

    GdkContentProvider* unionProvider = gdk_content_provider_new_union(providers.data(), providers.size());
    gdk_clipboard_set_content(this->clipboard, unionProvider);
    g_object_unref(unionProvider);
#endif

    return true;
}

void ClipboardHandler::setSelection(EditSelection* selection) {
    this->selection = selection;

    this->listener->clipboardCutCopyEnabled(selection != nullptr);
}

void ClipboardHandler::setCopyCutEnabled(bool enabled) {
    if (enabled) {
        listener->clipboardCutCopyEnabled(true);
    } else if (!selection) {
        listener->clipboardCutCopyEnabled(false);
    }
}

#if GTK_MAJOR_VERSION == 3
void ClipboardHandler::ownerChangedCallback(GtkClipboard* clip, GdkEvent* event, ClipboardHandler* handler) {
    if (gdk_event_get_event_type(event) == GDK_OWNER_CHANGE) {
        handler->clipboardUpdated(event->owner_change.selection);
    }
}

void ClipboardHandler::clipboardUpdated(GdkAtom atom) {
    gtk_clipboard_request_contents(clipboard, gdk_atom_intern_static_string("TARGETS"),
                                   reinterpret_cast<GtkClipboardReceivedFunc>(receivedClipboardContents), this);
}

void ClipboardHandler::pasteClipboardImage(GtkClipboard* clipboard, GdkPixbuf* pixbuf, ClipboardHandler* handler) {
    if (pixbuf) {
        handler->listener->clipboardPasteImage(pixbuf);
    } else {
        g_warning("Trying to paste image, but pixbuf is null");
    }
}

void ClipboardHandler::pasteClipboardContents(GtkClipboard* clipboard, GtkSelectionData* selectionData,
                                              ClipboardHandler* handler) {
    ObjectInputStream in;

    if (in.read(reinterpret_cast<const char*>(gtk_selection_data_get_data(selectionData)),
                as_unsigned(gtk_selection_data_get_length(selectionData)))) {
        handler->listener->clipboardPasteXournal(in);
    }
}

void ClipboardHandler::pasteClipboardText(GtkClipboard* clipboard, const gchar* text, ClipboardHandler* handler) {
    if (text) {
        handler->listener->clipboardPasteText(text);
    }
}

auto gtk_selection_data_targets_include_xournal(GtkSelectionData* selection_data) -> gboolean {
    GdkAtom* targets = nullptr;
    gint n_targets = 0;
    gboolean result = false;

    if (gtk_selection_data_get_targets(selection_data, &targets, &n_targets)) {
        for (int i = 0; i < n_targets; i++) {
            if (targets[i] == atomXournal) {
                result = true;
                break;
            }
        }
        g_free(targets);
    }

    return result;
}

void ClipboardHandler::receivedClipboardContents(GtkClipboard* clipboard, GtkSelectionData* selectionData,
                                                 ClipboardHandler* handler) {
    handler->containsText = gtk_selection_data_targets_include_text(selectionData);
    handler->containsXournal = gtk_selection_data_targets_include_xournal(selectionData);
    handler->containsImage = gtk_selection_data_targets_include_image(selectionData, false);

    handler->listener->clipboardPasteEnabled(handler->containsText || handler->containsXournal ||
                                             handler->containsImage);

    if (handler->pastePending) {
        handler->pastePending = false;
        handler->dispatchPaste();
    }
}

void ClipboardHandler::dispatchPaste() {
    // Priority: xournal native format > text > image
    if (this->containsXournal) {
        gtk_clipboard_request_contents(this->clipboard, atomXournal,
                                       reinterpret_cast<GtkClipboardReceivedFunc>(pasteClipboardContents), this);
    } else if (this->containsText) {
        gtk_clipboard_request_text(this->clipboard, reinterpret_cast<GtkClipboardTextReceivedFunc>(pasteClipboardText),
                                   this);
    } else if (this->containsImage) {
        gtk_clipboard_request_image(this->clipboard,
                                    reinterpret_cast<GtkClipboardImageReceivedFunc>(pasteClipboardImage), this);
    }
}
#endif
