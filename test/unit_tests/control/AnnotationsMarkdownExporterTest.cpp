/*
 * Xournal++
 *
 * This file is part of the Xournal UnitTests
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#include <memory>

#include <gtest/gtest.h>

#include "control/xojfile/AnnotationsMarkdownExporter.h"
#include "model/Document.h"
#include "model/DocumentHandler.h"
#include "model/Layer.h"
#include "model/PdfComment.h"
#include "model/Text.h"
#include "model/XojPage.h"

// Topology: Document(Page1[Text, PdfComment], Page2[empty]) -> AnnotationsMarkdownExporter::exportToMarkdown()
// Expected: Includes Page 1 notes and comments under "# book.xopp", omits empty Page 2.
TEST(AnnotationsMarkdownExporterTest, exportsTextAndCommentsOmittingEmptyPages) {
    DocumentHandler handler;
    Document doc(&handler);
    doc.setFilepath("/tmp/book.xopp");

    auto page1 = std::make_shared<XojPage>(600.0, 800.0);
    auto* layer1 = page1->getSelectedLayer();
    auto text = std::make_unique<Text>();
    text->setText("Key definition");
    layer1->addElement(std::move(text));

    auto comment = std::make_unique<PdfComment>();
    comment->setText("Review before exam");
    layer1->addElement(std::move(comment));
    doc.addPage(page1);

    auto page2 = std::make_shared<XojPage>(600.0, 800.0);
    doc.addPage(page2);

    auto page3 = std::make_shared<XojPage>(600.0, 800.0);
    page3->setBookmarked(true);
    doc.addPage(page3);

    const std::string md = xoj::AnnotationsMarkdownExporter::exportToMarkdown(doc);
    EXPECT_NE(md.find("# book.xopp"), std::string::npos);
    EXPECT_NE(md.find("## Page 1"), std::string::npos);
    EXPECT_NE(md.find("- **Note:** Key definition"), std::string::npos);
    EXPECT_NE(md.find("- **Comment:** Review before exam"), std::string::npos);
    EXPECT_EQ(md.find("## Page 2"), std::string::npos);
    EXPECT_NE(md.find("## Page 3 [Bookmarked]"), std::string::npos);
}
