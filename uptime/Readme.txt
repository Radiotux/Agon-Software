======================================================================
         Linux-style Uptime Command for Agon Light / Agon MOS
======================================================================

Description:
------------
This program is a C port of the classic Linux 'uptime' command designed
specifically for the Agon Light microcomputer. It queries the system's
Real Time Clock (RTC) via Agon MOS API calls to calculate and print
the total days, hours, minutes, and seconds that the system has been active.

Prerequisites:
--------------
CRITICAL REQUIREMENT: This utility saves its raw startup timestamp to
the text file "/Mos/uptime.txt". Therefore, you must ensure that a
directory named "Mos" (case-insensitive on FAT32 filesystems but matching
standard structure) exists at the root of your SD card. If the directory
"/Mos" is missing, the program will fail to initialize.

Usage:
------
* uptime -s
  Initializes the tracking service by fetching the current RTC values
  and saving them as the baseline timestamp in /Mos/uptime.txt.

* uptime
  Reads the baseline timestamp from the file, fetches the current RTC
  time, performs a 32-bit linear seconds computation, and displays
  the elapsed runtime on the console.

* uptime -c
  Clears the tracking history by safely deleting /Mos/uptime.txt.

Automated Startup Configuration:
--------------------------------
To make tracking seamless, it is highly recommended to automate the
initialization flag during system boot.

Depending on your Agon OS setup, append the initialization command
to your startup script:

1. For standard Agon MOS environments:
   Open the "!boot.obey" or "autoexec.txt" file located at the root of your SD card
   using any text editor and add this line at the bottom:

   uptime -s

2. For BBC BASIC / Obey boot script environments:
   If your setup utilizes alternative startup structures like
   "!boot.obey", open the file and add the command prefixed with
   the star token if required:

   *uptime -s

Once configured, your Agon Light will silently log its power-on time
at every boot, allowing you to check your active uptime at any point
simply by typing 'uptime'.
======================================================================
