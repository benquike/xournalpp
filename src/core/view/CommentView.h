/*
 * Xournal++
 *
 * Displays a PDF Comment / Sticky Note element
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cairo.h>

#include "View.h"

class PdfComment;

namespace xoj::view {

class CommentView: public ElementView {
public:
    explicit CommentView(const PdfComment* comment);
    ~CommentView() override = default;

    /**
     * Draws a PDF Comment sticky note to a cairo surface
     */
    void draw(const Context& ctx) const override;

private:
    const PdfComment* comment;
};

}  // namespace xoj::view
