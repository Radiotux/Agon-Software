ver — System, MOS Version & VDP API Probe Utility for Agon Light

ver is a lightweight command-line utility for Agon Light (and compatible eZ80/VDP systems running MOS) inspired by the classic MS-DOS VER command. Because boot messages scroll past quickly on startup, ver lets users check the exact running MOS firmware version and codename, probe the VDP API capability tier, and inspect the active video mode, resolution, and system clock at any time from the MOS prompt.


Features

• Exact MOS Version & Codename Detection: Dynamically extracts the platform name, major/minor/patch version numbers, and firmware codename (e.g., Agon Platform MOS Version 3.0.2 (Arthur)) directly from MOS Flash memory without hardcoded version strings.
• VDP API Tier Probing: Probes VDU protocol features (0x80 General Poll, 0x94 Palette Read, 0x94 128 Logical Colour Resolve, and 0x93 Graphics Char Read) via vdp_pflags and scrpixelIndex to identify the installed VDP generation (Quark VDP 1.03/1.04, Console8 VDP 2.4.x–2.6.x, Console8 VDP 2.7.x, or Console8 / Agon Platform VDP 2.8.0+).
• Active Display & System Status: Displays the current VDP screen mode, pixel resolution, color depth, text grid dimensions (cols x rows), and MOS 3.x system date/time (Sys$Date, Sys$Year, Sys$Time).
• Extended Diagnostics (-v): Optionally reports the current working directory (Current$Dir), RTC status, and keyboard repeat delay/rate.

Installation

1. Copy bin/ver.bin into the /bin directory on your Agon Light SD card.
2. Run ver from the MOS prompt or invoke it from BBC BASIC using *ver.
(To build from source, compile src/ver.c using the Agondev toolchain via make.)

Usage & Options

ver [options]

Option	Alias	Description
-v
	-a	Show extended system details (current directory, RTC status, keyboard timings).
-h
	--help	Display usage help message.


Example Output

*ver
MOS:    Agon Platform MOS Version 3.0.2 (Arthur)
VDP:    Agon VDP 2.8.0+ (Console8 / Agon Platform)
Screen: Mode 27 (640x256, 64 colours, 80x32 chars)
Date:   Wed,23 Dec 2026, 21:26:26

(Note: Because the VDP serial protocol does not return a raw firmware version string to the eZ80 after boot, ver detects the VDP API capability tier via VDU command probing. To read the full VDP startup banner at boot, hold Left-Shift while powering on or pressing Reset.)

License

Distributed under the MIT License (see LICENSE.txt).
