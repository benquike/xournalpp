/*
 * Xournal++
 *
 * Document adapter around portable xojcore::KnowledgeEngine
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

#include "xojcore/KnowledgeEngine.h"

class Document;

namespace xoj {
using KnowledgeEntry = xojcore::KnowledgeEntry;
using FlashcardEntry = xojcore::FlashcardEntry;

/**
 * @brief Adapts Xournal++ Document objects into portable xojcore::KnowledgeEngine.
 */
class KnowledgeIndex {
public:
    void indexDocument(Document const& doc);
    void clear() { engine.clear(); }

    auto findByConcept(std::string_view conceptName) const -> std::vector<KnowledgeEntry> {
        return engine.findByConcept(conceptName);
    }
    auto findByTag(std::string_view tag) const -> std::vector<KnowledgeEntry> { return engine.findByTag(tag); }
    auto search(std::string_view query) const -> std::vector<KnowledgeEntry> { return engine.search(query); }
    auto getFlashcards() const -> std::vector<FlashcardEntry> { return engine.getFlashcards(); }
    auto listConcepts() const -> std::vector<std::pair<std::string, size_t>> { return engine.listConcepts(); }
    auto getAllEntries() const -> std::vector<KnowledgeEntry> const& { return engine.getAllEntries(); }

    static auto extractConcepts(std::string_view text) -> std::vector<std::string> {
        return xojcore::KnowledgeEngine::extractConcepts(text);
    }
    static auto extractTags(std::string_view text) -> std::vector<std::string> {
        return xojcore::KnowledgeEngine::extractTags(text);
    }

private:
    xojcore::KnowledgeEngine engine;
};
}  // namespace xoj
