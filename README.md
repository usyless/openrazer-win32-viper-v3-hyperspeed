# openrazer-win32-viper-v3-hyperspeed (`v3-hyperspeed.exe`)

A minimal, pure Win32 C++23 utility for configuring a **Razer Viper V3 HyperSpeed** (`1532:00B8`) on Windows 11 without installing Razer Synapse.

Based on the USB HID protocol reverse-engineered by [OpenRazer](https://github.com/openrazer/openrazer) and the user-space Windows HID approach from [openrazer-win](https://github.com/Ar4ikov/openrazer-win).

## Features

- **Polling Rate:** `125 Hz`, `500 Hz`, or `1000 Hz`.
- **DPI Adjustment:** `100–30000` DPI (linked X/Y or independent X/Y), quick presets, and up to 5 onboard DPI stages synced directly to the mouse (`0x04 / 0x06`).
- **Button Assignment:**
  - `Middle Click`, `Side Back (X1)`, `Side Forward (X2)` via a conditional low-level mouse hook (`WH_MOUSE_LL`, only installed when at least one of those buttons is remapped).
  - `DPI Button (Top)` via **Driver Mode (`0x03`)**, allowing software DPI stage cycling, mouse button remaps, or keyboard/media shortcuts.
- **Auto-Restore:** Re-applies your saved `data\settings.json` on launch, USB plug/replug (`WM_DEVICECHANGE`), and sleep/wake (`WM_POWERBROADCAST`).
- **Tiny Footprint:** Pure Win32 controls + system tray service + one-shot CLI (no Direct2D/Electron/Synapse bloat).

## Usage

### GUI / System Tray

Run `v3-hyperspeed.exe`:

- Opens the Win32 settings window (respects Windows 11 dark/light mode).
- Closing or clicking **Hide to Tray** keeps it running in the notification area with quick submenus for **Polling Rate**, **DPI Preset**, **Re-apply Settings**, and **Launch on Windows Startup**.
- Settings are saved next to the executable in `data\settings.json`.

### CLI (One-Shot / Scripting)

```text
v3-hyperspeed.exe                 Start tray service and open settings window
v3-hyperspeed.exe --tray          Start silently in system tray
v3-hyperspeed.exe --show          Open settings window on running instance
v3-hyperspeed.exe --quit          Quit running tray instance
v3-hyperspeed.exe --status        Query and print current mouse status, then exit
v3-hyperspeed.exe --apply         Apply saved data\settings.json once, then exit
v3-hyperspeed.exe --poll <hz>     Set polling rate (125 | 500 | 1000), save & exit
v3-hyperspeed.exe --dpi <x> [y]   Set DPI (100..30000), save & exit
v3-hyperspeed.exe --startup <on|off> Enable or disable launch on Windows startup
```

## Building

Requires CMake 3.31+, Ninja, and MSVC (C++23). Run from a Windows Developer Command Prompt or via `build.bat`:

```bat
build.bat
```

Outputs:
- `build\bin\v3-hyperspeed.exe`
- `build\bin\v3-hyperspeed-tests.exe`

Run offline unit tests:

```bat
ctest --test-dir build --output-on-failure
```
