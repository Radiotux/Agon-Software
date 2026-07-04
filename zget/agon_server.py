import os
import http.server
import socketserver
import socket

# Configuration
PORT = 8080

def generate_file_list():
    """Generates the lista.txt file with filename|size format."""
    ignore_list = ['lista.txt', 'agon_server.py']
    print("Scanning directory and generating lista.txt...")

    with open("lista.txt", "w") as f:
        for filename in os.listdir('.'):
            if os.path.isfile(filename) and filename not in ignore_list:
                size = os.path.getsize(filename)
                f.write(f"{filename}|{size}\n")
                print(f" -> Added: {filename} ({size} bytes)")

class AgonHandler(http.server.SimpleHTTPRequestHandler):
    """Forces HTTP 1.0 to ensure clean connection closure for ESP-01S."""
    protocol_version = "HTTP/1.0"

if __name__ == "__main__":
    generate_file_list()

    try:
        with socketserver.TCPServer(("", PORT), AgonHandler) as httpd:
            hostname = socket.gethostname()
            try:
                ip_address = socket.gethostbyname(hostname)
            except:
                ip_address = "your_local_ip"

            print(f"\n--- AGON ZGET V1.2 SERVER ACTIVE ---")
            print(f"Server IP: {ip_address}")
            print(f"Server Port: {PORT}")
            print("-" * 30)
            print("Ready to serve files. Press Ctrl+C to stop.")
            httpd.serve_forever()
    except OSError:
        print(f"Error: Port {PORT} is already in use.")
    except KeyboardInterrupt:
        print("\nServer stopped by user.")
