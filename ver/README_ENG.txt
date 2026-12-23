# ver — System & MOS Version Utility for Agon Light

*[Leer en español](README.es.md)*

**`ver`** is a lightweight command-line utility for **Agon Light** (and compatible eZ80/VDP systems running MOS) inspired by the classic MS-DOS `VER` command. Because boot messages scroll past quickly on startup, `ver` lets users check the exact running **MOS firmware version and codename**, verify **VDP communication status**, and inspect the **active video mode, resolution, and system clock** at any time from the MOS prompt.

---

## Features

* **Exact MOS Version & Codename Detection:** Dynamically extracts the platform name, major/minor/patch version numbers, and firmware codename (e.g., `Agon Platform MOS Version 3.0.2 (Arthur)`) directly from MOS Flash memory without hardcoded version strings.
* **VDP Online Verification:** Sends a VDU General Poll (`VDU 23, 0, &80`) to confirm active two-way communication with the VDP.
* **Active Display & System Status:** Displays the current VDP screen mode, pixel resolution, color depth, text grid dimensions (`cols x rows`), and MOS 3.x system date/time (`Sys$Date`, `Sys$Year`, `Sys$Time`).
* **Extended Diagnostics (`-v`):** Optionally reports the current working directory (`Current$Dir`), RTC status, and keyboard repeat delay/rate.

---

## Installation

1. Copy `bin/ver.bin` into the `/mos/` (or `/bin/`) directory on your Agon Light SD card.
2. Run `ver` from the MOS prompt or invoke it from BBC BASIC using `*ver`.

*(To build from source, compile `src/ver.c` using the [Agondev](https://github.com) toolchain via `make`.)*

---

## Usage & Options

```text
ver [options]
```

| Option | Alias | Description |
| :--- | :--- | :--- |
| `-v` | `-a` | Show extended system details (current directory, RTC status, keyboard timings). |
| `-h` | `--help` | Display usage help message. |

### Example Output
```text
*ver
MOS:    Agon Platform MOS Version 3.0.2 (Arthur)
VDP:    Agon VDP (Online)
Screen: Mode 27 (640x256, 64 colours, 80x32 chars)
Date:   Wed,23 Dec 2026, 17:25:47
```

*(Note: Due to Agon's hardware architecture, the VDP firmware prints its version banner directly on boot before MOS takes control and does not expose its version string to the eZ80 afterward. To read the VDP startup version banner at boot, hold **Left-Shift** while powering on or pressing Reset.)*

---

## License

Distributed under the **MIT License** (see `LICENCE.txt`).
