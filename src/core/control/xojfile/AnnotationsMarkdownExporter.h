/*
 * Xournal++
 *
 * Exports document text notes and PDF comments to Markdown
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>

class Document;

namespace xoj {
/**
 * @brief Serializes document text annotations and PDF comments into Markdown.
 */
class AnnotationsMarkdownExporter {
public:
    static auto exportToMarkdown(Document const& doc) -> std::string;
};
}  // namespace xoj
