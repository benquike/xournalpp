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

#pragma once

#include <memory>
#include <string>

#include <gtk/gtk.h>

#include "model/PageRef.h"

class XournalView;
class XojPageView;
class PdfComment;

class CommentPopover {
public:
    CommentPopover(XournalView* view, XojPageView* pageView);
    ~CommentPopover();

    void showForComment(const PageRef& page, PdfComment* comment);
    void popdown();
    void hide();

    bool hasComment() const;
    PdfComment* getComment() const;

private:
    void saveBufferToComment();
    void deleteComment();
    void positionPopover();
    void updateHeader();

private:
    XournalView* view = nullptr;
    XojPageView* pageView = nullptr;
    PageRef page;
    PdfComment* comment = nullptr;

    GtkPopover* popover = nullptr;
    GtkLabel* headerLabel = nullptr;
    GtkTextView* textView = nullptr;
    GtkTextBuffer* textBuffer = nullptr;

    bool isSaving = false;
};
