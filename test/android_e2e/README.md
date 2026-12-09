# Android E2E Tests

End-to-end verification suite for the native GTK4 Android build of Xournal++.

## What It Verifies

1. **APK Structure & Assets** (`verify_apk_contents`): Confirms `lib/arm64-v8a/libxournalpp.so`, `lib/arm64-v8a/libgtk-4.so`, and bundled `ui/*.glade` / `ui/mainmenubar.xml` assets exist inside the APK.
2. **Cold Launch & Focus** (`run_live_e2e`): Installs the APK, launches `org.gtk.android.ToplevelActivity`, and verifies the process stays alive.
3. **Touch / Stylus Drawing & Rendering**: Dispatches touch swipe strokes to the canvas and captures a non-empty device screenshot.
4. **Lifecycle Background / Resume**: Sends `KEYCODE_HOME` (triggering `notify::is-active` auto-save) and resumes the activity.
5. **Logcat Crash Scan** (`detect_logcat_crashes`): Fails if any `FATAL EXCEPTION`, `SIGSEGV`/`SIGABRT`, or `ANR` appears in `adb logcat`.

## Usage

Run offline harness self-tests (no device/APK required):

```bash
python3 test/android_e2e/run_android_e2e.py --unit-test
```

Run live E2E tests against a connected device or emulator:

```bash
python3 test/android_e2e/run_android_e2e.py \
  --apk /path/to/app-arm64-v8a-debug.apk
```

Boot a headless AVD automatically if no device is attached:

```bash
python3 test/android_e2e/run_android_e2e.py \
  --apk /path/to/app-arm64-v8a-debug.apk \
  --start-emulator \
  --avd Pixel_Fold_API_35
```
