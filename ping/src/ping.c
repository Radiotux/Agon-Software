#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <agon/mos.h>

#define BUFFER_SIZE 128
#define TOTAL_PINGS 4
const uint16_t fallback_ports[] = {80, 22, 443, 445, 139};
#define TOTAL_PORTS (sizeof(fallback_ports) / sizeof(fallback_ports[0]))

int resolve_local_host(const char *alias, char output_ip[BUFFER_SIZE]) {
    if (strchr(alias, '.') != NULL) {
        return 0;
    }

    FILE *file = fopen("/Mos/hosts", "r");
    if (!file) return 0;

    char line[BUFFER_SIZE];
    while (fgets(line, BUFFER_SIZE, file)) {
        char ip[BUFFER_SIZE], current_alias[BUFFER_SIZE];
        if (sscanf(line, "%s %s", ip, current_alias) == 2) {
            if (strcmp(current_alias, alias) == 0) {
                fclose(file);
                strncpy(output_ip, ip, BUFFER_SIZE - 1);
                output_ip[BUFFER_SIZE - 1] = '\0';
                return 1;
            }
        }
    }
    fclose(file);
    return 0;
}

void send_esp(const char * cmd) {
    while (*cmd) { mos_uputc(*cmd++); for (volatile int i = 0; i < 100; i++); }
}
void wait_ms(int ms) { for (volatile int i = 0; i < ms * 500; i++); }
void flush_uart(void) { while (mos_ugetc_nb() != -1); }

int scan_serial_response(volatile uint8_t * sv, uint32_t timeout_ms) {
    uint32_t start_ms = *(volatile uint32_t *)(sv + 0x00);
    int s_conn = 0, s_clsd = 0, s_err = 0, s_fail = 0;
    while ((*(volatile uint32_t *)(sv + 0x00) - start_ms) < timeout_ms) {
        int c = mos_ugetc_nb();
        if (c >= 0) {
            if (c == "CONNECT"[s_conn]) { s_conn++; if (s_conn == 7) return 1; } else s_conn = (c == 'C') ? 1 : 0;
            if (c == "CLOSED"[s_clsd]) { s_clsd++; if (s_clsd == 6) return 1; } else s_clsd = (c == 'C') ? 1 : 0;
            if (c == "ERROR"[s_err]) { s_err++; if (s_err == 5) return 0; } else s_err = (c == 'E') ? 1 : 0;
            if (c == "Fail"[s_fail]) { s_fail++; if (s_fail == 4) return 0; } else s_fail = (c == 'F') ? 1 : 0;
        }
        for (volatile int i = 0; i < 30; i++);
    }
    return 0;
}

int scan_init_ok(volatile uint8_t * sv, uint32_t timeout_ms) {
    uint32_t start_ms = *(volatile uint32_t *)(sv + 0x00);
    int s_ok = 0;
    while ((*(volatile uint32_t *)(sv + 0x00) - start_ms) < timeout_ms) {
        int c = mos_ugetc_nb();
        if (c >= 0) { if (c == "OK"[s_ok]) { s_ok++; if (s_ok == 2) return 1; } else s_ok = (c == 'O') ? 1 : 0; }
        for (volatile int i = 0; i < 30; i++);
    }
    return 0;
}

int init_esp(volatile uint8_t * sv) {
    send_esp("+++"); wait_ms(400); flush_uart();
    send_esp("AT\r\n"); if (!scan_init_ok(sv, 1500)) return 0; flush_uart();
    send_esp("ATE0\r\n"); wait_ms(100);
    send_esp("AT+CIPMUX=0\r\n"); wait_ms(100);
    send_esp("AT+CIPMODE=0\r\n"); wait_ms(100); flush_uart();
    return 1;
}

int main(int argc, char * argv[]) {
    char host[BUFFER_SIZE]; char cmd[BUFFER_SIZE]; UART settings;
    int packets_sent = 0, packets_received = 0;
    uint32_t total_time = 0, min_time = 9999, max_time = 0;

    if (argc < 2) { printf("Usage: ping <host_or_ip>\n"); return 0; }

    char target[BUFFER_SIZE];
    strncpy(target, argv[1], sizeof(target) - 1); target[sizeof(target) - 1] = '\0';

    char resolved_ip[BUFFER_SIZE];
    if (resolve_local_host(target, resolved_ip)) {
        strncpy(host, resolved_ip, sizeof(host) - 1);
    } else {
        strncpy(host, target, sizeof(host) - 1);
    }
    host[sizeof(host) - 1] = '\0';

    int ttl_value = 64;
    if (strncmp(host, "192.", 4) == 0 || strncmp(host, "10.", 3) == 0 || strncmp(host, "172.", 4) == 0) {
        ttl_value = 128;
    }

    volatile uint8_t *sv = (volatile uint8_t *)mos_sysvars();
    settings.baudRate = 115200; settings.dataBits = 8; settings.stopBits = 1; settings.parity = 0;
    settings.flowcontrol = 0; settings.eir = 0;

    if (mos_uopen(&settings) != 0) { printf("Error: UART1 locked.\n"); return 0; }
    if (!init_esp(sv)) { flush_uart(); mos_uclose(); printf("Error: ESP module not responding.\n"); return 0; }

    printf("PING %s with native network emulation:\n", host);

    for (int p = 0; p < TOTAL_PINGS; p++) {
        packets_sent++; int success = 0; uint32_t elapsed = 0;
        for (int i = 0; i < TOTAL_PORTS; i++) {
            send_esp("AT+CIPCLOSE\r\n"); flush_uart();
            snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%d", host, fallback_ports[i]);
            uint32_t start_tick = *(volatile uint32_t *)(sv + 0x00);
            send_esp(cmd); send_esp("\r\n");

            if (scan_serial_response(sv, 1500)) {
                uint32_t end_tick = *(volatile uint32_t *)(sv + 0x00);
                elapsed = end_tick - start_tick; success = 1; break;
            }
        }

        if (success) {
            packets_received++; total_time += elapsed;
            if (elapsed < min_time) min_time = elapsed; if (elapsed > max_time) max_time = elapsed;
            printf("64 bytes from %s: seq=%d time=%dms TTL=%d\n", host, p + 1, (int)elapsed, ttl_value);
        } else {
            printf("Request timeout for seq %d\n", p + 1);
        }
        send_esp("AT+CIPCLOSE\r\n"); wait_ms(800); flush_uart();
    }

    mos_uclose();

    int packet_loss = ((packets_sent - packets_received) * 100) / packets_sent;
    printf("\n--- %s ping statistics ---\n", host);
    printf("%d packets transmitted, %d received, %d%% packet loss, time %dms\n",
           packets_sent, packets_received, packet_loss, (int)total_time);

    if (packets_received > 0) {
        uint32_t avg_time = total_time / packets_received;
        printf("rtt min/avg/max = %d/%d/%d ms\n", (int)min_time, (int)avg_time, (int)max_time);
    }
    return 0;
}
