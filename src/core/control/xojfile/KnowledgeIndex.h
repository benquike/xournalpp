/*
 * Xournal++
 *
 * Cross-document knowledge index for [[concepts]], #tags, and flashcards
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class Document;

namespace xoj {
struct KnowledgeEntry {
    std::string sourcePath;
    size_t pageNumber = 0;  // 1-based page number
    std::string kind;       // "comment" or "note"
    std::string text;
    std::vector<std::string> concepts;
    std::vector<std::string> tags;
};

struct FlashcardEntry {
    std::string sourcePath;
    size_t pageNumber = 0;  // 1-based page number
    std::string question;
    std::string answer;
};

/**
 * @brief Indexes [[wikilinks]], #tags, and Q:/A: flashcards across documents.
 */
class KnowledgeIndex {
public:
    void indexDocument(Document const& doc);
    void clear();

    auto findByConcept(std::string_view conceptName) const -> std::vector<KnowledgeEntry>;
    auto findByTag(std::string_view tag) const -> std::vector<KnowledgeEntry>;
    auto search(std::string_view query) const -> std::vector<KnowledgeEntry>;
    auto getFlashcards() const -> std::vector<FlashcardEntry>;
    auto listConcepts() const -> std::vector<std::pair<std::string, size_t>>;
    auto getAllEntries() const -> std::vector<KnowledgeEntry> const& { return entries; }

    static auto extractConcepts(std::string_view text) -> std::vector<std::string>;
    static auto extractTags(std::string_view text) -> std::vector<std::string>;

private:
    std::vector<KnowledgeEntry> entries;
    std::vector<FlashcardEntry> flashcards;
};
}  // namespace xoj
