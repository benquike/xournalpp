#ifdef __EMSCRIPTEN__

#include <emscripten/bind.h>

#include "xojcore/KnowledgeEngine.h"

EMSCRIPTEN_BINDINGS(xojcore_wasm) {
    emscripten::register_vector<std::string>("StringList");
    emscripten::register_vector<xojcore::KnowledgeEntry>("KnowledgeEntryList");
    emscripten::register_vector<xojcore::FlashcardEntry>("FlashcardEntryList");

    emscripten::value_object<xojcore::KnowledgeEntry>("KnowledgeEntry")
            .field("sourcePath", &xojcore::KnowledgeEntry::sourcePath)
            .field("pageNumber", &xojcore::KnowledgeEntry::pageNumber)
            .field("kind", &xojcore::KnowledgeEntry::kind)
            .field("text", &xojcore::KnowledgeEntry::text)
            .field("concepts", &xojcore::KnowledgeEntry::concepts)
            .field("tags", &xojcore::KnowledgeEntry::tags);

    emscripten::value_object<xojcore::FlashcardEntry>("FlashcardEntry")
            .field("sourcePath", &xojcore::FlashcardEntry::sourcePath)
            .field("pageNumber", &xojcore::FlashcardEntry::pageNumber)
            .field("question", &xojcore::FlashcardEntry::question)
            .field("answer", &xojcore::FlashcardEntry::answer);

    emscripten::class_<xojcore::KnowledgeEngine>("KnowledgeEngine")
            .constructor<>()
            .function("addNote", &xojcore::KnowledgeEngine::addNote)
            .function("removeSource", &xojcore::KnowledgeEngine::removeSource)
            .function("clear", &xojcore::KnowledgeEngine::clear)
            .function("findByConcept", &xojcore::KnowledgeEngine::findByConcept)
            .function("findByTag", &xojcore::KnowledgeEngine::findByTag)
            .function("search", &xojcore::KnowledgeEngine::search)
            .function("getFlashcards", &xojcore::KnowledgeEngine::getFlashcards)
            .class_function("extractConcepts", &xojcore::KnowledgeEngine::extractConcepts)
            .class_function("extractTags", &xojcore::KnowledgeEngine::extractTags);
}

#endif
