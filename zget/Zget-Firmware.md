Agon zget. A program to transfer files via Wi-Fi to the Agon from any PC running an HTTP server. 
This program works with the Zimodem 4.0.2 firmware ([https://github.com/bozimmerman/Zimodem/releases/tag/4.0.2]
(https://github.com/bozimmerman/Zimodem/releases/tag/4.0.2)) loaded onto an ESP-01S (ESP8266) or similar compatible 
device. The zget.bin binary must be copied to the /bin directory and its usage is: zget ip.of.your.server. 
This server should contain up to 50 files to share, which can be located in any folder. Once you have the files in 
that folder, run the Python script, which will start the server and automatically generate a list of the files being 
shared. The Python script, the get.bin binary, the program source code, and the corresponding documentation are all 
contained in the same compressed file.

Important note: You must manually configure your ESP-01/S (ESP8266) to a baud rate of 115200 bps beforehand for the 
Zget software to work correctly (Zimodem defaults to 9600 bps).
