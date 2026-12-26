#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <agon/mos.h>

#define RX_BUF_SIZE 2048
#define DATA_CHUNK  1024

static char rx_buf[RX_BUF_SIZE];
static uint8_t data_buf[DATA_CHUNK];

/* --- UART1 Physical Layer (115200 8N1, no hardware flow control) --- */

static void send_esp(const char *cmd) {
    while (*cmd) {
        mos_uputc((uint8_t)*cmd++);
        for (volatile int i = 0; i < 100; i++);
    }
}

static void wait_ms(int ms) {
    for (volatile int i = 0; i < ms * 500; i++);
}

static void flush_uart(void) {
    while (mos_ugetc_nb() != -1);
}

static int uart1_getc_timeout(volatile uint8_t *sv, uint32_t timeout_ms) {
    uint32_t start_ms = *(volatile uint32_t *)(sv + 0x00);

    while ((*(volatile uint32_t *)(sv + 0x00) - start_ms) < timeout_ms) {
        int c = mos_ugetc_nb();
        if (c >= 0) return c;
        for (volatile int i = 0; i < 30; i++);
    }
    return -1;
}

static bool at_cmd(volatile uint8_t *sv, const char *cmd, const char *expect, uint32_t timeout_ms) {
    int idx = 0;
    memset(rx_buf, 0, sizeof(rx_buf));

    if (cmd && *cmd) {
        send_esp(cmd);
        send_esp("\r\n");
    }

    while (idx < RX_BUF_SIZE - 1) {
        int c = uart1_getc_timeout(sv, timeout_ms);
        if (c < 0) break;
        rx_buf[idx++] = (char)c;
        rx_buf[idx] = '\0';

        if (strstr(rx_buf, expect)) return true;
        if (strstr(rx_buf, "\r\nERROR\r\n")) return false;
        if (strstr(rx_buf, "FAIL")) return false;
    }
    return false;
}

static bool init_esp(volatile uint8_t *sv) {
    send_esp("+++");
    wait_ms(400);
    flush_uart();

    if (!at_cmd(sv, "AT", "OK", 1500)) return false;
    flush_uart();

    if (!at_cmd(sv, "ATE0", "OK", 1000)) return false;
    if (!at_cmd(sv, "AT+CIPMUX=1", "OK", 1000)) return false;
    if (!at_cmd(sv, "AT+CIPRECVMODE=1", "OK", 1000)) return false;
    flush_uart();
    return true;
}

/* --- Passive TCP Primitives --- */

static bool tcp_send(volatile uint8_t *sv, int link, const uint8_t *data, int len) {
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d,%d", link, len);
    if (!at_cmd(sv, cmd, "> ", 1500)) return false;

    for (int i = 0; i < len; i++) {
        mos_uputc(data[i]);
        for (volatile int d = 0; d < 80; d++);
    }
    return at_cmd(sv, NULL, "SEND OK", 3000);
}

static bool tcp_send_str(volatile uint8_t *sv, int link, const char *s) {
    return tcp_send(sv, link, (const uint8_t *)s, (int)strlen(s));
}

static int tcp_pull_data(volatile uint8_t *sv, int link, uint8_t *dst, int max_len) {
    char cmd[32];
    int c, n = 0;

    snprintf(cmd, sizeof(cmd), "AT+CIPRECVDATA=%d,%d", link, max_len);
    send_esp(cmd);
    send_esp("\r\n");

    const char *hdr = "+CIPRECVDATA";
    int hpos = 0;
    char early[24];
    int eidx = 0;

    while (hpos < 12) {
        c = uart1_getc_timeout(sv, 300);
        if (c < 0) return 0;

        if (eidx < 23) {
            early[eidx++] = (char)c;
            early[eidx] = '\0';
            if (strstr(early, "\r\nOK\r\n") || strstr(early, "ERROR")) {
                return 0;
            }
        }

        if (c == hdr[hpos]) {
            hpos++;
        } else {
            hpos = (c == hdr[0]) ? 1 : 0;
        }
    }

    c = uart1_getc_timeout(sv, 200);
    if (c != ',' && c != ':') return -1;

    while ((c = uart1_getc_timeout(sv, 200)) >= 0 && c != ':' && c != ',') {
        if (c >= '0' && c <= '9') {
            n = n * 10 + (c - '0');
        }
    }
    if (c != ':' && c != ',') return -1;

    for (int i = 0; i < n; i++) {
        c = uart1_getc_timeout(sv, 400);
        if (c < 0) return -1;
        dst[i] = (uint8_t)c;
    }

    at_cmd(sv, NULL, "OK", 300);
    return n;
}

static int wait_ipd_and_read(volatile uint8_t *sv, int link, uint8_t *dst, int max_len, uint32_t timeout_ms) {
    char tag[16];
    snprintf(tag, sizeof(tag), "+IPD,%d,", link);
    int tag_len = (int)strlen(tag);
    int pos = 0;
    uint32_t start_ms = *(volatile uint32_t *)(sv + 0x00);

    while ((*(volatile uint32_t *)(sv + 0x00) - start_ms) < timeout_ms) {
        int c = mos_ugetc_nb();
        if (c >= 0) {
            if (c == tag[pos]) {
                pos++;
                if (pos == tag_len) {
                    int avail = 0;
                    while ((c = uart1_getc_timeout(sv, 200)) >= 0 && c >= '0' && c <= '9') {
                        avail = avail * 10 + (c - '0');
                    }
                    while (c >= 0 && c != '\n') {
                        c = uart1_getc_timeout(sv, 200);
                    }
                    int to_read = (avail > 0 && avail < max_len) ? avail : max_len;
                    return tcp_pull_data(sv, link, dst, to_read);
                }
            } else {
                pos = (c == tag[0]) ? 1 : 0;
            }
        }
        for (volatile int i = 0; i < 30; i++);
    }
    return 0;
}

/* --- FTP Protocol Helpers --- */

static int ftp_read_reply(volatile uint8_t *sv, char *out, int max_len, bool show) {
    int n = wait_ipd_and_read(sv, 0, (uint8_t *)out, max_len - 1, 5000);
    if (n > 0) {
        out[n] = '\0';
        if (show) printf("%s", out);
        return atoi(out);
    }
    printf("Timeout waiting for FTP server reply.\n");
    return -1;
}

static bool parse_pasv(const char *reply, char *ip_out, size_t ip_size, uint16_t *port_out) {
    int h1, h2, h3, h4, p1, p2;
    const char *p = strchr(reply, '(');
    if (!p) return false;
    if (sscanf(p + 1, "%d,%d,%d,%d,%d,%d", &h1, &h2, &h3, &h4, &p1, &p2) != 6) {
        return false;
    }
    snprintf(ip_out, ip_size, "%d.%d.%d.%d", h1, h2, h3, h4);
    *port_out = (uint16_t)((p1 << 8) | p2);
    return true;
}

static bool ftp_open_data(volatile uint8_t *sv) {
    char line[256];
    char data_ip[32];
    uint16_t data_port;

    at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
    flush_uart();

    if (!tcp_send_str(sv, 0, "PASV\r\n")) return false;
    if (ftp_read_reply(sv, line, sizeof(line), false) != 227) {
        printf("PASV error: %s\n", line);
        return false;
    }
    if (!parse_pasv(line, data_ip, sizeof(data_ip), &data_port)) {
        printf("Error parsing PASV response.\n");
        return false;
    }

    snprintf(line, sizeof(line), "AT+CIPSTART=1,\"TCP\",\"%s\",%u", data_ip, data_port);
    if (!at_cmd(sv, line, "OK", 3000)) {
        printf("Error opening data channel (%s:%u).\n", data_ip, data_port);
        return false;
    }
    return true;
}
/* Query pending bytes on Link 0 (control) and Link 1 (data) */
static void get_links_pending(volatile uint8_t *sv, int *l0_out, int *l1_out) {
    int l0 = 0, l1 = 0;
    *l0_out = 0;
    *l1_out = 0;
    if (!at_cmd(sv, "AT+CIPRECVLEN?", "OK", 400)) return;
    const char *p = strstr(rx_buf, "+CIPRECVLEN:");
    if (!p) return;
    if (sscanf(p + 12, "%d,%d", &l0, &l1) >= 2) {
        *l0_out = l0;
        *l1_out = l1;
    }
}

/* --- User Commands (ls and get) --- */

static void do_ls(volatile uint8_t *sv, const char *arg) {
    char cmd[256];
    char line[256] = {0};

    if (!ftp_open_data(sv)) return;

    if (arg && *arg) {
        snprintf(cmd, sizeof(cmd), "LIST %s\r\n", arg);
    } else {
        snprintf(cmd, sizeof(cmd), "LIST\r\n");
    }

    if (!tcp_send_str(sv, 0, cmd)) return;
    wait_ms(150);
    flush_uart();

    int n0 = tcp_pull_data(sv, 0, (uint8_t *)line, sizeof(line) - 1);
    if (n0 > 0) {
        line[n0] = '\0';
        int code = atoi(line);
        if (code != 125 && code != 150) {
            printf("%s", line);
            at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
            return;
        }
    }

    bool got_226 = (strstr(line, "226") != NULL);
    uint32_t last_rx_ms = *(volatile uint32_t *)(sv + 0x00);

    while (1) {
        flush_uart();
        int l0 = 0, l1 = 0;
        get_links_pending(sv, &l0, &l1);

        if (l1 > 0) {
            int to_read = (l1 > DATA_CHUNK - 1) ? (DATA_CHUNK - 1) : l1;
            int n = tcp_pull_data(sv, 1, data_buf, to_read);
            if (n > 0) {
                data_buf[n] = '\0';
                printf("%s", (char *)data_buf);
                last_rx_ms = *(volatile uint32_t *)(sv + 0x00);
                continue;
            }
        }

        if (l1 < 0 || (l1 == 0 && (l0 > 0 || got_226))) break;

        if ((*(volatile uint32_t *)(sv + 0x00) - last_rx_ms) > 5000) {
            printf("\nWarning: timeout waiting for directory listing.\n");
            break;
        }

        wait_ms(15);
    }

    at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
    if (!got_226) {
        for (int tries = 0; tries < 20; tries++) {
            wait_ms(30);
            flush_uart();
            n0 = tcp_pull_data(sv, 0, (uint8_t *)line, sizeof(line) - 1);
            if (n0 > 0) {
                line[n0] = '\0';
                break;
            }
        }
    }
}


static void do_get(volatile uint8_t *sv, const char *filename) {
    char cmd[256];
    char line[256];

    if (!filename || !*filename) {
        printf("Usage: get <filename>\n");
        return;
    }

    const char *local_name = strrchr(filename, '/');
    local_name = local_name ? (local_name + 1) : filename;

    tcp_send_str(sv, 0, "TYPE I\r\n");
    ftp_read_reply(sv, line, sizeof(line), false);

    if (!ftp_open_data(sv)) return;

    snprintf(cmd, sizeof(cmd), "RETR %s\r\n", filename);
    if (!tcp_send_str(sv, 0, cmd)) return;

    int code = ftp_read_reply(sv, line, sizeof(line), true);
    if (code != 125 && code != 150) {
        at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
        return;
    }

    bool got_226 = (strstr(line, "226") != NULL);

    uint8_t fh = mos_fopen(local_name, FA_WRITE | FA_CREATE_ALWAYS);
    if (!fh) {
        printf("Error creating '%s' on SD card.\n", local_name);
        at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
        return;
    }

    uint32_t t_start = *(volatile uint32_t *)(sv + 0x00);
    uint32_t last_rx_ms = t_start;
    uint32_t total_bytes = 0;

    while (1) {
        flush_uart();
        int l0 = 0, l1 = 0;
        get_links_pending(sv, &l0, &l1);

        if (l1 > 0) {
            int to_read = (l1 > DATA_CHUNK) ? DATA_CHUNK : l1;
            int n = tcp_pull_data(sv, 1, data_buf, to_read);
            if (n > 0) {
                mos_fwrite(fh, (char *)data_buf, n);
                total_bytes += (uint32_t)n;
                last_rx_ms = *(volatile uint32_t *)(sv + 0x00);
                printf("\rReceived: %lu bytes", (unsigned long)total_bytes);
                continue;
            }
        }

        if (l1 < 0 || (l1 == 0 && l0 > 0)) break;

        if ((*(volatile uint32_t *)(sv + 0x00) - last_rx_ms) > 8000) {
            printf("\nWarning: network timeout waiting for data.");
            break;
        }

        wait_ms(15);
    }

    mos_fclose(fh);
    at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);

    uint32_t elapsed_ms = *(volatile uint32_t *)(sv + 0x00) - t_start;
    if (elapsed_ms == 0) elapsed_ms = 1;
    float kbps = ((float)total_bytes / 1024.0f) / ((float)elapsed_ms / 1000.0f);

    printf("\nSaved '%s': %lu bytes (%.2f KB/s)\n",
           local_name, (unsigned long)total_bytes, kbps);

    if (!got_226) {
        for (int tries = 0; tries < 20; tries++) {
            wait_ms(40);
            flush_uart();
            int n0 = tcp_pull_data(sv, 0, (uint8_t *)line, sizeof(line) - 1);
            if (n0 > 0) {
                line[n0] = '\0';
                printf("%s", line);
                break;
            }
        }
    }
}
static void do_put(volatile uint8_t *sv, const char *filename) {
    char cmd[256];
    char line[256];

    if (!filename || !*filename) {
        printf("Usage: put <filename>\n");
        return;
    }

    uint8_t fh = mos_fopen(filename, FA_READ);
    if (!fh) {
        printf("Error opening '%s' on SD card.\n", filename);
        return;
    }

    const char *remote_name = strrchr(filename, '/');
    remote_name = remote_name ? (remote_name + 1) : filename;

    tcp_send_str(sv, 0, "TYPE I\r\n");
    ftp_read_reply(sv, line, sizeof(line), false);

    if (!ftp_open_data(sv)) {
        mos_fclose(fh);
        return;
    }

    snprintf(cmd, sizeof(cmd), "STOR %s\r\n", remote_name);
    if (!tcp_send_str(sv, 0, cmd)) {
        mos_fclose(fh);
        return;
    }

    int code = ftp_read_reply(sv, line, sizeof(line), true);
    if (code != 125 && code != 150) {
        mos_fclose(fh);
        at_cmd(sv, "AT+CIPCLOSE=1", "OK", 300);
        return;
    }

    uint32_t t_start = *(volatile uint32_t *)(sv + 0x00);
    uint32_t total_bytes = 0;

    while (!mos_feof(fh)) {
        uint24_t n = mos_fread(fh, (char *)data_buf, DATA_CHUNK);
        if (n == 0) break;
        if (!tcp_send(sv, 1, data_buf, (int)n)) {
            printf("\nError sending data block.\n");
            break;
        }
        total_bytes += (uint32_t)n;
        printf("\rSent: %lu bytes", (unsigned long)total_bytes);
    }

    mos_fclose(fh);
    at_cmd(sv, "AT+CIPCLOSE=1", "OK", 800);

    uint32_t elapsed_ms = *(volatile uint32_t *)(sv + 0x00) - t_start;
    if (elapsed_ms == 0) elapsed_ms = 1;
    float kbps = ((float)total_bytes / 1024.0f) / ((float)elapsed_ms / 1000.0f);

    printf("\nUploaded '%s': %lu bytes (%.2f KB/s)\n",
           remote_name, (unsigned long)total_bytes, kbps);

    for (int tries = 0; tries < 25; tries++) {
        wait_ms(40);
        flush_uart();
        int n0 = tcp_pull_data(sv, 0, (uint8_t *)line, sizeof(line) - 1);
        if (n0 > 0) {
            line[n0] = '\0';
            printf("%s", line);
            break;
        }
    }
}

static void read_input_line(char *buf, size_t max_len) {
    if (fgets(buf, (int)max_len, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n' || buf[len - 1] == ' ')) {
        buf[--len] = '\0';
    }
}

static void print_help(void) {
    printf("Commands:\n");
    printf("  ls [path]      - List remote directory\n");
    printf("  lls            - List local SD card directory\n");
    printf("  cd <dir>       - Change remote directory (cd .. to go up)\n");
    printf("  pwd            - Show current remote directory\n");
    printf("  lcd <dir>      - Change local SD card directory\n");
    printf("  get <file>     - Download file to SD card\n");
    printf("  put <file>     - Upload file from SD card\n");
    printf("  quit           - Disconnect and exit\n");
}

int main(int argc, char *argv[]) {
    char host[128];
    int port = 21;
    char line[256];
    char user[64];
    char pass[64];
    UART settings;

    if (argc < 2) {
        printf("Usage: ftp <host[:port]> [port]\n");
        printf("Example: ftp 127.0.0.1:2121\n");
        return 0;
    }

    strncpy(host, argv[1], sizeof(host) - 1);
    host[sizeof(host) - 1] = '\0';

    char *colon = strchr(host, ':');
    if (colon) {
        *colon = '\0';
        port = atoi(colon + 1);
    } else if (argc >= 3) {
        port = atoi(argv[2]);
    }

    volatile uint8_t *sv = (volatile uint8_t *)mos_sysvars();

    settings.baudRate = 115200;
    settings.dataBits = 8;
    settings.stopBits = 1;
    settings.parity = 0;
    settings.flowcontrol = 0;
    settings.eir = 0;

    if (mos_uopen(&settings) != 0) {
        printf("Error: UART1 is locked.\n");
        return 1;
    }

    printf("Initializing Wi-Fi module...\n");
    if (!init_esp(sv)) {
        flush_uart();
        mos_uclose();
        printf("Error: ESP module not responding.\n");
        return 1;
    }

    printf("Connecting to %s:%d...\n", host, port);
    snprintf(line, sizeof(line), "AT+CIPSTART=0,\"TCP\",\"%s\",%d", host, port);
    if (!at_cmd(sv, line, "0,CONNECT", 4000)) {
        printf("Error: Could not connect to %s:%d\n", host, port);
        mos_uclose();
        return 1;
    }

    if (ftp_read_reply(sv, line, sizeof(line), true) != 220) goto cleanup;

    printf("Username (Enter = anonymous): ");
    read_input_line(user, sizeof(user));
    if (user[0] == '\0') strcpy(user, "anonymous");

    snprintf(line, sizeof(line), "USER %s\r\n", user);
    if (!tcp_send_str(sv, 0, line)) goto cleanup;
    int code = ftp_read_reply(sv, line, sizeof(line), true);

    if (code == 331) {
        printf("Password: ");
        read_input_line(pass, sizeof(pass));
        if (pass[0] == '\0') strcpy(pass, "agon@local");

        snprintf(line, sizeof(line), "PASS %s\r\n", pass);
        if (!tcp_send_str(sv, 0, line)) goto cleanup;
        code = ftp_read_reply(sv, line, sizeof(line), true);
    }

    if (code != 230) {
        printf("Authentication failed.\n");
        goto cleanup;
    }

    tcp_send_str(sv, 0, "TYPE I\r\n");
    ftp_read_reply(sv, line, sizeof(line), false);

    print_help();
    while (1) {
        printf("ftp> ");
        read_input_line(line, sizeof(line));
        if (line[0] == '\0') continue;

        if (strcmp(line, "quit") == 0 || strcmp(line, "bye") == 0 || strcmp(line, "exit") == 0) {
            tcp_send_str(sv, 0, "QUIT\r\n");
            ftp_read_reply(sv, line, sizeof(line), true);
            break;
        } else if (strcmp(line, "help") == 0 || strcmp(line, "?") == 0) {
            print_help();
        } else if (strncmp(line, "ls", 2) == 0 && (line[2] == '\0' || line[2] == ' ')) {
            do_ls(sv, (line[2] == ' ') ? (line + 3) : NULL);
        } else if (strcmp(line, "dir") == 0) {
            do_ls(sv, NULL);
        } else if (strcmp(line, "lls") == 0 || strcmp(line, "ldir") == 0) {
            mos_oscli("dir", NULL, 0);
        } else if (strcmp(line, "pwd") == 0) {
            tcp_send_str(sv, 0, "PWD\r\n");
            ftp_read_reply(sv, line, sizeof(line), true);
        } else if (strncmp(line, "cd ", 3) == 0) {
            char cmd[256];
            snprintf(cmd, sizeof(cmd), "CWD %s\r\n", line + 3);
            tcp_send_str(sv, 0, cmd);
            ftp_read_reply(sv, line, sizeof(line), true);
        } else if (strncmp(line, "lcd ", 4) == 0) {
            if (mos_cd(line + 4) == 0) {
                printf("Local directory: %s\n", line + 4);
            } else {
                printf("Error changing local directory: %s\n", line + 4);
            }
        } else if (strncmp(line, "get ", 4) == 0) {
            do_get(sv, line + 4);
        } else if (strncmp(line, "put ", 4) == 0) {
            do_put(sv, line + 4);
        } else {
            printf("Unknown command. Type 'help'.\n");
        }
    }

    cleanup:
    at_cmd(sv, "AT+CIPCLOSE=5", "OK", 1000);
    flush_uart();
    mos_uclose();
    return 0;
}
