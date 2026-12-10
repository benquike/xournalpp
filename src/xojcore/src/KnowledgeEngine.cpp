#include "xojcore/KnowledgeEngine.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <set>

namespace xojcore {
namespace {
auto toLowerAscii(std::string_view sv) -> std::string {
    std::string out(sv);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return out;
}

auto containsCaseInsensitive(std::string_view haystack, std::string_view needle) -> bool {
    if (needle.empty()) {
        return true;
    }
    return toLowerAscii(haystack).find(toLowerAscii(needle)) != std::string::npos;
}

auto equalsCaseInsensitive(std::string_view a, std::string_view b) -> bool {
    return toLowerAscii(a) == toLowerAscii(b);
}

auto trimWhitespace(std::string_view sv) -> std::string {
    const size_t start = sv.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) {
        return {};
    }
    const size_t end = sv.find_last_not_of(" \t\r\n");
    return std::string(sv.substr(start, end - start + 1));
}

auto isTagChar(unsigned char ch) -> bool {
    return std::isalnum(ch) || ch == '_' || ch == '-' || ch == '/';
}

// Invariant: Extracts a FlashcardEntry if text contains explicit "Q:" / "A:" markers.
// Why: Converts annotated study notes directly into active-recall flashcards without extra UI steps.
// Example: "Q: Capital of France? A: Paris #card" -> FlashcardEntry{"Capital of France?", "Paris #card"}
auto tryParseFlashcard(std::string_view text, std::string const& sourcePath, size_t pageNumber)
        -> std::optional<FlashcardEntry> {
    const size_t qPos = text.find("Q:");
    const size_t aPos = text.find("A:");
    if (qPos == std::string_view::npos || aPos == std::string_view::npos || aPos <= qPos) {
        return std::nullopt;
    }
    std::string question = trimWhitespace(text.substr(qPos + 2, aPos - (qPos + 2)));
    std::string answer = trimWhitespace(text.substr(aPos + 2));
    if (question.empty() || answer.empty()) {
        return std::nullopt;
    }
    return FlashcardEntry{sourcePath, pageNumber, std::move(question), std::move(answer)};
}
}  // namespace

auto KnowledgeEngine::extractConcepts(std::string_view text) -> std::vector<std::string> {
    std::vector<std::string> out;
    std::set<std::string> seen;
    size_t pos = 0;
    while ((pos = text.find("[[", pos)) != std::string_view::npos) {
        const size_t close = text.find("]]", pos + 2);
        if (close == std::string_view::npos) {
            break;
        }
        std::string conceptName = trimWhitespace(text.substr(pos + 2, close - (pos + 2)));
        if (!conceptName.empty() && seen.insert(conceptName).second) {
            out.push_back(std::move(conceptName));
        }
        pos = close + 2;
    }
    return out;
}

auto KnowledgeEngine::extractTags(std::string_view text) -> std::vector<std::string> {
    std::vector<std::string> out;
    std::set<std::string> seen;
    size_t pos = 0;
    while ((pos = text.find('#', pos)) != std::string_view::npos) {
        // Invariant: Ignores '#' preceded by an identifier character to avoid URL fragments.
        // Why: Only standalone #tags should populate the knowledge index.
        // Example: "foo#anchor" -> ignored; "See #memory" -> "memory"
        const bool isMidWord = pos > 0 && isTagChar(static_cast<unsigned char>(text[pos - 1]));
        size_t end = pos + 1;
        while (end < text.size() && isTagChar(static_cast<unsigned char>(text[end]))) {
            ++end;
        }
        std::string tag(text.substr(pos + 1, end - (pos + 1)));
        if (!isMidWord && !tag.empty() && seen.insert(tag).second) {
            out.push_back(std::move(tag));
        }
        pos = end;
    }
    return out;
}

void KnowledgeEngine::addNote(std::string sourcePath, size_t pageNumber, std::string kind, std::string text) {
    if (text.empty()) {
        return;
    }
    if (auto card = tryParseFlashcard(text, sourcePath, pageNumber)) {
        flashcards.push_back(std::move(*card));
    }
    auto concepts = extractConcepts(text);
    auto tags = extractTags(text);
    entries.push_back(KnowledgeEntry{
            std::move(sourcePath),
            pageNumber,
            std::move(kind),
            std::move(text),
            std::move(concepts),
            std::move(tags),
    });
}

void KnowledgeEngine::removeSource(std::string_view sourcePath) {
    entries.erase(std::remove_if(entries.begin(), entries.end(),
                                 [&](KnowledgeEntry const& e) { return e.sourcePath == sourcePath; }),
                  entries.end());
    flashcards.erase(std::remove_if(flashcards.begin(), flashcards.end(),
                                    [&](FlashcardEntry const& c) { return c.sourcePath == sourcePath; }),
                     flashcards.end());
}

void KnowledgeEngine::clear() {
    entries.clear();
    flashcards.clear();
}

auto KnowledgeEngine::findByConcept(std::string_view conceptName) const -> std::vector<KnowledgeEntry> {
    std::vector<KnowledgeEntry> matches;
    for (const auto& entry: entries) {
        const bool hasMatch = std::any_of(entry.concepts.begin(), entry.concepts.end(),
                                          [&](std::string const& c) { return equalsCaseInsensitive(c, conceptName); });
        if (hasMatch) {
            matches.push_back(entry);
        }
    }
    return matches;
}

auto KnowledgeEngine::findByTag(std::string_view tag) const -> std::vector<KnowledgeEntry> {
    const std::string_view cleanTag = (!tag.empty() && tag.front() == '#') ? tag.substr(1) : tag;
    std::vector<KnowledgeEntry> matches;
    for (const auto& entry: entries) {
        const bool hasMatch = std::any_of(entry.tags.begin(), entry.tags.end(),
                                          [&](std::string const& t) { return equalsCaseInsensitive(t, cleanTag); });
        if (hasMatch) {
            matches.push_back(entry);
        }
    }
    return matches;
}

auto KnowledgeEngine::search(std::string_view query) const -> std::vector<KnowledgeEntry> {
    std::vector<KnowledgeEntry> matches;
    for (const auto& entry: entries) {
        if (containsCaseInsensitive(entry.text, query)) {
            matches.push_back(entry);
        }
    }
    return matches;
}

auto KnowledgeEngine::getFlashcards() const -> std::vector<FlashcardEntry> { return flashcards; }

auto KnowledgeEngine::listConcepts() const -> std::vector<std::pair<std::string, size_t>> {
    std::map<std::string, size_t> counts;
    for (const auto& entry: entries) {
        for (const auto& c: entry.concepts) {
            ++counts[c];
        }
    }
    return {counts.begin(), counts.end()};
}
}  // namespace xojcore
