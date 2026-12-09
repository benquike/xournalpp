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

#include "CommentView.h"

#include "model/PdfComment.h"
#include "util/Color.h"
#include "util/Matrix.h"
#include "util/raii/CairoWrappers.h"

using namespace xoj::view;

namespace {

// Invariant: Identifies whether the current cairo drawing target is a PDF export surface
// Why: QPdfExport overlays native PDF text annotations (/Subtype /Text) separately to avoid visual duplication
// Example: returns true when exporting document to vector PDF via cairo_pdf_surface
bool IsCairoPdfExportSurface(cairo_t* cr) {
    cairo_surface_t* target = cairo_get_target(cr);
    return target != nullptr && cairo_surface_get_type(target) == CAIRO_SURFACE_TYPE_PDF;
}

// Invariant: Draws the 24x24 sticky note icon with folded corner and note text lines
// Why: Provides a crisp, recognizable visual representation of a PDF sticky note on the document canvas
// Example: Renders a gold (#FFD700) note icon with dog-ear corner fold and interior lines
void RenderStickyNoteIcon(cairo_t* cr, const Color& noteColor) {
    constexpr double x = 2.0;
    constexpr double y = 2.0;
    constexpr double w = 20.0;
    constexpr double h = 20.0;
    constexpr double fold = 5.0;

    // 1. Subtle drop shadow
    cairo_save(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, x + 1.0, y + 1.0);
    cairo_line_to(cr, x + w + 1.0, y + 1.0);
    cairo_line_to(cr, x + w + 1.0, y + h - fold + 1.0);
    cairo_line_to(cr, x + w - fold + 1.0, y + h + 1.0);
    cairo_line_to(cr, x + 1.0, y + h + 1.0);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.15);
    cairo_fill(cr);
    cairo_restore(cr);

    // 2. Note body path
    cairo_new_path(cr);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x + w, y);
    cairo_line_to(cr, x + w, y + h - fold);
    cairo_line_to(cr, x + w - fold, y + h);
    cairo_line_to(cr, x, y + h);
    cairo_close_path(cr);

    // Fill note body
    Util::cairo_set_source_rgbi(cr, noteColor);
    cairo_fill_preserve(cr);

    // Stroke body outline with darker border
    const double r = static_cast<double>(noteColor.red) / 255.0 * 0.75;
    const double g = static_cast<double>(noteColor.green) / 255.0 * 0.75;
    const double b = static_cast<double>(noteColor.blue) / 255.0 * 0.75;
    cairo_set_source_rgb(cr, r, g, b);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    // 3. Folded bottom-right dog-ear flap
    cairo_new_path(cr);
    cairo_move_to(cr, x + w, y + h - fold);
    cairo_line_to(cr, x + w - fold, y + h - fold);
    cairo_line_to(cr, x + w - fold, y + h);
    cairo_close_path(cr);

    // Fill flap with slightly darker shade
    cairo_set_source_rgb(cr, r * 1.1, g * 1.1, b * 1.1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, r, g, b);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    // 4. Horizontal note lines representing text
    cairo_set_source_rgba(cr, 0.2, 0.2, 0.2, 0.45);
    cairo_set_line_width(cr, 1.2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    cairo_move_to(cr, x + 3.5, y + 5.5);
    cairo_line_to(cr, x + w - 3.5, y + 5.5);

    cairo_move_to(cr, x + 3.5, y + 9.5);
    cairo_line_to(cr, x + w - 3.5, y + 9.5);

    cairo_move_to(cr, x + 3.5, y + 13.5);
    cairo_line_to(cr, x + w - fold - 2.0, y + 13.5);

    cairo_stroke(cr);
}

}  // namespace

CommentView::CommentView(const PdfComment* comment): comment(comment) {}

void CommentView::draw(const Context& ctx) const {
    // Invariant: Skip drawing on PDF export surfaces because native QPdf annotations are generated
    // Why: Prevents burned-in vector graphics underneath standard interactive PDF reader comments
    // Example: Exporting to PDF creates /Subtype /Text annotation via QPdfExport without vector duplicate
    if (IsCairoPdfExportSurface(ctx.cr)) {
        return;
    }

    if (this->comment == nullptr) {
        return;
    }

    xoj::util::CairoSaveGuard saveGuard(ctx.cr);
    this->comment->getTransformation().transformCairo(ctx.cr);
    RenderStickyNoteIcon(ctx.cr, this->comment->getColor());
}
