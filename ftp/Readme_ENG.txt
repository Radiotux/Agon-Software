# FTP Client for Agon Light / Console8

An interactive command-line FTP client for the **Agon** platform (MOS), built with `agondev` and designed to work seamlessly with **ESP-01S / ESP-12S** Wi-Fi modules (Espressif AT firmware 1.7.x) as well as **Fab Agon Emulator** (`--uart1-esp8266`).

## Features

- **No Hardware Flow Control Required:** Uses passive TCP reception (`AT+CIPRECVMODE=1`) and multiplexed links (`AT+CIPMUX=1`), making it 100% compatible with the **ESP-01S** (TX/RX only, no RTS/CTS pins) at 115200 bps without losing binary bytes.
- **Passive Mode (`PASV`):** Works behind NAT/routers without opening listening ports on the ESP module.
- **Binary Transfers (`TYPE I`):** Safe transfer of executables (`.bin`), images (`.bmp`), and archives with real-time byte counter and KB/s speed reporting.
- **Interactive Shell:** Browse both remote and local SD card directories, download (`get`), and upload (`put`) files in a single session.

## Requirements

- **Hardware:** Agon Light / Agon Console8 with an ESP-01S or ESP-12S module running Espressif AT firmware `1.7.x` connected to UART1 (already connected to a Wi-Fi access point).
- **Emulator:** `fab-agon-emulator` (`v2.0.0-beta2` or newer) launched with `--uart1-esp8266`.
- **Toolchain (for building from source):** `agondev` (`v0.24` or newer).

## Usage

Copy `ftp.bin` to your SD card (for example inside `/bin/` so it can be run from any directory using `*ftp`).

### Syntax

```text
*ftp <host[:port]> [port]
```

### Examples

```text
*ftp 192.168.0.100
*ftp 192.168.0.100:2121
*ftp 192.168.0.100 2121
```

If no port is specified, port `21` is used by default. When prompted for `Username`, press **Enter** to log in as `anonymous`.

### Interactive Commands

| Command | Description |
| :--- | :--- |
| `ls [path]` / `dir` | List files and folders in the current remote directory |
| `lls` / `ldir` | List files and folders in the current local SD card directory |
| `cd <dir>` | Change remote directory (`cd ..` to go up one level) |
| `pwd` | Print current remote working directory |
| `lcd <dir>` | Change local SD card working directory |
| `get <file>` | Download a remote file to the current SD card directory |
| `put <file>` | Upload a local file from the SD card to the current remote directory |
| `help` / `?` | Show available commands |
| `quit` / `bye` | Close the FTP session and return to MOS |

## Quick Local Server Setup (Testing / LAN File Sharing)

You can run a lightweight FTP server on Linux, macOS, or Windows using Python (`pyftpdlib`) to transfer files to and from your Agon over Wi-Fi:

```bash
pip install pyftpdlib
python3 -m pyftpdlib -w -p 2121
```
*(Omit `-w` for read-only access).*

## Current Limitations & Notes

- **Plain FTP Only (No FTPS / SFTP):** Standard ESP-01S AT `1.7.x` firmware does not support TLS/SSL encryption on FTP data channels, so the server must allow unencrypted FTP connections.
- **Passive Mode (`PASV`) Only:** Active mode (`PORT`) is not implemented.
- **Single-File Transfers:** `get` and `put` operate on one file at a time (wildcards such as `mget` / `mput` are not yet supported).
- **Direct Overwrite:** `get` and `put` overwrite existing destination files without prompting for confirmation.
- **Single-Packet Greeting / Multi-line Banners:** Servers with very long multi-line welcome banners (`220-...`) split across multiple TCP packets may leave trailing banner lines in the control buffer on initial connect.
- **Pre-configured Wi-Fi:** Assumes the ESP module is already associated with your Wi-Fi network (e.g., configured via `netman` or saved in ESP flash with `AT+CWJAP`).

## Building from Source

```bash
make clean && make
```
