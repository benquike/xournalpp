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
#include "control/xojfile/KnowledgeIndex.h"
#include "model/Document.h"
#include "model/DocumentHandler.h"
#include "model/Layer.h"
#include "model/PdfComment.h"
#include "model/Text.h"
#include "model/XojPage.h"

// Topology: raw text with [[Concepts]], #tags, and foo#anchor -> extractConcepts/extractTags
// Expected: Extracts unique trimmed concepts and standalone tags while ignoring mid-word '#'.
TEST(KnowledgeIndexTest, extractsConceptsAndStandaloneTags) {
    const std::string sample = "See [[Spaced Repetition]] and [[ Active Recall ]] #study #memory/anki url#frag";
    const auto concepts = xoj::KnowledgeIndex::extractConcepts(sample);
    ASSERT_EQ(concepts.size(), 2U);
    EXPECT_EQ(concepts[0], "Spaced Repetition");
    EXPECT_EQ(concepts[1], "Active Recall");

    const auto tags = xoj::KnowledgeIndex::extractTags(sample);
    ASSERT_EQ(tags.size(), 2U);
    EXPECT_EQ(tags[0], "study");
    EXPECT_EQ(tags[1], "memory/anki");
}

// Topology: Document A + Document B -> KnowledgeIndex::indexDocument() -> findByConcept / findByTag / getFlashcards
// Expected: Cross-document lookup finds [[Memory]] in both books and parses Q:/A: flashcards.
TEST(KnowledgeIndexTest, crossDocumentConceptSearchAndFlashcards) {
    DocumentHandler handler;
    Document docA(&handler);
    docA.setFilepath("/books/book_a.xopp");
    auto pageA = std::make_shared<XojPage>(600.0, 800.0);
    auto commentA = std::make_unique<PdfComment>();
    commentA->setText("Key idea on [[Memory]] #neuroscience");
    pageA->getSelectedLayer()->addElement(std::move(commentA));
    docA.addPage(pageA);

    Document docB(&handler);
    docB.setFilepath("/books/book_b.xopp");
    auto pageB = std::make_shared<XojPage>(600.0, 800.0);
    auto noteB = std::make_unique<Text>();
    noteB->setText("Q: What strengthens [[memory]]? A: Active recall #neuroscience");
    pageB->getSelectedLayer()->addElement(std::move(noteB));
    docB.addPage(pageB);

    xoj::KnowledgeIndex index;
    index.indexDocument(docA);
    index.indexDocument(docB);

    const auto byConcept = index.findByConcept("Memory");
    EXPECT_EQ(byConcept.size(), 2U);
    EXPECT_EQ(index.findByTag("#NEUROSCIENCE").size(), 2U);
    EXPECT_EQ(index.search("active recall").size(), 1U);

    const auto cards = index.getFlashcards();
    ASSERT_EQ(cards.size(), 1U);
    EXPECT_EQ(cards[0].question, "What strengthens [[memory]]?");
    EXPECT_EQ(cards[0].answer, "Active recall #neuroscience");
    EXPECT_EQ(cards[0].pageNumber, 1U);

    const std::string md = xoj::AnnotationsMarkdownExporter::exportToMarkdown(docB);
    EXPECT_NE(md.find("tags: [neuroscience]"), std::string::npos);
    EXPECT_NE(md.find("## Concepts"), std::string::npos);
    EXPECT_NE(md.find("- [[memory]] (1)"), std::string::npos);
    EXPECT_NE(md.find("## Flashcards"), std::string::npos);
}
