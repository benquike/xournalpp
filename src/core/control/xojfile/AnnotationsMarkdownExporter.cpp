#include "AnnotationsMarkdownExporter.h"

#include <sstream>

#include "model/Document.h"
#include "model/Element.h"
#include "model/Layer.h"
#include "model/PageRef.h"
#include "model/PdfComment.h"
#include "model/Text.h"
#include "model/XojPage.h"

namespace xoj {
namespace {
// Invariant: Formats a single text or PDF comment element as a Markdown bullet if non-empty.
// Why: Keeps layer iteration flat and skips blank placeholder elements.
// Example: ELEMENT_PDF_COMMENT("Important") -> "- **Comment:** Important\n"
void appendElementMarkdown(std::ostringstream& out, Element const* elem) {
    if (!elem) {
        return;
    }
    if (elem->getType() == ELEMENT_COMMENT) {
        const auto* comment = static_cast<PdfComment const*>(elem);
        if (!comment->getText().empty()) {
            out << "- **Comment:** " << comment->getText() << "\n";
        }
        return;
    }
    if (elem->getType() == ELEMENT_TEXT) {
        const auto* text = static_cast<Text const*>(elem);
        if (!text->getText().empty()) {
            out << "- **Note:** " << text->getText() << "\n";
        }
    }
}

auto collectPageMarkdown(ConstPageRef page, size_t pageIndex) -> std::string {
    std::ostringstream body;
    for (const auto* layer: page->getLayersView()) {
        for (const auto* elem: layer->getElementsView()) {
            appendElementMarkdown(body, elem);
        }
    }
    std::string content = body.str();
    const bool bookmarked = page->isBookmarked();
    // Invariant: Omits unbookmarked pages with no text or comment annotations from the Markdown summary.
    // Why: Preserves bookmarked pages while avoiding cluttering exported study notes with blank pages.
    // Example: Page 3 unbookmarked with no notes -> ""
    if (content.empty() && !bookmarked) {
        return {};
    }
    std::ostringstream pageOut;
    pageOut << "\n## Page " << (pageIndex + 1) << (bookmarked ? " [Bookmarked]" : "") << "\n\n" << content;
    return pageOut.str();
}
}  // namespace

auto AnnotationsMarkdownExporter::exportToMarkdown(Document const& doc) -> std::string {
    std::ostringstream out;
    const auto filename = doc.getFilepath().filename().u8string();
    const std::string title = filename.empty() ? "Annotations" : std::string(filename.begin(), filename.end());
    out << "# " << title << "\n";

    for (size_t i = 0; i < doc.getPageCount(); ++i) {
        out << collectPageMarkdown(doc.getPage(i), i);
    }
    return out.str();
}
}  // namespace xoj
