#include "PdfCache.h"

#include <algorithm>  // for max
#include <cmath>      // for ceil, abs
#include <cstdio>     // for size_t
#include <memory>     // for shared_ptr, __shared_ptr_access
#include <string>     // for string
#include <utility>    // for move

#include <glib.h>  // for g_warning

#include "control/settings/Settings.h"  // for Settings
#include "pdf/base/XojPdfDocument.h"    // for XojPdfDocument
#include "util/Assert.h"                // for xoj_assert
#include "util/Range.h"                 // for Range
#include "util/i18n.h"                  // for _
#include "util/safe_casts.h"            // for as_unsigned
#include "view/Mask.h"                  // for Mask

class PdfCacheEntry {
public:
    /**
     *   Cache [img], the result of rendering [popplerPage] with
     * the given [zoom].
     *  A change in the document's zoom causes a change in the
     * quality of the PDF backgrounds (zoomed in => need a higher
     * quality rendering).
     *
     * @param popplerPage
     * @param buffer is the result of rendering popplerPage
     */
    PdfCacheEntry(XojPdfPageSPtr popplerPage, xoj::view::Mask&& buffer):
            popplerPage(std::move(popplerPage)), buffer(std::forward<xoj::view::Mask>(buffer)) {}

    ~PdfCacheEntry() = default;

    XojPdfPageSPtr popplerPage;
    xoj::view::Mask buffer;
};

static double getPercentZoomChange(double oldZoom, double newZoom) {
    double averagedZoom = (oldZoom + newZoom) / 2.0;
    return std::abs(oldZoom - newZoom) * 100.0 / averagedZoom;
}

PdfCache::PdfCache(const XojPdfDocument& doc, Settings* settings): pdfDocument(doc) { updateSettings(settings); }

PdfCache::~PdfCache() = default;

void PdfCache::setRefreshThreshold(double threshold) { this->zoomRefreshThreshold = threshold; }

void PdfCache::setMaxSize(size_t newSize) {
    this->maxSize = newSize;
    if (this->data.size() > this->maxSize) {
        this->data.resize(this->maxSize);
    }
}

void PdfCache::setNightMode(bool enabled) {
    // Invariant: Clears cached page buffers whenever PDF night mode flips.
    // Why: Cached buffers store already-inverted or non-inverted pixels and would be stale.
    // Example: setNightMode(true) -> data.clear() so pages re-render inverted.
    if (this->nightMode == enabled) {
        return;
    }
    this->nightMode = enabled;
    this->data.clear();
}

static void darkenContrastRow(unsigned char* row, int width) {
    for (int x = 0; x < width * 4; x += 4) {
        for (int c = 0; c < 3; ++c) {
            const int val = row[x + c];
            const int boosted = (val * val) / 255;
            row[x + c] = static_cast<unsigned char>(val < 235 ? boosted : val);
        }
    }
}

// Invariant: Darkens faint midtone pixels in an image surface while preserving near-white paper.
// Why: Improves readability of faint scanned PDFs on mobile and e-ink screens.
// Example: applyContrastBoost(surface) -> pixel 180 becomes 127, pixel 245 stays 245.
static void applyContrastBoost(cairo_surface_t* surface) {
    if (!surface || cairo_surface_get_type(surface) != CAIRO_SURFACE_TYPE_IMAGE) {
        return;
    }
    cairo_surface_flush(surface);
    const int width = cairo_image_surface_get_width(surface);
    const int height = cairo_image_surface_get_height(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    unsigned char* data = cairo_image_surface_get_data(surface);
    if (!data) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        darkenContrastRow(data + y * stride, width);
    }
    cairo_surface_mark_dirty(surface);
}

void PdfCache::setSepiaMode(bool enabled) {
    // Invariant: Clears cached page buffers whenever PDF sepia mode flips.
    // Why: Cached buffers must be re-rendered to apply or remove warm paper tinting.
    // Example: setSepiaMode(true) -> data.clear() so pages re-render with sepia tint.
    if (this->sepiaMode == enabled) {
        return;
    }
    this->sepiaMode = enabled;
    this->data.clear();
}

void PdfCache::setContrastMode(bool enabled) {
    // Invariant: Clears cached page buffers whenever PDF contrast boost flips.
    // Why: Cached buffers hold non-boosted or boosted pixels and must refresh immediately.
    // Example: setContrastMode(true) -> data.clear()
    if (this->contrastMode == enabled) {
        return;
    }
    this->contrastMode = enabled;
    this->data.clear();
}

void PdfCache::updateSettings(Settings* settings) {
    if (settings) {
        setMaxSize(as_unsigned(settings->getPdfPageCacheSize()));
        setRefreshThreshold(settings->getPDFPageRerenderThreshold());
        setNightMode(settings->isPdfNightMode());
        setSepiaMode(settings->isPdfSepiaMode());
        setContrastMode(settings->isPdfContrastMode());
    }
}

void PdfCache::evictAllExcept(const std::unordered_set<size_t>& retainedPdfPages) {
    std::lock_guard<std::mutex> lock(this->renderMutex);

    for (auto& entry: this->data) {
        xoj_assert(entry);
        xoj_assert(entry->popplerPage);

        const size_t pdfPageNo = static_cast<size_t>(entry->popplerPage->getPageId());
        if (retainedPdfPages.find(pdfPageNo) == retainedPdfPages.end()) {
            entry.reset();
        }
    }

    this->data.erase(std::remove(this->data.begin(), this->data.end(), nullptr), this->data.end());
}

auto PdfCache::lookup(size_t pdfPageNo) const -> const PdfCacheEntry* {
    for (auto& e: this->data) {
        if (static_cast<size_t>(e->popplerPage->getPageId()) == pdfPageNo) {
            return e.get();
        }
    }

    return nullptr;
}

auto PdfCache::cache(XojPdfPageSPtr popplerPage, xoj::view::Mask&& buffer) -> const PdfCacheEntry* {
    xoj_assert(this->maxSize > 0);
    xoj_assert(popplerPage);
    const auto pageId = popplerPage->getPageId();

    auto existingIt = std::find_if(this->data.begin(), this->data.end(),
                                   [pageId](const auto& entry) { return entry->popplerPage->getPageId() == pageId; });
    if (existingIt != this->data.end()) {
        this->data.erase(existingIt);
    }

    if (this->data.size() >= this->maxSize) {
        this->data.resize(this->maxSize - 1);
    }

    this->data.emplace_front(
            std::make_unique<PdfCacheEntry>(std::move(popplerPage), std::forward<xoj::view::Mask>(buffer)));

    return this->data.front().get();
}

void PdfCache::render(cairo_t* cr, size_t pdfPageNo, double zoom, double pageWidth, double pageHeight) {
    std::lock_guard<std::mutex> lock(this->renderMutex);

    const PdfCacheEntry* cacheResult = lookup(pdfPageNo);

    bool needsRefresh = cacheResult == nullptr;

    if (!needsRefresh) {
        // If we do have a cached result, is its rendering quality
        // acceptable for our current zoom?
        needsRefresh =
                (zoom > 1.0 && getPercentZoomChange(cacheResult->buffer.getZoom(), zoom) > this->zoomRefreshThreshold);
    }

    if (needsRefresh) {
        double renderZoom = std::max(zoom, 1.0);

        auto popplerPage = cacheResult ? cacheResult->popplerPage : pdfDocument.getPage(pdfPageNo);

        if (!popplerPage) {
            g_warning("PdfCache::render Could not get the pdf page %zu from the document", pdfPageNo);
            renderMissingPdfPage(cr, pageWidth, pageHeight);
            return;
        }

        xoj::view::Mask buffer(cairo_get_target(cr), Range(0, 0, popplerPage->getWidth(), popplerPage->getHeight()),
                               renderZoom, CAIRO_CONTENT_COLOR_ALPHA);
        popplerPage->render(buffer.get());
        if (this->contrastMode) {
            applyContrastBoost(cairo_get_target(buffer.get()));
        }
        // Invariant: Inverts rendered PDF RGB colors via CAIRO_OPERATOR_DIFFERENCE when night mode is active.
        // Why: Enables dark-background PDF reading on OLED/night screens without altering the underlying PDF.
        // Example: White background (1,1,1) -> black (0,0,0); black text (0,0,0) -> white (1,1,1).
        if (this->nightMode) {
            cairo_t* bufCr = buffer.get();
            cairo_save(bufCr);
            cairo_set_operator(bufCr, CAIRO_OPERATOR_DIFFERENCE);
            cairo_set_source_rgb(bufCr, 1.0, 1.0, 1.0);
            cairo_paint(bufCr);
            cairo_restore(bufCr);
        }
        // Invariant: Applies a warm paper multiply tint when sepia mode is active.
        // Why: Reduces blue-light glare during daytime ebook reading without altering ink contrast.
        // Example: White PDF background (1,1,1) -> warm cream (0.96, 0.90, 0.78).
        if (this->sepiaMode) {
            cairo_t* bufCr = buffer.get();
            cairo_save(bufCr);
            cairo_set_operator(bufCr, CAIRO_OPERATOR_MULTIPLY);
            cairo_set_source_rgb(bufCr, 0.96, 0.90, 0.78);
            cairo_paint(bufCr);
            cairo_restore(bufCr);
        }
        if (this->maxSize == 0) {
            buffer.paintTo(cr);
            return;
        }

        cacheResult = cache(popplerPage, std::move(buffer));
    }

    cacheResult->buffer.paintTo(cr);
}

void PdfCache::renderMissingPdfPage(cairo_t* cr, double pageWidth, double pageHeight) {
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 26);

    cairo_set_source_rgb(cr, 0.8, 0.8, 0.8);

    cairo_text_extents_t extents = {0};
    std::string strMissing = _("PDF background missing");

    cairo_text_extents(cr, strMissing.c_str(), &extents);
    cairo_move_to(cr, pageWidth / 2 - extents.width / 2, pageHeight / 2 - extents.height / 2);
    cairo_text_path(cr, strMissing.c_str());
}
