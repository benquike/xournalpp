/*
 * Xournal++
 *
 * PDF Comment popover GUI (displayed to view and edit a sticky note)
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#include "CommentPopover.h"

#include <glib.h>

#include "control/Control.h"
#include "gui/PageView.h"
#include "gui/XournalView.h"
#include "gui/scroll/ScrollHandling.h"
#include "model/Document.h"
#include "model/Layer.h"
#include "model/PdfComment.h"
#include "model/XojPage.h"
#include "undo/DeleteUndoAction.h"
#include "undo/UndoRedoHandler.h"
#include "util/gtk4_helper.h"
#include "util/i18n.h"
#include "util/safe_casts.h"

namespace {

// Invariant: Determines if a valid non-empty comment is currently active for editing
// Why: Guard against unattached or already-freed popover actions
// Example: Returns true when comment != nullptr
bool HasActiveComment(const PdfComment* comment) { return comment != nullptr; }

// Invariant: Formats an author name and timestamp into styled Pango markup for the popover header
// Why: Provides clear provenance (author and modification time) matching standard PDF comment UX
// Example: <span weight="bold">Comment</span>\n<span size="smaller" color="#555555">by John Doe • 2026-10-29 10:00</span>
std::string FormatCommentHeaderMarkup(const std::string& author, const std::string& date) {
    std::string authorStr = author.empty() ? _("Anonymous") : author;
    std::string dateStr = date.empty() ? "" : (" • " + date);
    return "<span weight=\"bold\">" + std::string(_("PDF Comment")) + "</span>\n" +
           "<span size=\"smaller\" color=\"#555555\">" + std::string(_("by ")) + authorStr + dateStr + "</span>";
}

}  // namespace

CommentPopover::CommentPopover(XournalView* view, XojPageView* pageView): view(view), pageView(pageView) {
#if GTK_MAJOR_VERSION == 3
    this->popover = GTK_POPOVER(gtk_popover_new(view->getWidget()));
#else
    this->popover = GTK_POPOVER(gtk_popover_new());
    gtk_widget_set_parent(GTK_WIDGET(this->popover), view->getWidget());
#endif

    gtk_popover_set_autohide(this->popover, true);

    GtkWidget* mainBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(mainBox, 8);
    gtk_widget_set_margin_end(mainBox, 8);
    gtk_widget_set_margin_top(mainBox, 8);
    gtk_widget_set_margin_bottom(mainBox, 8);

    // 1. Header label
    this->headerLabel = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_xalign(this->headerLabel, 0.0f);
    gtk_box_append(GTK_BOX(mainBox), GTK_WIDGET(this->headerLabel));

    // 2. Multiline text view inside scrolled window
    GtkWidget* scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    this->textView = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_wrap_mode(this->textView, GTK_WRAP_WORD_CHAR);
    gtk_widget_set_size_request(GTK_WIDGET(scrolled), 280, 130);
    this->textBuffer = gtk_text_view_get_buffer(this->textView);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), GTK_WIDGET(this->textView));
    gtk_box_append(GTK_BOX(mainBox), scrolled);

    // 3. Action button bar
    GtkWidget* buttonBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

    GtkWidget* deleteBtn = gtk_button_new_with_label(_("Delete"));
    gtk_widget_add_css_class(deleteBtn, "destructive-action");
    gtk_box_append(GTK_BOX(buttonBox), deleteBtn);

    GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, true);
    gtk_box_append(GTK_BOX(buttonBox), spacer);

    GtkWidget* doneBtn = gtk_button_new_with_label(_("Done"));
    gtk_widget_add_css_class(doneBtn, "suggested-action");
    gtk_box_append(GTK_BOX(buttonBox), doneBtn);

    gtk_box_append(GTK_BOX(mainBox), buttonBox);

    gtk_popover_set_child(this->popover, mainBox);
#if GTK_MAJOR_VERSION == 3
    gtk_widget_show_all(GTK_WIDGET(mainBox));
#endif

    g_signal_connect(doneBtn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) {
                         auto* self = static_cast<CommentPopover*>(data);
                         self->popdown();
                     }),
                     this);

    g_signal_connect(deleteBtn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) {
                         auto* self = static_cast<CommentPopover*>(data);
                         self->deleteComment();
                     }),
                     this);

    g_signal_connect(this->popover, "closed", G_CALLBACK(+[](GtkPopover*, gpointer data) {
                         auto* self = static_cast<CommentPopover*>(data);
                         self->saveBufferToComment();
                     }),
                     this);
}

CommentPopover::~CommentPopover() {
    if (this->popover) {
#if GTK_MAJOR_VERSION == 3
        gtk_widget_destroy(GTK_WIDGET(this->popover));
#else
        gtk_widget_unparent(GTK_WIDGET(this->popover));
#endif
    }
}

void CommentPopover::showForComment(const PageRef& p, PdfComment* c) {
    if (!HasActiveComment(c)) {
        return;
    }

    this->page = p;
    this->comment = c;

    updateHeader();

    // Load comment text into buffer
    const std::string& text = this->comment->getText();
    gtk_text_buffer_set_text(this->textBuffer, text.c_str(), static_cast<gint>(text.length()));

    positionPopover();
    gtk_widget_show(GTK_WIDGET(this->popover));
    gtk_popover_popup(this->popover);
    gtk_widget_grab_focus(GTK_WIDGET(this->textView));
}

void CommentPopover::popdown() {
    saveBufferToComment();
    if (this->popover) {
        gtk_popover_popdown(this->popover);
    }
}

void CommentPopover::hide() {
    saveBufferToComment();
    if (this->popover) {
        gtk_widget_hide(GTK_WIDGET(this->popover));
    }
}

bool CommentPopover::hasComment() const { return HasActiveComment(this->comment); }

PdfComment* CommentPopover::getComment() const { return this->comment; }

void CommentPopover::updateHeader() {
    if (!HasActiveComment(this->comment)) {
        return;
    }
    std::string markup = FormatCommentHeaderMarkup(this->comment->getAuthor(), this->comment->getDate());
    gtk_label_set_markup(this->headerLabel, markup.c_str());
}

void CommentPopover::positionPopover() {
    if (!HasActiveComment(this->comment) || !this->pageView) {
        return;
    }

    auto pos = pageView->getPixelPosition();
    auto q = pageView->getXournal()->getScrollHandling()->getPosition();
    auto zoom = pageView->getZoom();
    auto r = this->comment->getBoundingBox();
    GdkRectangle rect{round_cast<int>(pos.x - q.x + r.x * zoom), round_cast<int>(pos.y - q.y + r.y * zoom),
                      round_cast<int>(r.width * zoom), round_cast<int>(r.height * zoom)};
    gtk_popover_set_pointing_to(this->popover, &rect);
}

void CommentPopover::saveBufferToComment() {
    // Invariant: Sync buffer text to model and fire change notification only when text differs
    // Why: Guarantees user changes are persisted without unnecessary re-renderings
    // Example: User types "Updated comment" and closes popover
    if (!HasActiveComment(this->comment) || !this->textBuffer || this->isSaving) {
        return;
    }
    this->isSaving = true;

    GtkTextIter start, end;
    gtk_text_buffer_get_start_iter(this->textBuffer, &start);
    gtk_text_buffer_get_end_iter(this->textBuffer, &end);
    gchar* rawText = gtk_text_buffer_get_text(this->textBuffer, &start, &end, FALSE);
    std::string newText = rawText ? rawText : "";
    g_free(rawText);

    if (newText != this->comment->getText()) {
        this->comment->setText(std::move(newText));
        if (this->page) {
            this->page->fireElementChanged(this->comment);
        }
    }
    this->isSaving = false;
}

void CommentPopover::deleteComment() {
    // Invariant: Remove comment element from page layer with full undo/redo action tracking
    // Why: Enables safe undo if the user accidentally deletes a comment
    // Example: User clicks Delete button in popover -> comment is removed and undo item added
    if (!HasActiveComment(this->comment) || !this->page) {
        return;
    }

    Control* control = view->getControl();
    Layer* layer = page->getSelectedLayer();
    if (!layer) {
        return;
    }

    auto undoAction = std::make_unique<DeleteUndoAction>(this->page, false);
    Document* doc = control->getDocument();
    doc->lock();
    auto [removedElem, elementIndex] = layer->removeElement(this->comment);
    undoAction->addElement(layer, std::move(removedElem), elementIndex);
    doc->unlock();
    control->getUndoRedoHandler()->addUndoAction(std::move(undoAction));

    this->page->fireElementChanged(this->comment);
    this->comment = nullptr;
    this->popdown();
}
