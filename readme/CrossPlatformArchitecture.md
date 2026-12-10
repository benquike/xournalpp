# Cross-Platform Architecture & Options: Desktop, Android, iOS & WebApp

This document evaluates the architectural options for evolving Xournal++ into a cross-platform **Ebook Reader, Stylus Notebook, and Knowledge-Building System** across **Desktop (Linux/macOS/Windows), Android, iOS, and WebApp (PWA)**.

---

## 1. Current Baseline in This Repository

Already implemented on `master`:
- **GTK4 Desktop & Android NDK Build**: Native GTK4 support (`USE_GTK4=ON`) and Android `arm64-v8a` cross-compilation (`libxournalpp.so` hosted on `org.gtk.android.ToplevelActivity`, documented in [`readme/AndroidBuild.md`](./AndroidBuild.md)).
- **Android Storage & Lifecycle**: `content://` URI stream bridging in `PathUtil`, `LoadHandler`, `SaveHandler`, and `Document::readPdf`, plus `notify::is-active` activity-pause auto-save and `[Mobile]` toolbar preset.
- **E-Reader & Annotation Features**: `PdfComment` tool, PDF Night Mode (RGB inversion), PDF Sepia Mode, PDF Contrast Boost, Immersive Reader Mode, per-page bookmarks, and volume-key page turns.
- **Knowledge-Building Core**: [`KnowledgeIndex`](../src/core/control/xojfile/KnowledgeIndex.h) (`[[concepts]]`, `#tags`, `Q:/A:` flashcards, cross-document search) and Obsidian-ready [`AnnotationsMarkdownExporter`](../src/core/control/xojfile/AnnotationsMarkdownExporter.h).
- **Android E2E Harness**: [`test/android_e2e/run_android_e2e.py`](../test/android_e2e/run_android_e2e.py).

---

## 2. Core UI & Code-Sharing Architecture Options

```mermaid
flowchart TB
    Core["libxojcore (Pure C++20)\nmodel / xojfile / undo / KnowledgeIndex"]
    Core --> Desktop["Desktop: GTK4 / GTK3"]
    Core --> Android["Android: GTK4 (gdk/android)\nor Kotlin + Compose"]
    Core --> iOS["iOS: SwiftUI + PencilKit\n(XojCore.xcframework)"]
    Core --> Web["WebApp (PWA): TypeScript + Canvas\n(Emscripten xojcore.wasm)"]
```

| Option | Description | Pros | Cons | Verdict |
| :--- | :--- | :--- | :--- | :--- |
| **A. Pure C++ Core (`libxojcore`) + Thin Platform/Web Shells** | Decouple `model/`, `xojfile/`, `KnowledgeIndex/`, and `undo/` from GTK/GLib; compile to native libs (Desktop/Android/iOS) + **Emscripten WASM** (Web). | True native ink latency (`PencilKit` on iOS, stylus on Android/Desktop); 100% client-side offline WebApp; shares `.xopp`, `PdfComment`, and `KnowledgeIndex` logic everywhere. | Requires refactoring GTK/GLib types out of core `model/` & `xojfile/` and maintaining thin UI shells per platform. | **Recommended** |
| **B. Web-First Hybrid (`WebApp` + `WKWebView` / Android `WebView`)** | Build UI once in TypeScript + HTML5 Canvas + `xojcore.wasm`, and wrap it in `WKWebView` (iOS), `WebView` (Android), and browser (PWA). | Fastest way to ship identical UI across Web, iOS, and Android (great for Bookshelf, Knowledge Graph, EPUB Reader, Flashcards). | Higher stylus ink latency and weaker palm rejection on mobile compared to native `PencilKit` / `androidx.ink`. | **Great for EPUB, Library & Knowledge UI** |
| **C. GTK4 Everywhere** | Attempt to run the GTK4 UI across all targets. | Minimal changes to existing desktop/Android UI. | **Not viable for iOS or Web**: GTK4 has no `gdk/ios` backend and no client-side WebAssembly target. | **Not viable** |

### Recommended Hybrid Split
- Use **Option A** for the **Document/Ink/PDF Canvas** (GTK4 on Desktop, GTK4 or Compose/`androidx.ink` on Android, SwiftUI + `PencilKit` on iOS, HTML5 Canvas/WebGL + `xojcore.wasm` on Web).
- Use **Option B** (shared TypeScript/WebView component) for **EPUB reading, Bookshelf/Library, Knowledge Graph, and Flashcard Review** — write once and embed in WebApp, Android `WebView`, and iOS `WKWebView`.

---

## 3. PDF & Ebook Rendering Engine Options

| Engine | Formats | License | Rendering Output | Platform Support (Desktop / Android / iOS / WASM) | Xournal++ Integration Effort |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Poppler** (`poppler-glib`) | PDF only | **GPLv2 / GPLv3** | Native **Cairo** (`cairo_t*`) | Desktop ✅, Android (needs NDK build), iOS ❌/hard, WASM ❌/hard | **Lowest** (`popplerapi/` already exists) |
| **PDFium** | PDF only | **BSD-3-Clause** | RGBA/BGRA pixel buffer | Desktop ✅, Android ✅, iOS ✅, WASM ✅ | **Medium** (new `XojPdfDocumentInterface` backend ~500 LOC) |
| **MuPDF** | **PDF, EPUB, CBZ, MOBI, FB2, XPS** | **AGPLv3** (or commercial) | RGBA pixel buffer (`fz_pixmap`) | Desktop ✅, Android ✅, iOS ✅, WASM ✅ (`mupdf.js`) | **Medium** (new backend + NDK/iOS/WASM builds; AGPLv3 review) |
| **Platform Native** (`PdfRenderer` / `PDFKit` / `PDF.js`) | PDF only | OS / Apache-2.0 | OS Bitmap / Canvas | Varies per OS; Android `PdfRenderer` lacks text search/TOC/links | **High** (3 separate PDF backends; poor feature parity on Android) |

### Decision Guide
- **Fastest Android-only PDF milestone**: Cross-compile **Poppler** for `arm64-v8a` in a persistent Pixiewood workspace and enable `-DENABLE_POPPLER=ON`.
- **Best long-term engine for Desktop + Android + iOS + WebApp**:
  - Pick **PDFium** if you want a permissive **BSD-3-Clause** license, top PDF performance/CJK fidelity, and pair it with **`epub.js`** in WebView/WebApp for reflowable EPUBs.
  - Pick **MuPDF** if **AGPLv3** is acceptable and you want a single C engine handling **PDF + EPUB + CBZ + MOBI** natively across all 4 platforms.

---

## 4. Per-Platform Implementation Summary

| Layer | Desktop (Linux/macOS/Win) | Android | iOS | WebApp (PWA) |
| :--- | :--- | :--- | :--- | :--- |
| **Core Logic** | `libxojcore` (native) | `libxojcore.so` (NDK) | `XojCore.xcframework` | `xojcore.wasm` (Emscripten) |
| **PDF Canvas** | GTK4 / Cairo | GTK4 (`gdk/android`) or Compose + `androidx.ink` | SwiftUI + `PencilKit` / Metal | HTML5 Canvas / WebGL |
| **EPUB Reader** | `WebKitGTK` or MuPDF | `android.webkit.WebView` + `epub.js` | `WKWebView` + `epub.js` | Native browser + `epub.js` |
| **File Storage** | POSIX `fs::path` | `content://` URIs via `GFile` / SAF | `UIDocumentPicker` security-scoped URLs | File System Access API + OPFS / IndexedDB |
| **Knowledge UI** | Native GTK / WebKit | Shared WebView UI or native drawer | Shared `WKWebView` UI or SwiftUI | Native React/TS PWA |

---

## 5. Knowledge-Building & Cross-Device Sync Architecture

1. **Universal Local-First Storage**:
   - Keep **`.xopp`** as the primary annotated book/notebook container.
   - Store a cross-book **SQLite + FTS5** index (`books`, `pages`, `bookmarks`, `entries`, `concepts`, `tags`, `flashcards` with FSRS scheduling) so lookups are instant across hundreds of books.
   - Auto-export **Obsidian-compatible Markdown** (`AnnotationsMarkdownExporter`) with YAML frontmatter, `[[concepts]]`, `#tags`, and `## Flashcards`.
2. **Sync Options**:
   - **Folder-based (Syncthing / iCloud Drive / Local)**: Zero backend; works immediately with `.xopp` + `.md` vault folders.
   - **WebDAV / S3 / Google Drive API**: Needed for WebApp + iOS/Android mobile sync without third-party file-sync apps.

---

## 6. Suggested Execution Roadmap

1. **Phase 1 (Immediate Android Unblock)**: Move Pixiewood out of `/tmp`, cross-compile **Poppler** for `arm64-v8a`, wire `ACTION_VIEW` intents, and run [`run_android_e2e.py`](../test/android_e2e/run_android_e2e.py) on `Pixel_Fold_API_35`.
2. **Phase 2 (Portable Core & WASM Prototype)**: Isolate `libxojcore` (`model/`, `xojfile/`, `KnowledgeIndex/`, `AnnotationsMarkdownExporter/`) from GTK/GLib and compile `xojcore.wasm` with Emscripten.
3. **Phase 3 (WebApp + Shared EPUB/Knowledge UI)**: Build the TypeScript PWA (`xojcore.wasm` + `pdfium.wasm`/`pdf.js` + `epub.js` + Knowledge Graph + Flashcards) and embed it in Android `WebView` / iOS `WKWebView`.
4. **Phase 4 (Native iOS Shell)**: Wrap `XojCore.xcframework` + `PDFium.xcframework` in SwiftUI + `PencilKit` for 120Hz Apple Pencil note-taking and iCloud/WebDAV sync.
