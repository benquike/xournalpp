/*
 * Xournal++
 *
 * A PDF Comment / Sticky Note element
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>

#include "RectangularElement.h"

class ObjectInputStream;
class ObjectOutputStream;

class PdfComment: public RectangularElement {
public:
    PdfComment();
    ~PdfComment() override = default;

public:
    const std::string& getText() const;
    void setText(std::string text);

    const std::string& getAuthor() const;
    void setAuthor(std::string author);

    const std::string& getDate() const;
    void setDate(std::string date);

public:
    ElementPtr clone() const override;

    void serialize(ObjectOutputStream& out) const override;
    void readSerialized(ObjectInputStream& in) override;

    static constexpr double COMMENT_ICON_SIZE = 24.0;  // Standard 24x24 pt sticky note icon
    static constexpr double PADDING = 2.0;

protected:
    void calcSize() const override;

private:
    std::string text;
    std::string author;
    std::string date;
};
