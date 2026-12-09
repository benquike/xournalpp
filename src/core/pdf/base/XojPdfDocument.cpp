#include "XojPdfDocument.h"

#include "pdf/base/XojPdfDocumentInterface.h"    // for XojPdfDocumentInterface
#include "pdf/base/XojPdfPage.h"                 // for XojPdfPageSPtr
#include "config-features.h"

#if ENABLE_POPPLER
#include "pdf/popplerapi/PopplerGlibDocument.h"  // for PopplerGlibDocument
#else
namespace {
// Invariant: Null PDF document backend stub active when poppler-glib is disabled.
// Why: Allows standalone note-taking builds and mobile/Android cross-compilation without poppler.
// Example: XojPdfDocument doc; doc.isLoaded() == false
class NullPdfDocument final : public XojPdfDocumentInterface {
public:
    NullPdfDocument() = default;
    ~NullPdfDocument() override = default;
    void assign(XojPdfDocumentInterface* /*doc*/) override {}
    bool equals(XojPdfDocumentInterface* /*doc*/) const override { return true; }
    bool save(fs::path const& /*file*/, GError** /*error*/) const override { return false; }
    bool load(fs::path const& /*file*/, std::string /*password*/, GError** /*error*/) override { return false; }
    bool load(std::unique_ptr<std::string> /*data*/, std::string /*password*/, GError** /*error*/) override { return false; }
    bool isLoaded() const override { return false; }
    void reset() override {}
    XojPdfPageSPtr getPage(size_t /*page*/) const override { return nullptr; }
    size_t getPageCount() const override { return 0; }
    XojPdfBookmarkIterator* getContentsIter() const override { return nullptr; }
};
}  // namespace
#endif

#include "filesystem.h"  // for path

class XojPdfBookmarkIterator;

#if ENABLE_POPPLER
XojPdfDocument::XojPdfDocument(): doc(new PopplerGlibDocument()) {}

XojPdfDocument::XojPdfDocument(const XojPdfDocument& doc): doc(new PopplerGlibDocument()) {
    this->doc->assign(doc.doc);
}
#else
XojPdfDocument::XojPdfDocument(): doc(new NullPdfDocument()) {}

XojPdfDocument::XojPdfDocument(const XojPdfDocument& doc): doc(new NullPdfDocument()) {
    this->doc->assign(doc.doc);
}
#endif

XojPdfDocument::~XojPdfDocument() {
    delete doc;
    doc = nullptr;
}

auto XojPdfDocument::operator=(const XojPdfDocument& doc) -> XojPdfDocument& {
    this->doc->assign(doc.doc);
    return *this;
}

auto XojPdfDocument::operator==(XojPdfDocument& doc) const -> bool { return this->doc->equals(doc.doc); }

void XojPdfDocument::assign(XojPdfDocumentInterface* doc) { this->doc->assign(doc); }

auto XojPdfDocument::equals(XojPdfDocumentInterface* doc) const -> bool { return this->doc->equals(doc); }

auto XojPdfDocument::save(fs::path const& file, GError** error) const -> bool { return doc->save(file, error); }

auto XojPdfDocument::load(fs::path const& file, std::string password, GError** error) -> bool {
    return doc->load(file, password, error);
}

auto XojPdfDocument::load(std::unique_ptr<std::string> data, std::string password, GError** error) -> bool {
    return doc->load(std::move(data), password, error);
}

auto XojPdfDocument::isLoaded() const -> bool { return doc->isLoaded(); }

void XojPdfDocument::reset() { doc->reset(); }

auto XojPdfDocument::getPage(size_t page) const -> XojPdfPageSPtr { return doc->getPage(page); }

auto XojPdfDocument::getPageCount() const -> size_t { return doc->getPageCount(); }

auto XojPdfDocument::getContentsIter() const -> XojPdfBookmarkIterator* { return doc->getContentsIter(); }
