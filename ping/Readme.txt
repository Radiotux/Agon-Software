# Ping 2.1 for Agon Light - Asynchronous PING Command with Static Host Resolution
### Developed under AgonDev v0.22 Toolchain

This utility provides a professional, fully-featured `ping` command emulation for the
Agon Light 2 microcomputer operating under Agon MOS. Since the standard AT firmware of
the ESP-01S/ESP8266 WiFi module does not expose the native ICMP network protocol, this
software implements an ingenious **Cascading Multi-Port Asynchronous Handshake** over
TCP to discover host existence with precise millisecond metrics.

## Key Features

* **ICMP Emulation via TCP Cascading:** Sequentially polls common network ports (80,
22, 443, 445, 139). A host is discovered alive if it accepts the handshake (`CONNECT`)
or actively rejects it (`CLOSED`).
* **Fast Static Host Resolution:** Parses a local lookup table to map alphanumeric aliases
to IPv4 addresses before opening the UART lines.
* **Smart TTL Emulation:** Dynamically assigns `TTL=128` for internal private class networks
(192.x, 10.x, 172.x) and `TTL=64` for public WAN internet servers.
* **Asynchronous UART Safety:** Built on a single-character fetch loop (`mos_ugetc_nb`) with
hard-coded pacing delays to fully prevent serial buffer overflows without physical flow control
(No RTS/CTS).
* **Linux-Standard Output Compliance:** Displays response bytes, exact sequence mapping (`seq`),
precise packet-loss calculations, and traditional Round-Trip Time (`rtt min/avg/max`) statistics.

---

## Static Resolution Setup (The `hosts` File)

To use alphanumeric names instead of raw IP addresses, you must create a flat configuration file
on your MicroSD card.

1. Create a directory named `Mos` in the root of your SD card if it doesn't exist.
2. Inside `/Mos`, create a plain text file named exactly `hosts` (no file extension).
3. Populate the file using the standard Unix format: **`[IP_ADDRESS] [TAB or SPACE] [ALIAS]`**.

### Example `/Mos/hosts` Content:

192.168.0.1      router1
192.168.0.3      server1
192.168.0.12     laptop
```
*Note: The name resolution mechanism is strictly **case-sensitive**. Ensure the alias queried in
the console matches the file case exactly.*

---

## How to Use

Load the compiled binary into your /BIN execution path and invoke it from the command line interface:

### 1. Ping using a Static Local Alias:

*ping server1
```
*Output:*

PING 192.168.0.3 with native network emulation:
64 bytes from 192.168.0.3: seq=1 time=2ms TTL=128
64 bytes from 192.168.0.3: seq=2 time=0ms TTL=128
64 bytes from 192.168.0.3: seq=3 time=0ms TTL=128
64 bytes from 192.168.0.3: seq=4 time=2ms TTL=128

--- 192.168.0.3 ping statistics ---
4 packets transmitted, 4 received, 0% packet loss, time 4ms
rtt min/avg/max = 0/1/2 ms
```

### 2. Ping using a Direct Public Internet Domain:

*ping www.google.cl
```
*The engine instantly detects the dot identifier (`.`), bypasses the MicroSD physical I/O to achieve zero
hardware latency, boots the ESP-01S at 115200 bps, and dynamically forces an Internet-class TTL:*

PING www.google.cl with native network emulation:
64 bytes from www.google.cl: seq=1 time=2ms TTL=64
...
```

---

## Compilation

Compile natively inside your Linux environment (such as Kubuntu) using the AgonDev Clang toolchain:
```bash
make clean
make
```
Ensure your target `src/main.c` is clean of implicit formatting line breaks and compiles with 0 errors and 0 warnings.

## License and Freedom of Use ##

This software is released as completely free and open-source software under the terms of the **MIT License**.

You are entirely free to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of this software
for any purpose, without any commercial restrictions, credits, or licensing fees.

The software is provided "as is", without warranty of any kind. Enjoy your coding and hacking journey on the Agon Light platform!
