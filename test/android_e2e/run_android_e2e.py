#!/usr/bin/env python3
"""End-to-end (E2E) test runner for Xournal++ native GTK4 Android builds.

Supports both:
  1. Live ADB device/emulator E2E verification (--apk <path> [--start-emulator])
  2. Self-tests (--unit-test) validating APK asset checks and logcat crash detection
     without requiring an attached Android device.
"""

import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import unittest
import zipfile

DEFAULT_PACKAGE = "com.github.xournalpp.xournalpp"
DEFAULT_ACTIVITY = "org.gtk.android.ToplevelActivity"
DEFAULT_AVD = "Pixel_Fold_API_35"

REQUIRED_APK_ENTRIES = (
    "lib/arm64-v8a/libxournalpp.so",
    "lib/arm64-v8a/libgtk-4.so",
    "assets/share/xournalpp/ui/main.glade",
    "assets/share/xournalpp/ui/mainmenubar.xml",
)

CRASH_PATTERNS = (
    re.compile(r"FATAL EXCEPTION"),
    re.compile(r"Fatal signal \d+ \(SIG(?:SEGV|ABRT|BUS|ILL)\)"),
    re.compile(r"ANR in " + re.escape(DEFAULT_PACKAGE)),
)


@dataclass
class AdbConfig:
    """Configuration for ADB test execution."""

    serial: str | None
    package: str
    activity: str


def run_cmd(cmd: list[str], check: bool = True, timeout: int = 60) -> subprocess.CompletedProcess[str]:
    """Runs a subprocess command and returns its completed text output."""
    return subprocess.run(cmd, check=check, text=True, capture_output=True, timeout=timeout)


def adb_prefix(serial: str | None) -> list[str]:
    """Builds the base adb command prefix with optional device serial."""
    if serial:
        return ["adb", "-s", serial]
    return ["adb"]


def verify_apk_contents(apk_path: Path) -> list[str]:
    """Validates that the APK bundles libxournalpp.so, GTK4, and required UI assets.

    Invariant: Every required native library and UI XML asset must exist inside the APK zip.
    Why: Missing libxournalpp.so or ui/*.glade causes immediate startup abort on Android.
    Example: verify_apk_contents(Path("app-debug.apk")) -> []
    """
    if not apk_path.is_file():
        return [f"APK file not found: {apk_path}"]

    with zipfile.ZipFile(apk_path, "r") as zf:
        names = set(zf.namelist())

    missing = [entry for entry in REQUIRED_APK_ENTRIES if entry not in names]
    return [f"Missing required APK entry: {entry}" for entry in missing]


def detect_logcat_crashes(logcat_text: str) -> list[str]:
    """Scans logcat output for Java exceptions, native fatal signals, or ANRs.

    Invariant: Any line matching FATAL EXCEPTION, SIGSEGV/SIGABRT, or ANR fails the E2E run.
    Why: Native GTK4 crashes may occur asynchronously after am start returns 0.
    Example: detect_logcat_crashes("Fatal signal 11 (SIGSEGV)") -> ["Fatal signal 11 (SIGSEGV)"]
    """
    hits: list[str] = []
    for line in logcat_text.splitlines():
        if any(pattern.search(line) for pattern in CRASH_PATTERNS):
            hits.append(line.strip())
    return hits


def list_connected_devices() -> list[str]:
    """Returns online ADB device serials."""
    res = run_cmd(["adb", "devices"], check=True)
    serials: list[str] = []
    for line in res.stdout.splitlines()[1:]:
        parts = line.split()
        if len(parts) >= 2 and parts[1] == "device":
            serials.append(parts[0])
    return serials


def wait_for_boot(serial: str | None, timeout_s: int = 120) -> None:
    """Waits until Android sys.boot_completed reaches 1."""
    base = adb_prefix(serial)
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        res = run_cmd(base + ["shell", "getprop", "sys.boot_completed"], check=False)
        if res.returncode == 0 and res.stdout.strip() == "1":
            return
        time.sleep(2)
    raise TimeoutError(f"Android device did not finish booting within {timeout_s}s")


def start_emulator(avd_name: str) -> subprocess.Popen[bytes]:
    """Launches a headless Android emulator in the background."""
    sdk_root = os.environ.get("ANDROID_HOME", str(Path.home() / "Android/Sdk"))
    emulator_bin = Path(sdk_root) / "emulator" / "emulator"
    if not emulator_bin.is_file():
        raise FileNotFoundError(f"Emulator binary not found: {emulator_bin}")
    return subprocess.Popen(
        [str(emulator_bin), "-avd", avd_name, "-no-window", "-no-audio", "-no-boot-anim"],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def run_live_e2e(apk_path: Path, cfg: AdbConfig, artifact_dir: Path) -> None:
    """Executes all live ADB E2E user journeys against the installed Android APK."""
    errors = verify_apk_contents(apk_path)
    if errors:
        raise AssertionError("APK validation failed:\n" + "\n".join(errors))

    base = adb_prefix(cfg.serial)
    run_cmd(base + ["install", "-r", str(apk_path)], timeout=120)
    run_cmd(base + ["logcat", "-c"])

    component = f"{cfg.package}/{cfg.activity}"
    run_cmd(base + ["shell", "am", "start", "-W", "-n", component], timeout=30)
    time.sleep(3)

    pid_res = run_cmd(base + ["shell", "pidof", cfg.package], check=False)
    if pid_res.returncode != 0 or not pid_res.stdout.strip():
        raise AssertionError(f"Package {cfg.package} is not running after launch")

    # Simulate stylus/touch strokes across the canvas and verify survival.
    run_cmd(base + ["shell", "input", "swipe", "300", "500", "700", "700", "250"])
    run_cmd(base + ["shell", "input", "swipe", "700", "500", "300", "700", "250"])
    time.sleep(1)

    artifact_dir.mkdir(parents=True, exist_ok=True)
    screenshot_path = artifact_dir / "xournalpp_android_e2e.png"
    raw_png = subprocess.run(base + ["exec-out", "screencap", "-p"], check=True, capture_output=True)
    screenshot_path.write_bytes(raw_png.stdout)
    if screenshot_path.stat().st_size < 1024:
        raise AssertionError(f"Captured screenshot looks empty: {screenshot_path}")

    # Background via HOME (triggers notify::is-active auto-save hook) and resume.
    run_cmd(base + ["shell", "input", "keyevent", "KEYCODE_HOME"])
    time.sleep(1)
    run_cmd(base + ["shell", "am", "start", "-W", "-n", component], timeout=30)
    time.sleep(1)

    log_res = run_cmd(base + ["logcat", "-d", "-t", "500"], check=True)
    crashes = detect_logcat_crashes(log_res.stdout)
    if crashes:
        raise AssertionError("Crash detected in logcat:\n" + "\n".join(crashes))


class AndroidE2EValidationTests(unittest.TestCase):
    """Self-tests verifying APK asset validation and logcat crash detection."""

    def test_verify_apk_contents_valid_and_missing(self) -> None:
        # Topology: synthetic APK zip -> verify_apk_contents() -> empty error list or missing entry errors
        # Expected: Passes when all required entries are present; reports missing libxournalpp.so otherwise.
        with tempfile.TemporaryDirectory() as tmp:
            apk = Path(tmp) / "test.apk"
            with zipfile.ZipFile(apk, "w") as zf:
                for entry in REQUIRED_APK_ENTRIES:
                    zf.writestr(entry, b"stub")
            self.assertEqual(verify_apk_contents(apk), [])

            incomplete = Path(tmp) / "incomplete.apk"
            with zipfile.ZipFile(incomplete, "w") as zf:
                zf.writestr("assets/share/xournalpp/ui/main.glade", b"stub")
            errors = verify_apk_contents(incomplete)
            self.assertTrue(any("libxournalpp.so" in err for err in errors))

    def test_detect_logcat_crashes(self) -> None:
        # Topology: synthetic logcat lines -> detect_logcat_crashes() -> matched fatal lines
        # Expected: Ignores normal GTK/xopp logs and flags SIGSEGV and FATAL EXCEPTION lines.
        sample_log = "\n".join([
            "I/xopp    (1234): Loaded UI successfully",
            "F/libc    (1234): Fatal signal 11 (SIGSEGV), code 1 (SEGV_MAPERR)",
            "E/AndroidRuntime(1234): FATAL EXCEPTION: main",
        ])
        hits = detect_logcat_crashes(sample_log)
        self.assertEqual(len(hits), 2)
        self.assertEqual(detect_logcat_crashes("I/xopp: all good\n"), [])


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Xournal++ Android E2E test runner")
    parser.add_argument("--apk", type=Path, help="Path to built Android APK")
    parser.add_argument("--serial", help="ADB device serial (optional)")
    parser.add_argument("--avd", default=DEFAULT_AVD, help="AVD name when --start-emulator is used")
    parser.add_argument("--start-emulator", action="store_true", help="Boot headless AVD if no device attached")
    parser.add_argument("--artifact-dir", type=Path, default=Path("/tmp/xournalpp_android_e2e"))
    parser.add_argument("--unit-test", action="store_true", help="Run offline E2E harness unit tests")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.unit_test:
        suite = unittest.defaultTestLoader.loadTestsFromTestCase(AndroidE2EValidationTests)
        result = unittest.TextTestRunner(verbosity=2).run(suite)
        return 0 if result.wasSuccessful() else 1

    if not args.apk:
        print("Error: --apk is required unless --unit-test is set", file=sys.stderr)
        return 2

    emulator_proc: subprocess.Popen[bytes] | None = None
    try:
        devices = list_connected_devices()
        if not devices and args.start_emulator:
            print(f"Starting headless emulator {args.avd}...")
            emulator_proc = start_emulator(args.avd)
            wait_for_boot(args.serial)
            devices = list_connected_devices()
        if not devices and not args.serial:
            raise RuntimeError("No ADB devices connected (pass --start-emulator or connect a device)")

        serial = args.serial or devices[0]
        cfg = AdbConfig(serial=serial, package=DEFAULT_PACKAGE, activity=DEFAULT_ACTIVITY)
        run_live_e2e(args.apk, cfg, args.artifact_dir)
        print(f"Android E2E passed on {serial}. Screenshot saved to {args.artifact_dir}")
        return 0
    finally:
        if emulator_proc is not None:
            emulator_proc.terminate()


if __name__ == "__main__":
    sys.exit(main())
