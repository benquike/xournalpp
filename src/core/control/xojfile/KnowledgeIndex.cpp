#include "KnowledgeIndex.h"

#include "model/Document.h"
#include "model/Element.h"
#include "model/Layer.h"
#include "model/PageRef.h"
#include "model/PdfComment.h"
#include "model/Text.h"
#include "model/XojPage.h"

namespace xoj {
void KnowledgeIndex::indexDocument(Document const& doc) {
    const auto u8Path = doc.getFilepath().u8string();
    const std::string sourcePath(u8Path.begin(), u8Path.end());

    for (size_t i = 0; i < doc.getPageCount(); ++i) {
        ConstPageRef page = doc.getPage(i);
        const size_t pageNumber = i + 1;
        for (const auto* layer: page->getLayersView()) {
            for (const auto* elem: layer->getElementsView()) {
                if (!elem) {
                    continue;
                }
                if (elem->getType() == ELEMENT_COMMENT) {
                    engine.addNote(sourcePath, pageNumber, "comment",
                                   static_cast<PdfComment const*>(elem)->getText());
                } else if (elem->getType() == ELEMENT_TEXT) {
                    engine.addNote(sourcePath, pageNumber, "note", static_cast<Text const*>(elem)->getText());
                }
            }
        }
    }
}
}  // namespace xoj
