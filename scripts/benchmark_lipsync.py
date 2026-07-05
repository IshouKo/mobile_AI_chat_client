#!/usr/bin/env python3
"""
Lip Sync Performance Benchmark
===============================
Automates performance testing of the lip sync pipeline across different
devices and emulator configurations.

Supports two modes:
  - Local:  adb runs directly on this machine (physical phone or local emulator)
  - Remote: adb commands are sent via SSH to a remote Mac running the emulator,
            while logs are captured from Metro's stdout on this machine.

Flow:
  1. Connects to device/emulator via adb (local or remote via SSH)
  2. Clears logcat, launches app
  3. Navigates to chat screen (tap coordinates from config)
  4. Waits for ML models to load (monitors logs)
  5. Waits for greeting to finish
  6. Sends a test message with two sentences (short + long)
  7. Captures all timing data from logs
  8. Repeats for N runs
  9. Saves results to JSON, generates comparison chart

Usage:
  # One-time setup — set up SSH key and install ADBKeyboard:
  python3 benchmark_lipsync.py --remote PCMac --setup-keyboard

  # Calibrate tap coordinates:
  python3 benchmark_lipsync.py --remote PCMac --calibrate

  # Run benchmark on Mac emulator (E-cores):
  python3 benchmark_lipsync.py --remote PCMac \\
      --device "Pixel 9a (E-cores)" --cores 2 --ram 2048 \\
      --cpu-policy efficiency --power-mode normal --runs 3

  # Run benchmark on local physical phone:
  python3 benchmark_lipsync.py \\
      --device "Galaxy S22" --physical --runs 3

  # Generate comparison chart from saved results:
  python3 benchmark_lipsync.py --chart

Prerequisites:
  - For remote mode: passwordless SSH to the Mac (see --setup-ssh)
  - adb available on the target machine (local or remote)
  - App installed, logged in, on the home/avatar list screen
  - For Japanese text input: ADBKeyboard installed (see --setup-keyboard)
  - matplotlib + numpy for chart generation (pip install matplotlib numpy)
"""

import subprocess
import sys
import os
import re
import json
import time
import tempfile
import threading
import argparse
from datetime import datetime
from pathlib import Path

# =============================================================================
# Configuration
# =============================================================================

APP_PACKAGE = "com.example.ai_mobile"
MAIN_ACTIVITY = f"{APP_PACKAGE}/{APP_PACKAGE}.MainActivity"

# English message — adb 'input text' only supports ASCII characters.
# The avatar will respond in Japanese (its default language) regardless.
TEST_MESSAGE = "please say hello and then tell me how the weather is today"

SCRIPT_DIR = Path(__file__).parent
RESULTS_DIR = SCRIPT_DIR / "benchmark_results"
CONFIG_FILE = SCRIPT_DIR / "benchmark_config.json"

# Genymotion paths on the remote Mac
GENY_APP = "/Applications/Genymotion.app/Contents/MacOS"
GENY_ADB = f"{GENY_APP}/tools/adb"
GENY_GMTOOL = f"{GENY_APP}/gmtool"

# Timeout waiting for ML models to load (seconds)
# Needs to be high for throttled CPU (E-cores) — frame image downloads are slow
MODEL_READY_TIMEOUT = 300
# Timeout waiting for lip sync to finish (seconds)
LIPSYNC_TIMEOUT = 60
# Delay after greeting finishes before sending message (seconds)
POST_GREETING_DELAY = 3

# =============================================================================
# Log patterns (work on both adb logcat and Metro stdout formats)
# =============================================================================

RE_MODEL_READY = re.compile(r"\[ChatScreen\] ML models ready for lip sync")
RE_TTS_READY = re.compile(r"\[OnnxTTS\] Ready with voice:")
RE_GREETING_END = re.compile(r"\[ChatScreen\] Native lip sync speaking ended")
RE_ALL_PLAYED = re.compile(r"\[ChatScreen\] All sentences played")

RE_FRAME_GEN = re.compile(
    r"\[LipSync\] Generated (\d+)/(\d+) frames in (\d+)ms "
    r"\((\d+\.?\d*)ms/frame, delegate=(\w+), skipped=(\d+), cancelled=(\w+)\)"
)
RE_TIMING = re.compile(
    r"\[LipSync\] Timing: preprocess=(\d+)ms, tflite=(\d+)ms, postprocess=(\d+)ms"
)
RE_PIPELINE = re.compile(
    r"\[LipSync\] Total pipeline: (\d+)ms \(gen: (\d+)ms\)"
)
RE_MEL = re.compile(
    r"\[MelSpectrogram\] Computed: (\d+) samples .+ (\d+) frames in (\d+\.?\d*)ms"
)
RE_TTS_DONE = re.compile(
    r"\[TIMING\] Native TFLite TTS done \+(\d+)ms"
)
RE_AUDIO_DURATION = re.compile(
    r"\[LipSync\] Audio playing: ~(\d+)ms"
)
RE_SENTENCE_DETECTED = re.compile(
    r'\[TIMING\] Sentence detected at T=\d+: "(.+)"'
)

# =============================================================================
# Global remote host (set by --remote flag)
# =============================================================================

_remote_host = None  # e.g., "PCMac"


def set_remote_host(host):
    global _remote_host
    _remote_host = host


# =============================================================================
# ADB helpers — route through SSH when remote host is set
# =============================================================================


def adb(*args, capture=True, timeout=30):
    """
    Run an adb command. If _remote_host is set, execute via SSH.
    Uses Genymotion's bundled adb when remote (ensures compatibility).
    Returns (returncode, stdout, stderr).
    """
    if _remote_host:
        adb_cmd = GENY_ADB + " " + " ".join(_shell_quote(a) for a in args)
        cmd = ["ssh", "-o", "ConnectTimeout=10", _remote_host, adb_cmd]
    else:
        cmd = ["adb"] + list(args)

    try:
        r = subprocess.run(
            cmd, capture_output=capture, text=True, timeout=timeout
        )
        return r.returncode, r.stdout.strip(), r.stderr.strip()
    except subprocess.TimeoutExpired:
        return -1, "", "timeout"


def _shell_quote(s):
    """Quote a string for safe use in a remote shell command."""
    if all(c.isalnum() or c in "-_./=:@" for c in s):
        return s
    return "'" + s.replace("'", "'\\''") + "'"


def adb_check():
    """Verify adb is connected to exactly one device."""
    rc, out, err = adb("devices")
    if rc != 0:
        if _remote_host:
            print(f"ERROR: Cannot reach adb on {_remote_host}.")
            print(f"  SSH error: {err}")
            print(f"  Make sure adb is installed on the Mac and SSH keys are set up.")
            print(f"  Run: python3 {sys.argv[0]} --remote {_remote_host} --setup-ssh")
        else:
            print("ERROR: adb command failed.")
        sys.exit(1)

    lines = [l for l in out.splitlines()[1:] if l.strip() and "device" in l]
    if not lines:
        location = f"on {_remote_host}" if _remote_host else "locally"
        print(f"ERROR: No adb devices found {location}.")
        print("  Start an emulator or connect a device.")
        sys.exit(1)

    serial = lines[0].split()[0]
    _, model, _ = adb("shell", "getprop", "ro.product.model")
    _, brand, _ = adb("shell", "getprop", "ro.product.brand")
    where = f" (via {_remote_host})" if _remote_host else ""
    print(f"  Device: {brand} {model} ({serial}){where}")
    return serial, f"{brand} {model}"


def tap(x, y, delay=0.5):
    """Tap at screen coordinates."""
    adb("shell", "input", "tap", str(x), str(y))
    time.sleep(delay)


def find_ui_element(content_desc=None, text=None, class_name=None):
    """
    Find a UI element by content-desc, text, or class using uiautomator.
    Returns (center_x, center_y) or None if not found.
    """
    adb("shell", "uiautomator", "dump", "/sdcard/ui_find.xml", timeout=10)
    _, xml_out, _ = adb("shell", "cat", "/sdcard/ui_find.xml", timeout=10)

    # Build search pattern
    if content_desc:
        pattern = f'content-desc="{re.escape(content_desc)}"'
    elif text:
        pattern = f'text="{re.escape(text)}"'
    elif class_name:
        pattern = f'class="{re.escape(class_name)}"'
    else:
        return None

    # Find matching element with bounds
    for match in re.finditer(pattern, xml_out):
        # Find the bounds in the same node
        start = xml_out.rfind("<node", 0, match.start())
        end = xml_out.find("/>", match.end())
        if end == -1:
            end = xml_out.find(">", match.end())
        node = xml_out[start:end]
        bounds_match = re.search(r'bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', node)
        if bounds_match:
            x1, y1, x2, y2 = [int(g) for g in bounds_match.groups()]
            return ((x1 + x2) // 2, (y1 + y2) // 2)
    return None


def tap_send_button():
    """Find and tap the send button (➤) using uiautomator."""
    pos = find_ui_element(content_desc="➤")
    if pos:
        tap(pos[0], pos[1], delay=1)
        return True
    # Fallback: try fixed position from config
    return False


def press_back(delay=0.5):
    """Press the back button."""
    adb("shell", "input", "keyevent", "4")
    time.sleep(delay)


def get_metro_url():
    """Get the Metro server URL that the remote emulator should connect to."""
    try:
        import socket
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        local_ip = s.getsockname()[0]
        s.close()
        return f"http://{local_ip}:8081"
    except Exception:
        return "http://192.168.1.16:8081"


def launch_app(force_restart=False):
    """
    Launch the app and handle the Expo dev launcher if needed.

    If force_restart=True, force-stops the app first (triggers dev launcher).
    For dev builds, detects the Expo dev launcher screen and connects
    to the Metro server automatically by typing the URL and tapping Connect.
    """
    if force_restart:
        adb("shell", "am", "force-stop", APP_PACKAGE)
        time.sleep(1)

    adb("shell", "am", "start", "-n", MAIN_ACTIVITY)
    time.sleep(3)

    # Check if we're on the Expo dev launcher (look for "Connect" button)
    _, dump_out, _ = adb("shell", "uiautomator", "dump", "/sdcard/ui_check.xml",
                         timeout=10)
    _, xml_out, _ = adb("shell", "cat", "/sdcard/ui_check.xml", timeout=10)

    if "Connect" in xml_out and "DEVELOPMENT SERVERS" in xml_out:
        print("  Detected Expo dev launcher, connecting to Metro...")
        metro_url = get_metro_url()

        # Find the URL input field (contains "localhost:8081")
        # Clear it and type our Metro URL
        import urllib.parse
        m = re.search(r'class="android.widget.EditText"[^>]*bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', xml_out)
        if m:
            field_x = (int(m.group(1)) + int(m.group(3))) // 2
            field_y = (int(m.group(2)) + int(m.group(4))) // 2
            # Tap the field, clear it, type the URL
            tap(field_x, field_y, delay=0.5)
            # Select all and delete
            adb("shell", "input", "keyevent", "KEYCODE_MOVE_HOME")
            adb("shell", "input", "keyevent", "--longpress", "KEYCODE_SHIFT_LEFT", "KEYCODE_MOVE_END")
            time.sleep(0.2)
            adb("shell", "input", "keyevent", "KEYCODE_DEL")
            time.sleep(0.2)
            # Type the Metro URL (ASCII, no need for ADBKeyboard)
            adb("shell", "input", "text", metro_url)
            time.sleep(0.5)

        # Find and tap the "Connect" button
        m_connect = re.search(r'text="Connect"[^>]*bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"', xml_out)
        if not m_connect:
            m_connect = re.search(r'bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"[^>]*text="Connect"', xml_out)
        if m_connect:
            cx = (int(m_connect.group(1)) + int(m_connect.group(3))) // 2
            cy = (int(m_connect.group(2)) + int(m_connect.group(4))) // 2
            tap(cx, cy, delay=1)
        else:
            print("  WARNING: Could not find Connect button")

        # Wait for the app to load
        print("  Waiting for app to connect to Metro...", end="", flush=True)
        for _ in range(20):
            time.sleep(2)
            _, xml2, _ = adb("shell", "uiautomator dump /sdcard/ui_check2.xml && cat /sdcard/ui_check2.xml",
                             timeout=10)
            if "あなたのアバター" in xml2 or "ログアウト" in xml2:
                print(" connected!")
                return
            if "DEVELOPMENT SERVERS" not in xml2:
                print(" connected!")
                return
        print(" timeout (app may still be loading)")
    else:
        # Already past the dev launcher
        time.sleep(2)


def get_screen_size():
    """Get device screen resolution."""
    _, out, _ = adb("shell", "wm", "size")
    m = re.search(r"(\d+)x(\d+)", out)
    if m:
        return int(m.group(1)), int(m.group(2))
    return 1080, 2400  # fallback


# =============================================================================
# SSH setup
# =============================================================================


def setup_ssh(host):
    """Set up passwordless SSH to the remote Mac."""
    print(f"\n=== SSH Key Setup for {host} ===\n")

    home = Path.home()
    key_path = home / ".ssh" / "id_ed25519"
    pub_path = home / ".ssh" / "id_ed25519.pub"

    # Step 1: Generate key if needed
    if not key_path.exists():
        print("  Generating SSH key pair...")
        subprocess.run(
            ["ssh-keygen", "-t", "ed25519", "-f", str(key_path), "-N", ""],
            check=True,
        )
        print(f"  Key generated: {key_path}")
    else:
        print(f"  SSH key already exists: {key_path}")

    # Step 2: Copy key to remote host
    print(f"\n  Copying public key to {host}...")
    print(f"  You will be prompted for the password ONE TIME.\n")
    rc = subprocess.run(
        ["ssh-copy-id", "-i", str(pub_path), host]
    ).returncode

    if rc != 0:
        print(f"\n  ssh-copy-id failed. You can manually copy the key:")
        pub_key = pub_path.read_text().strip()
        print(f"    1. SSH into {host}")
        print(f"    2. Run: mkdir -p ~/.ssh && echo '{pub_key}' >> ~/.ssh/authorized_keys")
        return False

    # Step 3: Add IdentityFile to SSH config if not present
    ssh_config = home / ".ssh" / "config"
    if ssh_config.exists():
        config_text = ssh_config.read_text()
        if f"Host {host}" in config_text and "IdentityFile" not in config_text.split(f"Host {host}")[1].split("Host ")[0]:
            # Add IdentityFile to existing host block
            config_text = config_text.replace(
                f"Host {host}",
                f"Host {host}\n    IdentityFile {key_path}",
            )
            ssh_config.write_text(config_text)
            print(f"  Added IdentityFile to ~/.ssh/config for {host}")

    # Step 4: Test connection
    print(f"\n  Testing passwordless SSH to {host}...")
    r = subprocess.run(
        ["ssh", "-o", "ConnectTimeout=5", "-o", "BatchMode=yes", host, "echo ok"],
        capture_output=True, text=True,
    )
    if r.returncode == 0 and "ok" in r.stdout:
        print(f"  SSH connection successful!")
    else:
        print(f"  SSH test failed: {r.stderr}")
        return False

    # Step 5: Verify adb exists on remote
    print(f"\n  Checking adb on {host}...")
    r = subprocess.run(
        ["ssh", host, "which adb && adb version"],
        capture_output=True, text=True,
    )
    if r.returncode == 0:
        print(f"  {r.stdout.strip()}")
    else:
        print(f"  WARNING: adb not found on {host}.")
        print(f"  Make sure Android SDK platform-tools is in PATH on the Mac.")
        print(f"  Typical location: ~/Library/Android/sdk/platform-tools/adb")

    print(f"\n  Setup complete!")
    return True


# =============================================================================
# Genymotion device management (remote Mac)
# =============================================================================


def gmtool(*args, capture=True, timeout=60):
    """Run a gmtool command on the remote Mac."""
    if not _remote_host:
        print("ERROR: gmtool requires --remote")
        return -1, "", "no remote host"
    cmd_str = GENY_GMTOOL + " " + " ".join(_shell_quote(a) for a in args)
    cmd = ["ssh", "-o", "ConnectTimeout=10", _remote_host, cmd_str]
    try:
        r = subprocess.run(cmd, capture_output=capture, text=True, timeout=timeout)
        return r.returncode, r.stdout.strip(), r.stderr.strip()
    except subprocess.TimeoutExpired:
        return -1, "", "timeout"


def geny_list_devices():
    """List available Genymotion devices on the remote Mac."""
    rc, out, err = gmtool("admin", "list")
    if rc != 0:
        print(f"  Failed to list devices: {err}")
        return []

    devices = []
    for line in out.splitlines():
        if "|" in line and "State" not in line and "---" not in line:
            parts = [p.strip() for p in line.split("|")]
            if len(parts) >= 4:
                devices.append({
                    "state": parts[0],
                    "adb_serial": parts[1],
                    "uuid": parts[2],
                    "name": parts[3],
                })
    return devices


def geny_start_device(name_or_uuid, timeout=120):
    """Start a Genymotion device by name or UUID."""
    print(f"  Starting Genymotion device: {name_or_uuid}...")
    rc, out, err = gmtool("admin", "start", name_or_uuid, timeout=timeout)
    if rc != 0:
        print(f"  Start failed: {err}")
        return False

    # Wait for adb to see the device
    print("  Waiting for adb connection...", end="", flush=True)
    for _ in range(30):
        rc, out, _ = adb("devices")
        if rc == 0:
            # Look for lines with a serial and "device" status (not "offline")
            for line in out.splitlines()[1:]:
                parts = line.split()
                if len(parts) >= 2 and parts[1] == "device":
                    print(f" connected ({parts[0]})!")
                    return True
        time.sleep(2)
    print(" timeout!")
    return False


def geny_stop_device(name_or_uuid):
    """Stop a Genymotion device."""
    print(f"  Stopping Genymotion device: {name_or_uuid}...")
    gmtool("admin", "stop", name_or_uuid, timeout=30)


# =============================================================================
# CPU throttling via taskpolicy (macOS only, remote)
# =============================================================================


def apply_taskpolicy(host):
    """
    Apply taskpolicy -b to the emulator process on the remote Mac.
    This forces the process onto efficiency (E) cores.
    Returns True if successfully applied.
    """
    print("\n  Applying CPU throttling (E-cores only)...")

    # Find the Genymotion player/qemu processes
    r = subprocess.run(
        ["ssh", host, "pgrep -f 'player|qemu|genymotion' 2>/dev/null"],
        capture_output=True, text=True,
    )
    pids = [p.strip() for p in r.stdout.strip().splitlines() if p.strip()]

    if not pids:
        print("  WARNING: No emulator processes found. Cannot apply taskpolicy.")
        print("           Make sure the emulator is running on the Mac.")
        return False

    print(f"  Emulator PIDs: {', '.join(pids)}")

    # Apply taskpolicy -b to all emulator processes
    success = False
    for pid in pids:
        r = subprocess.run(
            ["ssh", host, f"taskpolicy -b -p {pid} 2>/dev/null || /usr/sbin/taskpolicy -b -p {pid} 2>/dev/null"],
            capture_output=True, text=True,
        )
        if r.returncode == 0:
            success = True

    if success:
        print(f"  taskpolicy -b applied to {len(pids)} process(es) (E-cores only)")
        return True
    else:
        print(f"  taskpolicy failed for all processes")
        return False


def remove_taskpolicy(host, geny_device=None):
    """
    Remove taskpolicy throttling from the emulator.

    IMPORTANT: `taskpolicy -b` sets a sticky background QoS that cannot
    be undone with `-d`. The only reliable fix is restarting the emulator.
    This function restarts the Genymotion device to clear the throttle.
    """
    print("\n  Removing CPU throttling (requires emulator restart)...")

    if geny_device:
        # Restart the Genymotion device to clear sticky background QoS
        print(f"  Stopping '{geny_device}'...")
        gmtool("admin", "stop", geny_device, timeout=30)
        time.sleep(5)
        print(f"  Starting '{geny_device}'...")
        gmtool("admin", "start", geny_device, timeout=120)
        time.sleep(10)

        # Verify QoS is restored
        r = subprocess.run(
            ["ssh", host, "ps -c -o pid,pri,comm -p $(pgrep -f 'player|qemu' | tr '\\n' ',' | sed 's/,$//')"],
            capture_output=True, text=True,
        )
        if r.returncode == 0:
            print(f"  Process priorities after restart: {r.stdout.strip()}")
        print("  CPU throttling removed (emulator restarted)")
    else:
        print("  WARNING: No geny_device specified. Cannot auto-restart.")
        print("  Manually restart the emulator to clear taskpolicy -b.")


# =============================================================================
# Text input
# =============================================================================

ADBKEYBOARD_APK_URL = (
    "https://github.com/senzhk/ADBKeyBoard/releases/download/v2.4-dev/keyboardservice-debug.apk"
)


def setup_adbkeyboard():
    """Download and install ADBKeyboard for Japanese text input."""
    print("Setting up ADBKeyboard...")
    apk_path = SCRIPT_DIR / "ADBKeyboard.apk"

    if not apk_path.exists():
        print(f"  Downloading from {ADBKEYBOARD_APK_URL}")
        subprocess.run(
            ["curl", "-L", "-o", str(apk_path), ADBKEYBOARD_APK_URL],
            check=True,
        )

    if _remote_host:
        print(f"  Copying APK to {_remote_host}...")
        subprocess.run(
            ["scp", str(apk_path), f"{_remote_host}:/tmp/ADBKeyboard.apk"],
            check=True,
        )
        print("  Installing APK via remote adb...")
        rc, out, err = adb("install", "-r", "/tmp/ADBKeyboard.apk", timeout=60)
    else:
        print("  Installing APK...")
        rc, out, err = adb("install", "-r", str(apk_path))

    if rc != 0:
        print(f"  Install failed: {err}")
        return False

    print("  Enabling ADBKeyboard IME...")
    adb("shell", "ime", "enable", "com.android.adbkeyboard/.AdbIME")
    print("  ADBKeyboard installed successfully.")
    return True


def input_text(text):
    """
    Input text into the focused field using adb 'input text'.

    For ASCII text, uses 'adb shell input text' directly (spaces encoded
    as %s per Android convention). For non-ASCII, falls back to manual.
    """
    # Encode for adb input text: spaces → %s, special chars → escaped
    encoded = text.replace(" ", "%s")
    rc, _, err = adb("shell", "input", "text", encoded)
    if rc == 0:
        time.sleep(0.5)
        return True

    # Fallback: manual input
    print(f"\n  Automatic text input failed.")
    print(f"  Please manually type/paste into the chat input:")
    print(f"    {text}")
    input("  Press Enter after typing (but BEFORE sending)... ")
    return True


# =============================================================================
# Log monitor — supports both adb logcat and Metro stdout
# =============================================================================


class LogMonitor:
    """
    Monitors logs in a background thread and parses timing data.

    In remote mode: tails Metro server's stdout (local process) since adb
    logcat would go through SSH and add latency.
    In local mode: uses adb logcat directly.
    """

    def __init__(self, metro_log_file=None):
        self.process = None
        self.lines = []
        self.lock = threading.Lock()
        self._stop = threading.Event()
        self._events = {}  # name -> (pattern, threading.Event)
        self._metro_log_file = metro_log_file

    def start(self):
        """Start monitoring logs."""
        if self._metro_log_file:
            # Remote mode: tail the Metro log file for live output
            self.process = subprocess.Popen(
                ["tail", "-n", "0", "-f", self._metro_log_file],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1,
            )
        else:
            # Local mode: use adb logcat
            adb("logcat", "-c")
            time.sleep(0.5)
            if _remote_host:
                cmd = [
                    "ssh", _remote_host,
                    "adb logcat -s ReactNativeJS:I ReactNative:I",
                ]
            else:
                cmd = [
                    "adb", "logcat", "-s",
                    "ReactNativeJS:I", "ReactNative:I",
                ]
            self.process = subprocess.Popen(
                cmd,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1,
            )

        self._thread = threading.Thread(target=self._read_loop, daemon=True)
        self._thread.start()

    def _read_loop(self):
        for line in self.process.stdout:
            if self._stop.is_set():
                break
            stripped = line.strip()
            if not stripped:
                continue
            with self.lock:
                self.lines.append(stripped)
            # Check registered events
            for name, (pattern, event) in list(self._events.items()):
                if re.search(pattern, stripped):
                    event.set()

    def wait_for(self, name, pattern, timeout=60):
        """Wait until a log line matches the pattern."""
        event = threading.Event()
        # Check existing lines first
        with self.lock:
            for line in self.lines:
                if re.search(pattern, line):
                    return True
        self._events[name] = (pattern, event)
        result = event.wait(timeout)
        self._events.pop(name, None)
        return result

    def get_lines(self):
        """Return a copy of all captured lines."""
        with self.lock:
            return list(self.lines)

    def clear(self):
        """Clear captured lines."""
        with self.lock:
            self.lines.clear()

    def stop(self):
        self._stop.set()
        if self.process:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()


def find_metro_log_file():
    """
    Find the Metro server's output file from a running background task.
    Returns the path if found, None otherwise.
    """
    # Check common locations for Metro output
    tmp_dir = Path("/tmp/claude-1000/-home-pc06/tasks/")
    if tmp_dir.exists():
        # Find the most recent .output file that contains Metro logs
        for f in sorted(tmp_dir.glob("*.output"), key=lambda p: p.stat().st_mtime, reverse=True):
            try:
                with open(f) as fh:
                    head = fh.read(500)
                    if "Metro" in head or "expo" in head.lower():
                        return str(f)
            except Exception:
                continue
    return None


def parse_timing_data(lines):
    """
    Parse log lines and extract timing data for each sentence.
    Returns a list of sentence timing dicts.
    """
    sentences = []
    current = {}

    for line in lines:
        # Sentence detection
        m = RE_SENTENCE_DETECTED.search(line)
        if m:
            if current.get("frames_generated"):
                sentences.append(current)
            current = {"sentence_text": m.group(1)}

        # TTS synthesis time
        m = RE_TTS_DONE.search(line)
        if m:
            current["tts_time_ms"] = int(m.group(1))

        # Mel spectrogram
        m = RE_MEL.search(line)
        if m:
            current["mel_samples"] = int(m.group(1))
            current["mel_frames"] = int(m.group(2))
            current["mel_time_ms"] = float(m.group(3))

        # Frame generation
        m = RE_FRAME_GEN.search(line)
        if m:
            current["frames_generated"] = int(m.group(1))
            current["frames_total"] = int(m.group(2))
            current["generation_time_ms"] = int(m.group(3))
            current["ms_per_frame"] = float(m.group(4))
            current["delegate"] = m.group(5)
            current["skipped"] = int(m.group(6))
            current["cancelled"] = m.group(7) == "true"

        # Timing breakdown
        m = RE_TIMING.search(line)
        if m:
            current["preprocess_ms"] = int(m.group(1))
            current["tflite_ms"] = int(m.group(2))
            current["postprocess_ms"] = int(m.group(3))

        # Audio duration
        m = RE_AUDIO_DURATION.search(line)
        if m:
            current["audio_duration_ms"] = int(m.group(1))

        # Pipeline total
        m = RE_PIPELINE.search(line)
        if m:
            current["pipeline_total_ms"] = int(m.group(1))
            current["pipeline_gen_ms"] = int(m.group(2))

    # Don't forget the last sentence
    if current.get("frames_generated"):
        sentences.append(current)

    return sentences


# =============================================================================
# Calibration
# =============================================================================


def load_config():
    """Load tap coordinates and other config."""
    if CONFIG_FILE.exists():
        with open(CONFIG_FILE) as f:
            return json.load(f)
    return {}


def save_config(config):
    """Save config to file."""
    with open(CONFIG_FILE, "w") as f:
        json.dump(config, f, indent=2)
    print(f"  Config saved to {CONFIG_FILE}")


def calibrate():
    """
    Interactive calibration to find tap coordinates.
    Guides the user to tap on UI elements while recording coordinates.
    """
    print("\n=== Tap Coordinate Calibration ===")
    where = f" (via {_remote_host})" if _remote_host else ""
    print(f"Finding tap coordinates for device{where}.")
    print("Make sure the app is open and on the avatar list screen.\n")

    width, height = get_screen_size()
    print(f"  Screen size: {width}x{height}")

    config = load_config()

    print("\n1) AVATAR TAP — coordinates for the first avatar on the list.")
    avatar_x = input("   Enter X coordinate (or Enter for default 540): ").strip()
    avatar_y = input("   Enter Y coordinate (or Enter for default 600): ").strip()
    config["avatar_tap"] = {
        "x": int(avatar_x) if avatar_x else 540,
        "y": int(avatar_y) if avatar_y else 600,
    }

    print(f"\n   Testing tap at ({config['avatar_tap']['x']}, {config['avatar_tap']['y']})...")
    tap(config["avatar_tap"]["x"], config["avatar_tap"]["y"], delay=2)

    ok = input("   Did the chat screen open? (y/n): ").strip().lower()
    if ok != "y":
        print("   Adjust coordinates and re-run --calibrate")
        return

    print("\n2) MESSAGE INPUT — coordinates of the text input field.")
    input_x = input(f"   Enter X coordinate (or Enter for default {width // 3}): ").strip()
    input_y = input(f"   Enter Y coordinate (or Enter for default {height - 120}): ").strip()
    config["input_tap"] = {
        "x": int(input_x) if input_x else width // 3,
        "y": int(input_y) if input_y else height - 120,
    }

    print("\n3) SEND BUTTON — coordinates of the send button.")
    send_x = input(f"   Enter X coordinate (or Enter for default {width - 80}): ").strip()
    send_y = input(f"   Enter Y coordinate (or Enter for default {height - 120}): ").strip()
    config["send_tap"] = {
        "x": int(send_x) if send_x else width - 80,
        "y": int(send_y) if send_y else height - 120,
    }

    save_config(config)
    print("\nCalibration complete! You can now run benchmarks.")


# =============================================================================
# Benchmark runner
# =============================================================================


def run_single_benchmark(monitor, config, run_number, total_runs):
    """
    Run a single benchmark iteration.
    Assumes the app is on the home/avatar list screen.
    Returns parsed timing data for the test message.
    """
    avatar = config.get("avatar_tap", {"x": 540, "y": 708})
    input_pos = config.get("input_tap", {"x": 471, "y": 2282})

    print(f"\n  --- Run {run_number}/{total_runs} ---")

    # Clear log buffer for this run
    monitor.clear()
    if not _remote_host:
        adb("logcat", "-c")
    time.sleep(0.5)

    # Step 1: Navigate to chat
    print("  [1/5] Tapping avatar to open chat...")
    tap(avatar["x"], avatar["y"], delay=2)

    # Step 2: Wait for models
    print("  [2/5] Waiting for ML models to load...", end="", flush=True)
    if not monitor.wait_for("model_ready", RE_MODEL_READY, timeout=MODEL_READY_TIMEOUT):
        print(" TIMEOUT!")
        press_back()
        return None
    print(" ready!")

    # Wait for TTS engine to be ready
    monitor.wait_for("tts_ready", RE_TTS_READY, timeout=30)
    time.sleep(2)

    # Clear logs — we only want timing from the test message
    monitor.clear()

    # Step 3: Tap input field and type message
    print("  [3/5] Typing test message...")
    tap(input_pos["x"], input_pos["y"], delay=0.5)
    input_text(TEST_MESSAGE)
    time.sleep(0.5)

    # Step 4: Find and tap send button dynamically (position shifts with text)
    print("  [4/5] Sending message...")
    if not tap_send_button():
        # Fallback to config coordinates
        send_pos = config.get("send_tap", {"x": 980, "y": 2287})
        tap(send_pos["x"], send_pos["y"], delay=1)
    print("         Waiting for lip sync to complete...")

    # Step 5: Wait for at least 1 sentence to finish (LLM response length varies)
    ended_count = 0
    start_time = time.time()
    while (time.time() - start_time) < LIPSYNC_TIMEOUT:
        lines = monitor.get_lines()
        ended_count = sum(1 for l in lines if RE_GREETING_END.search(l))
        # Check if all sentences have played
        all_played = any(RE_ALL_PLAYED.search(l) for l in lines)
        if all_played or ended_count >= 2:
            break
        time.sleep(1)

    if ended_count == 0:
        print(f"  WARNING: No sentences completed (timeout)")
    else:
        print(f"  [5/5] {ended_count} sentence(s) completed!")

    # Wait a bit more for final log lines
    time.sleep(3)

    # Parse timing from collected logs
    lines = monitor.get_lines()
    sentences = parse_timing_data(lines)

    # Navigate back to avatar list
    time.sleep(1)
    press_back(delay=3)

    return sentences


def run_benchmark(args):
    """Run the full benchmark suite."""
    RESULTS_DIR.mkdir(exist_ok=True)
    config = load_config()

    if not config.get("avatar_tap"):
        print("WARNING: No calibration found. Using default tap coordinates.")
        print("         Run --calibrate first for best results.\n")

    # Device info
    serial, hw_name = adb_check()

    run_config = {
        "device_label": args.device or hw_name,
        "hw_name": hw_name,
        "serial": serial,
        "physical": args.physical,
        "emulator_cores": args.cores,
        "emulator_ram_mb": args.ram,
        "cpu_policy": args.cpu_policy,
        "power_mode": args.power_mode,
        "remote_host": _remote_host,
        "geny_device": args.geny_device,
        "timestamp": datetime.now().isoformat(),
        "test_message": TEST_MESSAGE,
        "runs": [],
    }

    label = run_config["device_label"]
    settings_str = ""
    if not args.physical:
        parts = []
        if args.cores:
            parts.append(f"{args.cores}cores")
        if args.ram:
            parts.append(f"{args.ram}MB")
        if args.cpu_policy:
            parts.append(args.cpu_policy)
        if args.power_mode:
            parts.append(args.power_mode)
        if parts:
            settings_str = " (" + ", ".join(parts) + ")"

    # Track Genymotion device for cleanup
    geny_device_started = None

    print(f"\n{'='*60}")
    print(f"  Lip Sync Benchmark: {label}{settings_str}")
    print(f"  Runs: {args.runs}")
    if _remote_host:
        print(f"  Remote: {_remote_host}")
    if args.geny_device:
        print(f"  Genymotion device: {args.geny_device}")
    print(f"{'='*60}")

    # Start Genymotion device if specified
    if args.geny_device and _remote_host:
        # Check if already running
        devices = geny_list_devices()
        running = any(d["name"] == args.geny_device and d["state"] == "On" for d in devices)
        if not running:
            if not geny_start_device(args.geny_device):
                print("ERROR: Failed to start Genymotion device.")
                sys.exit(1)
            geny_device_started = args.geny_device
            time.sleep(5)  # Extra wait for device to fully boot
        else:
            print(f"  Genymotion device '{args.geny_device}' already running")

    # Apply CPU throttling via taskpolicy on remote Mac
    throttle_applied = False
    if _remote_host and args.cpu_policy == "efficiency":
        throttle_applied = apply_taskpolicy(_remote_host)

    # Bring app to foreground (don't force-stop — preserves Metro connection)
    print("\n  Bringing app to foreground...")
    launch_app()

    # Determine log source
    metro_log = None
    if _remote_host:
        metro_log = find_metro_log_file()
        if metro_log:
            print(f"  Log source: Metro stdout ({metro_log})")
        else:
            print(f"  Log source: adb logcat via SSH")

    # Start log monitor
    monitor = LogMonitor(metro_log_file=metro_log)
    monitor.start()

    try:
        # Wait for app to reach home screen
        print("  Waiting for home screen...", end="", flush=True)
        time.sleep(5)
        print(" ok")

        for run_num in range(1, args.runs + 1):
            sentences = run_single_benchmark(monitor, config, run_num, args.runs)
            if sentences:
                run_config["runs"].append({
                    "run": run_num,
                    "sentences": sentences,
                })
                for i, s in enumerate(sentences):
                    ms_f = s.get("ms_per_frame", "?")
                    pipe = s.get("pipeline_total_ms", "?")
                    frames = s.get("frames_generated", "?")
                    print(f"    Sentence {i+1}: {ms_f} ms/frame, "
                          f"{frames} frames, pipeline {pipe}ms")
            else:
                print(f"    Run {run_num} failed, skipping")

            if run_num < args.runs:
                time.sleep(2)

    finally:
        monitor.stop()
        # Remove CPU throttling (restarts emulator to clear sticky QoS)
        if throttle_applied:
            remove_taskpolicy(_remote_host, geny_device=args.geny_device)

    # Compute averages
    all_sentences = []
    for run in run_config["runs"]:
        all_sentences.extend(run["sentences"])

    if all_sentences:
        avg_ms = sum(s.get("ms_per_frame", 0) for s in all_sentences) / len(all_sentences)
        run_config["avg_ms_per_frame"] = round(avg_ms, 1)

        short = [s for s in all_sentences if s.get("frames_generated", 0) < 15]
        long_ = [s for s in all_sentences if s.get("frames_generated", 0) >= 15]

        if short:
            run_config["avg_ms_per_frame_short"] = round(
                sum(s["ms_per_frame"] for s in short) / len(short), 1
            )
        if long_:
            run_config["avg_ms_per_frame_long"] = round(
                sum(s["ms_per_frame"] for s in long_) / len(long_), 1
            )

    # Save results
    safe_label = re.sub(r"[^\w\-]", "_", label)
    ts = datetime.now().strftime("%Y%m%d_%H%M%S")
    result_file = RESULTS_DIR / f"bench_{safe_label}_{ts}.json"
    with open(result_file, "w", encoding="utf-8") as f:
        json.dump(run_config, f, indent=2, ensure_ascii=False)
    print(f"\n  Results saved to: {result_file}")

    # Print summary
    print(f"\n{'='*60}")
    print(f"  SUMMARY: {label}{settings_str}")
    print(f"{'='*60}")
    if "avg_ms_per_frame" in run_config:
        print(f"  Overall avg:     {run_config['avg_ms_per_frame']} ms/frame")
    if "avg_ms_per_frame_short" in run_config:
        print(f"  Short sentences: {run_config['avg_ms_per_frame_short']} ms/frame")
    if "avg_ms_per_frame_long" in run_config:
        print(f"  Long sentences:  {run_config['avg_ms_per_frame_long']} ms/frame")
    print(f"  Successful runs: {len(run_config['runs'])}/{args.runs}")
    print()

    return run_config


# =============================================================================
# Chart generation
# =============================================================================


def generate_chart():
    """Generate comparison chart from all saved benchmark results."""
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        import numpy as np
    except ImportError:
        print("ERROR: matplotlib and numpy required. Install with:")
        print("  pip install matplotlib numpy")
        sys.exit(1)

    if not RESULTS_DIR.exists():
        print("No benchmark results found. Run benchmarks first.")
        return

    result_files = sorted(RESULTS_DIR.glob("bench_*.json"))
    if not result_files:
        print("No benchmark results found. Run benchmarks first.")
        return

    results = []
    for f in result_files:
        with open(f, encoding="utf-8") as fh:
            results.append(json.load(fh))

    print(f"  Loaded {len(results)} benchmark result(s)")

    # Build chart data
    labels = []
    short_times = []
    long_times = []

    for r in results:
        label = r.get("device_label", "Unknown")
        parts = []
        if not r.get("physical"):
            if r.get("emulator_cores"):
                parts.append(f"{r['emulator_cores']}C")
            if r.get("emulator_ram_mb"):
                parts.append(f"{r['emulator_ram_mb']}MB")
            if r.get("cpu_policy"):
                parts.append(r["cpu_policy"][:4].upper())
            if r.get("power_mode"):
                parts.append(r["power_mode"][:3].upper())
        else:
            parts.append("physical")

        if parts:
            label += f"\n({', '.join(parts)})"

        labels.append(label)
        short_times.append(r.get("avg_ms_per_frame_short", 0))
        long_times.append(r.get("avg_ms_per_frame_long", 0))

    # Create figure
    fig, axes = plt.subplots(2, 1, figsize=(max(10, len(labels) * 2), 12))

    # --- Chart 1: ms/frame comparison ---
    ax1 = axes[0]
    x = np.arange(len(labels))
    bar_width = 0.35

    bars1 = ax1.bar(x - bar_width / 2, short_times, bar_width,
                    label="Short sentence (~8 frames)", color="#4A90D9", alpha=0.9)
    bars2 = ax1.bar(x + bar_width / 2, long_times, bar_width,
                    label="Long sentence (~30 frames)", color="#D94A4A", alpha=0.9)

    ax1.set_ylabel("ms / frame", fontsize=12)
    ax1.set_title("Lip Sync Frame Generation Performance", fontsize=14, fontweight="bold")
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=9)
    ax1.legend(fontsize=10)
    ax1.grid(axis="y", alpha=0.3)

    for bars in [bars1, bars2]:
        for bar in bars:
            h = bar.get_height()
            if h > 0:
                ax1.annotate(f"{h:.0f}",
                             xy=(bar.get_x() + bar.get_width() / 2, h),
                             xytext=(0, 3), textcoords="offset points",
                             ha="center", va="bottom", fontsize=8)

    # --- Chart 2: Pipeline breakdown ---
    ax2 = axes[1]
    preprocess, tflite, postprocess, mel = [], [], [], []

    for r in results:
        all_s = []
        for run in r.get("runs", []):
            all_s.extend(run.get("sentences", []))
        if all_s:
            preprocess.append(np.mean([s.get("preprocess_ms", 0) for s in all_s]))
            tflite.append(np.mean([s.get("tflite_ms", 0) for s in all_s]))
            postprocess.append(np.mean([s.get("postprocess_ms", 0) for s in all_s]))
            mel.append(np.mean([s.get("mel_time_ms", 0) for s in all_s]))
        else:
            preprocess.append(0)
            tflite.append(0)
            postprocess.append(0)
            mel.append(0)

    ax2.bar(x, mel, 0.5, label="Mel spectrogram", color="#66BB6A")
    ax2.bar(x, preprocess, 0.5, bottom=mel, label="Preprocess", color="#FFA726")
    ax2.bar(x, tflite, 0.5,
            bottom=[m + p for m, p in zip(mel, preprocess)],
            label="TFLite inference", color="#EF5350")
    ax2.bar(x, postprocess, 0.5,
            bottom=[m + p + t for m, p, t in zip(mel, preprocess, tflite)],
            label="Postprocess", color="#42A5F5")

    ax2.set_ylabel("Total time (ms)", fontsize=12)
    ax2.set_title("Average Pipeline Breakdown (All Sentences)", fontsize=14, fontweight="bold")
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, fontsize=9)
    ax2.legend(fontsize=10)
    ax2.grid(axis="y", alpha=0.3)

    plt.tight_layout()

    chart_path = RESULTS_DIR / "benchmark_chart.png"
    plt.savefig(chart_path, dpi=150, bbox_inches="tight")
    print(f"  Chart saved to: {chart_path}")

    # Summary table
    print(f"\n  {'Device':<30} {'Short':>10} {'Long':>10} {'Avg':>10}")
    print(f"  {'-'*30} {'-'*10} {'-'*10} {'-'*10}")
    for r in results:
        label = r.get("device_label", "Unknown")
        s = r.get("avg_ms_per_frame_short", 0)
        l = r.get("avg_ms_per_frame_long", 0)
        a = r.get("avg_ms_per_frame", 0)
        print(f"  {label:<30} {s:>8.1f}ms {l:>8.1f}ms {a:>8.1f}ms")


# =============================================================================
# Main
# =============================================================================


def main():
    parser = argparse.ArgumentParser(
        description="Lip Sync Performance Benchmark",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  # Setup (one-time):
  %(prog)s --remote PCMac --setup-ssh
  %(prog)s --remote PCMac --setup-keyboard
  %(prog)s --remote PCMac --calibrate

  # List Genymotion devices:
  %(prog)s --remote PCMac --list-devices

  # Benchmark Genymotion device on Mac (auto-starts, auto-throttles):
  %(prog)s --remote PCMac --geny-device "Google Pixel 9" \\
      --device "Pixel 9 (E-cores)" --cpu-policy efficiency --runs 3

  # Benchmark without CPU throttling:
  %(prog)s --remote PCMac --geny-device "Google Pixel 9" \\
      --device "Pixel 9 (P-cores)" --runs 3

  # Benchmark local physical phone:
  %(prog)s --device "Galaxy S22" --physical --runs 3

  # Generate chart:
  %(prog)s --chart
        """,
    )

    # Mode
    parser.add_argument("--calibrate", action="store_true",
                        help="Run interactive tap coordinate calibration")
    parser.add_argument("--chart", action="store_true",
                        help="Generate comparison chart from saved results")
    parser.add_argument("--setup-keyboard", action="store_true",
                        help="Install ADBKeyboard for Japanese text input")
    parser.add_argument("--setup-ssh", action="store_true",
                        help="Set up passwordless SSH to the remote Mac")
    parser.add_argument("--list-devices", action="store_true",
                        help="List available Genymotion devices on remote Mac")

    # Remote mode
    parser.add_argument("--remote", type=str, metavar="HOST",
                        help="SSH host for remote adb (e.g., PCMac)")

    # Genymotion
    parser.add_argument("--geny-device", type=str, metavar="NAME",
                        help="Genymotion device name to start/use (e.g., 'Google Pixel 9')")

    # Benchmark config
    parser.add_argument("--device", type=str,
                        help="Device/config label for the report")
    parser.add_argument("--physical", action="store_true",
                        help="Flag: testing on a physical device (not emulator)")
    parser.add_argument("--cores", type=int,
                        help="Number of emulator CPU cores")
    parser.add_argument("--ram", type=int,
                        help="Emulator RAM in MB")
    parser.add_argument("--cpu-policy", choices=["performance", "efficiency"],
                        help="Mac taskpolicy CPU core type (auto-applies via SSH)")
    parser.add_argument("--power-mode", choices=["normal", "low"],
                        help="Mac power mode (label only)")
    parser.add_argument("--runs", type=int, default=3,
                        help="Number of test iterations (default: 3)")

    args = parser.parse_args()

    # Set remote host globally
    if args.remote:
        set_remote_host(args.remote)

    if args.setup_ssh:
        if not args.remote:
            print("ERROR: --setup-ssh requires --remote HOST")
            sys.exit(1)
        setup_ssh(args.remote)
        return

    if args.list_devices:
        if not args.remote:
            print("ERROR: --list-devices requires --remote HOST")
            sys.exit(1)
        devices = geny_list_devices()
        if devices:
            print(f"\n  Genymotion devices on {args.remote}:")
            for d in devices:
                print(f"    [{d['state']:>3}] {d['name']}")
        else:
            print("  No devices found.")
        return

    if args.setup_keyboard:
        adb_check()
        setup_adbkeyboard()
        return

    if args.calibrate:
        adb_check()
        calibrate()
        return

    if args.chart:
        generate_chart()
        return

    # Default: run benchmark
    if not args.device and not args.physical:
        parser.print_help()
        print("\nERROR: Specify --device name, or use --calibrate / --chart")
        sys.exit(1)

    run_benchmark(args)

    # Auto-generate chart after benchmark
    print("\n  Generating comparison chart...")
    generate_chart()


if __name__ == "__main__":
    main()
