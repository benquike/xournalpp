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

#include "PdfComment.h"

#include <memory>
#include <utility>

#include "util/Color.h"
#include "util/Point.h"
#include "util/Rectangle.h"
#include "util/matrix/RectangleMultiply.h"
#include "util/serializing/ObjectInputStream.h"
#include "util/serializing/ObjectOutputStream.h"

PdfComment::PdfComment(): RectangularElement(ELEMENT_COMMENT) {
    // Default sticky note gold color (#FFD700 with full opacity)
    this->setColor(Color(0xFF, 0xD7, 0x00));
}

const std::string& PdfComment::getText() const { return this->text; }

void PdfComment::setText(std::string text) { this->text = std::move(text); }

const std::string& PdfComment::getAuthor() const { return this->author; }

void PdfComment::setAuthor(std::string author) { this->author = std::move(author); }

const std::string& PdfComment::getDate() const { return this->date; }

void PdfComment::setDate(std::string date) { this->date = std::move(date); }

void PdfComment::serialize(ObjectOutputStream& out) const {
    out.writeObject("PdfComment");

    RectangularElement::serialize(out);

    out.writeString(this->text);
    out.writeString(this->author);
    out.writeString(this->date);

    out.endObject();
}

void PdfComment::readSerialized(ObjectInputStream& in) {
    in.readObject("PdfComment");

    RectangularElement::readSerialized(in);

    this->text = in.readString();
    this->author = in.readString();
    this->date = in.readString();

    in.endObject();
}

auto PdfComment::clone() const -> ElementPtr {
    auto comment = std::make_unique<PdfComment>();
    static_cast<RectangularElement&>(*comment) = *this;

    comment->text = this->text;
    comment->author = this->author;
    comment->date = this->date;
    return comment;
}

void PdfComment::calcSize() const {
    // Invariant: Natural dimensions of a PDF comment sticky note on canvas are COMMENT_ICON_SIZE x COMMENT_ICON_SIZE
    // Why: Consistent icon size allows clean document layout and predictable snapping bounding box
    // Example: naturalSize = {24.0, 24.0} mapped through transformationMatrix
    this->naturalSize = {COMMENT_ICON_SIZE, COMMENT_ICON_SIZE};
    this->snappedBounds = this->transformationMatrix * xoj::util::Rectangle<double>({0, 0}, this->naturalSize);
    this->boundingBox = xoj::util::Rectangle<double>(this->snappedBounds.x - PADDING, this->snappedBounds.y - PADDING,
                                                     this->snappedBounds.width + 2 * PADDING,
                                                     this->snappedBounds.height + 2 * PADDING);
    this->sizeCalculated = true;
}
