# vbmp — BMP Viewer & VDP Bitmap Buffer Loader for Agon Light

*[Leer en español](README.es.md)*

**`vbmp`** is an enhanced version of the **`bmpb`** command-line utility for **Agon Light** (and compatible eZ80/VDP systems running MOS), Originally created by **HeathenUK** [https://github.com/HeathenUK](https://github.com/HeathenUK). It reads Windows `.bmp` images directly from the SD card, converts them on the fly to the VDP native 64-color **`RGBA2222`** format, and either displays them centered on screen or loads them into VDP bitmap buffers for use in BBC BASIC or C programs.

---

## Credits & Origin

* **Original utility (`bmpb`):** Created by **HeathenUK** [https://github.com/HeathenUK](https://github.com/HeathenUK) and contributors from the **Agon Community**.
* **Enhanced version (`vbmp`):** Updated with extended BMP header support, memory leak fixes, VDP buffer cleanup, and improved CLI ergonomics.

---

## Key Improvements over `bmpb`
Key Improvements (Additions)

• Bayer 4×4 Ordered Dithering (-d / -dither): Fast integer-only 4×4 Bayer ordered dithering on the eZ80 to smooth color gradients and photographs when quantizing to the VDP's 64-color RGBA2222 palette.
• Direct .rgba2222 File Export (-o / -out): Exports raw, headerless RGBA2222 pixel data directly to the SD card (without needing to load into VDP RAM unless -s or -b is also specified), ready for instant loading in BBC BASIC or C programs.

Usage Table (New Rows)

| -dither | -d | Enable fast 4×4 Bayer ordered dithering during RGBA2222 conversion. |
| -out <path> | -o | Export raw RGBA2222 bitmap data directly to a file on the SD card. |

Additional Examples


5. Quick Viewer with Bayer 4×4 Dithering

vbmp photo.bmp -d
Displays photo.bmp centered on screen with 4×4 ordered dithering enabled and waits for a keypress.

6. Export a Dithered .rgba2222 File for Use in Your Own Programs

vbmp photo.bmp -d -o photo.rgba2222

Converts photo.bmp with 4×4 Bayer dithering and writes the raw RGBA2222 bytes straight to photo.rgba2222 on the SD card without consuming VDP buffer memory.

* **Extended BMP Compatibility:** Supports 8-bit indexed, 24-bit RGB, and 32-bit RGBA `.bmp` files, including modern **DIB V4/V5 headers (108 / 124 bytes)** and `BI_BITFIELDS` compression (`3` / `6`) exported by editors such as GIMP or Photoshop.
* **Memory Leak Fixes (eZ80 RAM):** Properly frees dynamically allocated header buffers (`free(main_header)`) across all execution paths.
* **VDP Buffer Management & 16-bit IDs:** Clears buffer `0` upon exiting quick-viewer mode to free VDP heap memory for subsequent large images (e.g., `640x256`), and upgrades tilesheet splitting indices from `uint8_t` to `uint16_t` to prevent overflows on buffer IDs above `255`.
* **Cleaner Quick-Viewer Mode:** Clears the screen (`vdp_cls()`) before rendering, centers the image automatically, hides the cursor, waits for a single keypress, and restores the screen on exit.
* **Flexible CLI Syntax:** Automatically detects the input filename even when `-f` / `-file` is omitted alongside other flags (e.g., `vbmp image.bmp -s -b 2`).
* **Video Mode Switching:** Adds `-mode <n>` (`-m <n>`) to set the VDP screen mode before drawing.

---

## Installation

1. Copy `vbmp.bin` into the `/mos/` directory on your Agon Light SD card.
2. Run `vbmp` from the MOS prompt or invoke it from BBC BASIC using `*vbmp`.

*(Note: To build from source, compile `src/vbmp.c` using the [Agondev](https://github.com) toolchain via `make`.)*

---

## Usage & Options

```text
vbmp <file.bmp> [options]
```

| Option         | Alias| Description |
| :------------- | :--- | :---------- |
| `-file <path>` | `-f` | Path to the `.bmp` file (optional if passed as an unnamed argument). |
| `-buffer <id>` | `-b` | Target VDP buffer ID (default: `0`). |
| `-show`        | `-s` | Draw the bitmap on screen after loading into the buffer (keeps screen content). |
| `-mode <n>`    | `-m` | Set VDP video mode (`VDU 22, n`) before drawing. |
| `-x <pos>`     | —    | Horizontal X coordinate for drawing (centered if omitted with `-show`). |
| `-y <pos>`     | —    | Vertical Y coordinate for drawing (centered if omitted with `-show`). |
| `-cols <n>`    | `-c` | Split the image horizontally into `n` columns (for spritesheets/tilesheets). |
| `-rows <n>`    | `-r` | Split the image vertically into `n` rows (for spritesheets/tilesheets). |
| `-info    `    | `-i` | Display BMP dimensions, bit depth, compression, and color masks without loading. |

> **Supported BMP formats:** Uncompressed (`BI_RGB = 0`) 8-bit, 24-bit, or 32-bit BMPs, and `BI_BITFIELDS` (`3` / `6`) 24-bit or 32-bit BMPs. 16-bit and RLE-compressed BMPs are not supported.

---

## Examples

### 1. Quick Image Viewer (Centered, Waits for Keypress)
```text
vbmp diagram.bmp
```
Loads `diagram.bmp` into buffer `0`, clears the screen, draws the image centered, waits for a single keypress, and clears both the screen and buffer `0` upon exit.

### 2. Inspect BMP Header & Color Masks
```text
vbmp photo.bmp -i
```
Prints resolution, bit depth, DIB header size, and RGBA bitmasks without modifying the screen or VDP buffers.

### 3. Draw an Image Without Clearing the Prompt
```text
vbmp diagram.bmp -s -b 1 -x 0 -y 0
```
Loads `diagram.bmp` into VDP buffer `1` and draws it at `(0, 0)` while leaving it visible on screen.

### 4. Load a Spritesheet into Consecutive Buffers (BBC BASIC)
```basic
*vbmp tiles.bmp -b 10 -c 4 -r 2
```
Loads `tiles.bmp` and splits it into **8 individual bitmaps** (4 columns × 2 rows) assigned to VDP buffers `10` through `17`, ready to be selected with `VDU 23, 27, &20, id;` and drawn with `VDU 23, 27, 3, x; y;`.

