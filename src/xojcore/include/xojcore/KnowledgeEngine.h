/*
 * Xournal++ Portable Core (libxojcore)
 *
 * Pure C++20 cross-platform knowledge index for [[concepts]], #tags, and flashcards.
 * Zero dependencies on GTK, GLib, or Cairo so it compiles cleanly for Desktop, Android, iOS, and Emscripten WASM.
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace xojcore {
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

class KnowledgeEngine {
public:
    void addNote(std::string sourcePath, size_t pageNumber, std::string kind, std::string text);
    void removeSource(std::string_view sourcePath);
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
}  // namespace xojcore
