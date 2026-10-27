# Xournal++ Official Repository (`xournalpp`) — GTK4 & Android TODO List

This checklist tracks all remaining work in `/usr/local/google/home/phui/src/tools/notes/xournalpp` to complete the **GTK4 migration** and enable **Android builds** via GTK4's `gdk/android` backend.

```mermaid
flowchart LR
    P1["Phase 1: Core Canvas & Input<br/>(GtkXournal + GtkEventController)"] --> P2["Phase 2: Toolbars, Menus & DnD<br/>(GtkBox + GMenu + GtkDropTarget)"]
    P2 --> P3["Phase 3: UI XML & Build Switch<br/>(gtk4-builder-tool + CMake gtk4)"]
    P3 --> P4["Phase 4: Android Target<br/>(GFile URIs + NDK / Pixiewood)"]
```

---

## Phase 1: Custom Canvas Widget & Input Pipeline (Core)

The document canvas and input handling are the most critical pieces still using GTK3-only APIs.

- [x] **1.1 Port `GtkXournal` Custom Widget to GTK4 Virtual Table** — `src/core/gui/widgets/XournalWidget.cpp` (L69-L101)
  - [x] Replace `widget_class->get_preferred_width` and `widget_class->get_preferred_height` with `widget_class->measure(GtkWidget*, GtkOrientation, int for_size, int* minimum, int* natural, int* minimum_baseline, int* natural_baseline)`.
  - [x] Update `widget_class->size_allocate` signature from `(GtkWidget*, GtkAllocation*)` to `(GtkWidget*, int width, int height, int baseline)`.
  - [x] Replace `widget_class->draw(GtkWidget*, cairo_t*)` with `widget_class->snapshot(GtkWidget*, GtkSnapshot*)` using `gtk_snapshot_append_cairo()`.
  - [x] Remove custom `GdkWindow` creation in `gtk_xournal_realize` (`src/core/gui/widgets/XournalWidget.cpp` L39) (child widgets in GTK4 do not have their own `GdkSurface`).
- [ ] **1.2 Migrate Stylus, Touch, Mouse & Scroll Input to `GtkEventController`** — `src/core/gui/inputdevices/InputContext.cpp` (L86-L125) & `src/core/gui/inputdevices/InputEvents.cpp`
  - [ ] Remove `gtk_widget_add_events(pWidget, mask)` and the monolithic `"event"` signal handler in `InputContext::connect` (`src/core/gui/inputdevices/InputContext.cpp` L106-L120).
  - [ ] Attach `GtkGestureStylus` for digital pen/eraser input (`down`, `motion`, `up`, `proximity`, pressure, tilt, and `gtk_gesture_stylus_get_backlog()`).
  - [ ] Attach `GtkEventControllerMotion` and `GtkGestureClick` for mouse hover/click input.
  - [ ] Attach `GtkGestureZoom` and `GtkEventControllerScroll` for pinch-to-zoom and 2D scroll handling (`src/core/control/zoom/ZoomControl.cpp`).
  - [ ] Update `src/core/gui/dialog/DeviceTestingArea.cpp` (L227) and `src/core/gui/inputdevices/PrintEvent.cpp` to log GTK4 events.

---

## Phase 2: Toolbars, Menus, Drag-and-Drop & Clipboard

GTK4 removed `GtkToolbar`, `GtkToolItem`, `GtkMenu`, `GtkClipboard`, and `gtk_drag_*`.

- [ ] **2.1 Replace `GtkToolbar` & `GtkToolItem` with `GtkBox` & `GtkWidget`**
  - [ ] Refactor `src/core/gui/dialog/toolbarCustomize/ToolbarAdapter.cpp` (L62-L120) and `src/core/gui/toolbarMenubar/ToolMenuHandler.cpp` to iterate over `GtkBox` children instead of `gtk_toolbar_get_nth_item()`.
  - [x] Convert `AbstractToolItem.cpp`, `ToolButton.cpp`, `ComboToolButton.cpp`, `DrawingTypeComboToolButton.cpp`, `ColorToolItem.cpp`, `ColorSelectorToolItem.cpp`, `FontButton.cpp`, `PluginToolButton.cpp`, `SeparatorItem.cpp`, `SpacerItem.cpp`, `ToolPageLayer.cpp`, `ToolPageSpinner.cpp`, and `ToolZoomSlider.cpp` in `src/core/gui/toolbarMenubar/` to return plain `GtkWidget`s and use 1-arg `gtk_image_new_from_icon_name` under GTK4.
- [ ] **2.2 Finish Replacing `GtkMenu` / `GtkMenuBar` with `GMenu` / `GtkPopover`**
  - [x] Replace `GtkMenu` in `src/core/gui/menus/popoverMenus/PageTypeSelectionPopoverGridOnly.cpp` with `GtkPopover` (using a `GtkGrid` of `GtkToggleButton`s under GTK4) and fix `StylePopoverFactory.cpp` GTK4 branch.
  - [ ] Finish converting `src/core/gui/menus/menubar/RecentDocumentsSubmenu.h` and menubar items to `GMenuModel` / `GtkPopoverMenuBar`.
- [ ] **2.3 Migrate Drag-and-Drop (`gtk_drag_*` → `GtkDragSource` / `GtkDropTarget`)**
  - [ ] Port file/image/text drop target in `src/core/gui/MainWindow.cpp` (L140-L145 and L351-L418) from `gtk_drag_dest_set()` to `GtkDropTarget`.
  - [ ] Port toolbar customization drag-and-drop in `ToolbarAdapter.cpp`, `ToolbarCustomizeDialog.cpp`, and `ToolbarDragDropHelper.cpp` (`src/core/gui/dialog/toolbarCustomize/`) to `GtkDragSource` and `GtkDropTarget`.
- [ ] **2.4 Migrate Clipboard (`GtkClipboard` → `GdkClipboard`)**
  - [ ] Refactor `src/core/control/ClipboardHandler.cpp` (L202-L226) from `GtkClipboard` / `GtkTargetList` / `GtkSelectionData` to GTK4's `GdkClipboard` and `GdkContentProvider`.

---

## Phase 3: Remaining Widgets, `.glade` UI Files & Build Switch

- [ ] **3.1 Update `MainWindow` Signals & Remaining `todo(gtk4)` Items**
  - [x] In `src/core/gui/MainWindow.cpp` (L90-L122):
    - Replace `"delete-event"` with `"close-request"`.
    - Guard `"configure-event"` / `gdk_display_get_monitor_at_window()` and `"key-press-event"` / `gtk_window_propagate_key_event()` for GTK4.
    - Adapt `gtk_icon_theme_add_search_path`, `gtk_css_provider_load_from_path`, and `gtk_paned_get_end_child` for GTK4.
  - [x] In `src/core/gui/dialog/PageTemplateDialog.cpp`: replace `gtk_file_chooser_dialog_new` in `saveToFile` with `xoj::SaveExportDialog`.
  - [ ] In `src/core/gui/dialog/LatexSettingsPanel.cpp` (L58): replace `GtkFileChooserButton` (`id="latexSettingsTemplateFile"`) with a `GtkButton` triggering `GtkFileDialog`.
  - [ ] In `src/core/gui/PaperFormatUtils.cpp`: replace `GtkComboBox` with `GtkDropDown`.
  - [ ] Clean up remaining `#if GTK_MAJOR_VERSION == 3` blocks across 24 files and remove deprecated synchronous Lua plugin dialog calls in `src/core/plugin/luapi_application.h` and `src/util/XojMsgBox.cpp`.
- [ ] **3.2 Convert UI `.glade` Files to GTK4 `.ui` Builder Format**
  - [ ] Run `gtk4-builder-tool simplify --3to4` on all 24 `.glade` files in `ui/` (most notably `ui/main.glade` and `ui/settings.glade`).
- [ ] **3.3 Switch `CMakeLists.txt` to GTK4 & Remove Compatibility Shims**
  - [ ] Update `CMakeLists.txt` (L142-L201) from `gtk+-3.0 >= 3.18.9` to `gtk4 >= 4.18.0` and `gtksourceview-4` to `gtksourceview-5`.
  - [ ] Delete the transitional shim files `src/util/include/util/gtk4_helper.h`, `src/util/gtk4_helper.cpp`, `src/util/include/util/gdk4_helper.h`, and `src/util/gdk4_helper.cpp`.

---

## Phase 4: Android Support (Post-GTK4 Migration, Issue #7419)

Once Phases 1–3 build cleanly on desktop GTK4, the following tasks enable Android builds via `gdk/android`:

- [ ] **4.1 Abstract File I/O for Android `content://` URIs**
  - [ ] Audit `src/core/control/xojfile/LoadHandler.cpp` and `src/core/control/xojfile/SaveHandler.cpp` where `std::filesystem::path` or POSIX file descriptors are passed to `libzip` / `poppler` / `qpdf`, and support reading/writing via `GFile` streams (`GInputStream` / `GOutputStream`) or temporary app-cache file descriptors when `GtkFileDialog` returns an Android `content://` URI.
- [ ] **4.2 Make Desktop-Only Dependencies Optional in `CMakeLists.txt`**
  - [ ] Ensure `ENABLE_AUDIO=OFF` (no `portaudiocpp` required on Android), `ENABLE_PLUGINS=OFF` (optional Lua), and `ENABLE_X11=OFF` work cleanly when cross-compiling for Android.
- [ ] **4.3 Touch/Tablet UX Adaptations**
  - [ ] Ensure all secondary windows/floating toolboxes use `GtkPopover` or modal dialogs compatible with Android's single-Activity windowing model.
  - [ ] Add a compact mobile/tablet default toolbar layout in `resources/toolbar.ini`.
- [ ] **4.4 Android NDK Cross-Compilation & APK Packaging**
  - [ ] Set up an Android NDK toolchain / Pixiewood Gradle build script to cross-compile `glib`, `gtk4` (`-Dandroid=enabled`), `poppler`, `cairo`, `pango`, `libxml2`, and `libzip` for `aarch64-linux-android` and `x86_64-linux-android`.
