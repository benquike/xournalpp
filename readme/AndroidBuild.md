# Android Build (Native GTK4)

This document provides instructions for cross-compiling Xournal++ for Android as a native GTK4 application using GTK4's `gdk/android` backend.

## Overview

Unlike hybrid web or Flutter wrappers, this build targets native Android directly:
- **UI & Graphics**: Rendered via native GTK4, Cairo, and Pango running on top of Android's native surface (`ANativeWindow`).
- **Input Pipeline**: Touch, stylus/pen pressure, tilt, and gestures are handled through GTK4's `GtkEventController` and `GtkGestureStylus`.
- **Runtime Host**: Xournal++ is compiled as a native shared library (`libxournalpp.so`) and hosted by GTK4's Android runtime (`org.gtk.android.ToplevelActivity` / `RuntimeApplication`).
- **Toolchain**: Uses [`gtk-android-builder`](https://github.com/sp1ritCS/gtk-android-builder) (Pixiewood) and the Android NDK (Clang / libc++) targeting 64-bit ARM (`arm64-v8a` / `aarch64-linux-android31`).

---

## Prerequisites

Building for Android requires a Linux development host (Ubuntu 22.04 LTS or Debian recommended) with the following tools:

### Host Build Tools

```bash
sudo apt-get update && sudo apt-get install -y \
  git \
  cmake \
  ninja-build \
  meson \
  pkg-config \
  python3 \
  python3-pip \
  default-jdk \
  gettext \
  help2man
```

### Android SDK & NDK

1. **Android SDK Command-Line Tools & Platforms**:
   - Android SDK API level 31 (Android 12) or newer (e.g., API 34/36).
   - Android SDK Build-Tools (version `34.0.0` or newer).
2. **Android NDK**:
   - NDK `r27b` (`27.1.12297006`) or compatible.

Export the SDK and NDK paths in your shell profile:

```bash
export ANDROID_HOME="$HOME/Android/Sdk"
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/27.1.12297006"
export PATH="$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$PATH"
```

---

## Step 1: Build the GTK4 Android Stack (`gtk-android-builder`)

The GTK4 Android toolchain uses Pixiewood ([`gtk-android-builder`](https://github.com/sp1ritCS/gtk-android-builder)) to cross-compile GTK4 and all of its dependencies for Android `arm64-v8a`:

1. **Clone `gtk-android-builder`**:
   ```bash
   git clone https://github.com/sp1ritCS/gtk-android-builder.git ~/src/tools/gtk-android-builder
   ```

2. **Initialize a Pixiewood Workspace**:
   ```bash
   mkdir -p /tmp/gtk4_android_workspace
   cd /tmp/gtk4_android_workspace
   python3 ~/src/tools/gtk-android-builder/pixiewood init --arch aarch64
   ```

3. **Build GTK4 and Core Libraries**:
   ```bash
   python3 ~/src/tools/gtk-android-builder/pixiewood build
   ```

   This cross-compiles the entire native stack for `arm64-v8a`:
   - `libgtk-4.so`, `libglib-2.0.so`, `libgobject-2.0.so`, `libgio-2.0.so`
   - `libcairo.so`, `libcairo-gobject.so`
   - `libpango-1.0.so`, `libpangocairo-1.0.so`
   - `libharfbuzz.so`, `libfontconfig.so`, `libfreetype.so`
   - `libxml2.so`, `libpng.so`, `libpixman-1.so`, `libepoxy.so`, `libffi.so`

---

## Step 2: Cross-compile `libzip` Dependency

Xournal++ requires `libzip` to unpack `.xopp` document files. We cross-compile `libzip` as a static library linking against Android's system `libz.so`:

```bash
git clone https://github.com/nih-at/libzip.git /tmp/libzip_src
cmake -B /tmp/libzip_build -S /tmp/libzip_src \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-31 \
  -DCMAKE_INSTALL_PREFIX="$PWD/android-deps/arm64-v8a" \
  -DBUILD_SHARED_LIBS=OFF \
  -DBUILD_TOOLS=OFF \
  -DBUILD_REGRESS=OFF \
  -DBUILD_EXAMPLES=OFF \
  -DBUILD_DOC=OFF \
  -DENABLE_BZIP2=OFF \
  -DENABLE_LZMA=OFF \
  -DENABLE_ZSTD=OFF \
  -DENABLE_OPENSSL=OFF \
  -DENABLE_GNUTLS=OFF \
  -DENABLE_MBEDTLS=OFF \
  -G Ninja

ninja -C /tmp/libzip_build install
```

---

## Step 3: Configure and Build Xournal++ (`libxournalpp.so`)

Configure CMake with the NDK toolchain and the Pixiewood GTK4 package search path:

```bash
cd /path/to/xournalpp

PKG_CONFIG_LIBDIR="$PWD/android-deps/arm64-v8a/lib/pkgconfig" \
cmake -B build-android \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-31 \
  -DUSE_GTK4=ON \
  -DENABLE_POPPLER=OFF \
  -DENABLE_THUMBNAILER=OFF \
  -DENABLE_AUDIO=OFF \
  -DENABLE_PLUGINS=OFF \
  -DENABLE_CPPTRACE=OFF \
  -DENABLE_X11=OFF \
  -DENABLE_FLOAT_FROM_CHARS=OFF \
  -DENABLE_GTK_SOURCEVIEW=OFF \
  -DENABLE_QPDF=OFF \
  -DPKG_CONFIG_USE_CMAKE_PREFIX_PATH=FALSE \
  -G Ninja

ninja -C build-android
```

The resulting native shared library will be generated at:
`build-android/src/libxournalpp.so`

### Key Build Options Explained

| CMake Option | Description |
| :--- | :--- |
| `-DUSE_GTK4=ON` | Enables the native GTK4 UI pipeline (`GtkSnapshot`, `GtkEventController`, `GtkPopover`). |
| `-DANDROID_ABI=arm64-v8a` | Targets 64-bit ARM architecture. |
| `-DANDROID_PLATFORM=android-31` | Minimum supported Android API level (Android 12). |
| `-DENABLE_POPPLER=OFF` | Uses the headless `NullPdfDocument` interface (avoids Poppler desktop dependencies on Android). |
| `-DENABLE_THUMBNAILER=OFF` | Disables desktop file manager thumbnail generator (`xoj-preview-extractor`). |
| `-DENABLE_FLOAT_FROM_CHARS=OFF` | Workaround for NDK libc++ lacking floating-point `std::from_chars`. |
| `-DENABLE_AUDIO=OFF` / `-DENABLE_PLUGINS=OFF` | Disables desktop-only PortAudio and Lua scripting plugins. |

---

## Step 4: Package the Android APK

1. **Copy Native Shared Library**:
   Copy `libxournalpp.so` into the Pixiewood Android app's native libraries directory:
   ```bash
   cp build-android/src/libxournalpp.so \
      /tmp/gtk4_android_workspace/.pixiewood/root/lib/arm64-v8a/libxournalpp.so
   ```

2. **Bundle Application Assets**:
   Copy UI XML files, palettes, CSS styles, and resources into the APK's assets:
   ```bash
   ASSETS_DIR="/tmp/gtk4_android_workspace/.pixiewood/android/app/src/main/assets/share/xournalpp"
   mkdir -p "$ASSETS_DIR"
   cp -r ui palettes resources plugins "$ASSETS_DIR/"
   ```

3. **Configure `AndroidManifest.xml`**:
   Ensure `<meta-data android:name="gtk.android.lib_name" android:value="xournalpp"/>` is set under `<activity>` in `AndroidManifest.xml`.

4. **Assemble the Debug APK**:
   ```bash
   cd /tmp/gtk4_android_workspace/.pixiewood/android
   ANDROID_HOME="$ANDROID_HOME" ./gradlew assembleDebug
   ```

The debug APK is output to:
`/tmp/gtk4_android_workspace/.pixiewood/android/app/build/outputs/apk/debug/app-arm64-v8a-debug.apk`

---

## Step 5: Install and Run on Android Device / Emulator

1. **Connect Device or Start Emulator**:
   ```bash
   adb devices
   ```

2. **Install APK**:
   ```bash
   adb install -r app-arm64-v8a-debug.apk
   ```

3. **Launch Xournal++**:
   ```bash
   adb shell am start -n com.github.xournalpp.xournalpp/org.gtk.android.ToplevelActivity
   ```

4. **Inspect Runtime Logs**:
   ```bash
   adb logcat -s xopp:V Gtk:V GLib:V AndroidRuntime:E
   ```
