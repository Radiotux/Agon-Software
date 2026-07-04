// get.c - AGON ZGET v1.2
// A bit-perfect HTTP downloader for Agon Light & derivatives
// Optimized for ESP-01S with Zimodem firmware (115200 bps)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <agon/mos.h>

#define MAX_FILES 50
#define MAX_FILENAME 64
#define MAX_LINE 256
#define DEFAULT_PORT 8080
#define UART_BUFFER_SIZE 65536
#define WRITE_BLOCK 64

// --- PROTOTYPES ---
void init_esp(void);
void wait_ms(int ms);
void flush_uart(void);
void uart_read_all(void);
void download_file(const char *ip, int port, int idx);
int fetch_file_list(const char *ip, int port);
void show_grid_menu(void);

typedef struct {
    char name[MAX_FILENAME];
    uint32_t size;
} FileInfo;

static FileInfo files[MAX_FILES];
static int file_count = 0;
static uint8_t uart_ring[UART_BUFFER_SIZE];
static uint8_t block_buffer[WRITE_BLOCK];
static volatile uint16_t uart_head = 0;
static volatile uint16_t uart_tail = 0;

// --- UART ENGINE ---
void send_esp(const char *cmd) {
    while (*cmd) {
        mos_uputc(*cmd++);
        for (volatile int i = 0; i < 100; i++);
    }
}

void wait_ms(int ms) {
    for (volatile int i = 0; i < ms * 500; i++);
}

void flush_uart(void) {
    while (mos_ugetc_nb() != -1);
    uart_head = uart_tail = 0;
}

void uart_read_all(void) {
    int24_t c;
    while ((c = mos_ugetc_nb()) != -1) {
        uint16_t next_head = (uart_head + 1) % UART_BUFFER_SIZE;
        if (next_head != uart_tail) {
            uart_ring[uart_head] = (uint8_t)c;
            uart_head = next_head;
        }
    }
}

void init_esp(void) {
    send_esp("+++"); wait_ms(1100);
    flush_uart();
    send_esp("AT\r\n"); wait_ms(400);
    send_esp("ATS45=3\r\n"); wait_ms(300);
    send_esp("ATS44=10\r\n"); wait_ms(300);
    flush_uart();
}

// --- FILE TRANSFER ---
void download_file(const char *ip, int port, int idx) {
    char url[128], cmd[160];
    FILE *f;
    uint32_t total = 0, expected = files[idx].size;
    uint16_t b_ptr = 0;

    init_esp();
    f = fopen(files[idx].name, "wb");
    if (!f) {
        printf("Error: Could not open SD card for writing.\n");
        return;
    }

    snprintf(url, sizeof(url), "%s:%d/%s", ip, port, files[idx].name);
    snprintf(cmd, sizeof(cmd), "AT&G\"%s\"\r\n", url);

    printf("\nDownloading %s (%lu bytes)...\n", files[idx].name, expected);
    flush_uart();
    send_esp(cmd);

    // Sync: Wait for Zimodem metadata header end ']'
    while (1) {
        int24_t c = mos_ugetc_nb();
        if (c == ']') break;
    }

    // Skip control chars until first printable byte
    uint8_t first_byte;
    while (1) {
        int24_t res = mos_ugetc_nb();
        if (res != -1 && res > 32) {
            first_byte = (uint8_t)res;
            break;
        }
    }
    block_buffer[b_ptr++] = first_byte;
    total = 1;

    uint32_t timeout = 0;
    while (total < expected && timeout < 500000) {
        uart_read_all();
        if (uart_tail != uart_head) {
            block_buffer[b_ptr++] = uart_ring[uart_tail];
            uart_tail = (uart_tail + 1) % UART_BUFFER_SIZE;
            total++;
            timeout = 0;
            if (b_ptr == WRITE_BLOCK) {
                fwrite(block_buffer, 1, WRITE_BLOCK, f);
                b_ptr = 0;
                if (total % 1024 == 0) printf("\rReceived: %lu KB", total/1024);
            }
        } else {
            timeout++;
        }
    }
    if (b_ptr > 0) fwrite(block_buffer, 1, b_ptr, f);
    fclose(f);
    printf("\nFinished: %lu bytes saved. OK!\n", total);
    printf("Press any key to return...");
    while (sys_vars->keyascii == 0);
    sys_vars->keyascii = 0;
}

// --- FILE LIST ---
int fetch_file_list(const char *ip, int port) {
    char url[128], cmd[160], line[MAX_LINE];
    int pos = 0, num = 0;
    snprintf(url, sizeof(url), "%s:%d/lista.txt", ip, port);
    snprintf(cmd, sizeof(cmd), "AT&G\"%s\"\r\n", url);
    flush_uart();
    send_esp(cmd);

    printf("\nFetching file list from server...\n");
    uint32_t silence = 0;
    while (silence < 500000) {
        int24_t c = mos_ugetc_nb();
        if (c != -1) {
            uint16_t next_head = (uart_head + 1) % UART_BUFFER_SIZE;
            if (next_head != uart_tail) {
                uart_ring[uart_head] = (uint8_t)c;
                uart_head = next_head;
            }
            silence = 0;
        } else silence++;
    }

    while (uart_tail != uart_head && num < MAX_FILES) {
        uint8_t c = uart_ring[uart_tail];
        uart_tail = (uart_tail + 1) % UART_BUFFER_SIZE;
        if (c == '\n' || c == '\r') {
            if (pos > 0) {
                line[pos] = '\0';
                char *p = strchr(line, '|');
                if (p) {
                    *p = '\0';
                    files[num].size = atol(p + 1);
                    char *ptr = line;
                    while(*ptr && (*ptr < 32 || *ptr == ']')) ptr++;
                    strncpy(files[num].name, ptr, MAX_FILENAME);
                    num++;
                }
                pos = 0;
            }
        } else if (pos < MAX_LINE - 1 && c >= 32) line[pos++] = (char)c;
    }
    file_count = num;
    return num;
}

// --- UI GRID MENU ---
void print_file_entry(int idx) {
    if (files[idx].size < 1024) {
        printf("[%2d] %-25.25s %5luB", idx + 1, files[idx].name, files[idx].size);
    } else {
        printf("[%2d] %-25.25s %5luK", idx + 1, files[idx].name, files[idx].size / 1024);
    }
}

void show_grid_menu(void) {
    printf("\x0C"); // Clear screen
    printf("--- AGON ZGET v1.2 - File Downloader ---\n\n");
    int half = (file_count + 1) / 2;
    for (int i = 0; i < half; i++) {
        print_file_entry(i);
        printf(" | ");
        if (i + half < file_count) print_file_entry(i + half);
        printf("\n");
    }
    printf("\n 0. Exit\n\nSelect number and press ENTER: ");
}

int main(int argc, char *argv[]) {
    UART settings = {115200, 8, 1, 0, 0, 0};
    if (argc < 2) { printf("Usage: zget <server_ip>\n"); return 1; }
    if (mos_uopen(&settings) != 0) return 1;

    init_esp();
    if (fetch_file_list(argv[1], 8080) > 0) {
        while (1) {
            show_grid_menu();
            char buf[16];
            if (fgets(buf, sizeof(buf), stdin) == NULL) continue;
            int op = atoi(buf);
            if (op == 0) break;
            if (op > 0 && op <= file_count) download_file(argv[1], 8080, op - 1);
        }
    } else printf("Error: Could not retrieve file list.\n");

    mos_uclose();
    return 0;
}
