/*
 * Title:       ver - Display MOS version, VDP status and system info on Agon Light
 * Author:      Roberto Alex Figueroa (Radiotux)
 * License:     zlib License
 */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <agon/mos.h>
#include <agon/vdp.h>

static bool try_read_sysvar(char *name, char *out_buf, size_t max_len) {
    char *actual = NULL;
    int len = (int)(max_len - 1);
    uint8_t type = 3;

    if (mos_readvarval(name, out_buf, &actual, &len, &type) == 0 && len > 0) {
        if (actual != NULL && strcasecmp(actual, name) != 0) {
            return false;
        }
        out_buf[len] = '\0';
        return true;
    }
    return false;
}

static void print_mos_version(void) {
    volatile const uint8_t *rom = (volatile const uint8_t *)0x000040;
    const uint24_t end = 0x01FFF0 - 0x000040;

    for (uint24_t i = 0; i < end; i++) {
        if (rom[i] == ' ' && rom[i+1] == 'M' && rom[i+2] == 'O' && rom[i+3] == 'S' &&
            rom[i+4] == ' ' && rom[i+5] == 'V' && rom[i+6] == 'e' && rom[i+7] == 'r' &&
            rom[i+8] == 's' && rom[i+9] == 'i' && rom[i+10] == 'o' && rom[i+11] == 'n' &&
            rom[i+12] == ' ' && rom[i+13] == '\0') {

            uint24_t ver_str_addr = 0x000040 + i;
        const char *codename  = (const char *)&rom[i + 14];

        const char *platform = "Agon Platform";
        if (i >= 16 && rom[i - 14] == 'A' && rom[i - 13] == 'g') {
            platform = (const char *)&rom[i - 14];
        }

        uint8_t b0 = ver_str_addr & 0xFF;
        uint8_t b1 = (ver_str_addr >> 8) & 0xFF;
        uint8_t b2 = (ver_str_addr >> 16) & 0xFF;

        uint8_t nums[5] = {0, 0, 0, 0, 0};
        uint8_t found = 0;

        for (uint24_t c = 0; c < end - 96; c++) {
            if (rom[c] == 0x01 && rom[c+1] == b0 && rom[c+2] == b1 && rom[c+3] == b2) {
                for (uint24_t k = c + 4; k < c + 96 && found < 5; k++) {
                    if (rom[k] == 0x01 && rom[k+1] < 32 && rom[k+2] == 0x00 && rom[k+3] == 0x00) {
                        nums[found++] = rom[k+1];
                        k += 3;
                    }
                }
                break;
            }
        }

        if (found == 5) {
            printf("MOS:    %s MOS Version %u.%u.%u (%s)\r\n",
                   platform, nums[1], nums[2], nums[4], codename);
            return;
        }

        printf("MOS:    %s MOS Version (%s)\r\n", platform, codename);
        return;
            }
    }

    printf("MOS:    Agon MOS\r\n");
}

int main(int argc, char *argv[]) {
    volatile SYSVAR *sv = sys_vars;
    bool verbose = false;

    if (argc > 1) {
        if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-?") == 0) {
            printf("Usage: ver [options]\r\n");
            printf("  -v, -a    Show extended info (current dir, RTC, keyboard timings)\r\n");
            printf("  -h        Show this help message\r\n");
            return 0;
        }
        if (strcmp(argv[1], "-v") == 0 || strcmp(argv[1], "-a") == 0) {
            verbose = true;
        }
    }

    char date_buf[32], time_buf[32], year_buf[16];

    print_mos_version();

    uint8_t *sys_raw = (uint8_t *)sv;
    sys_raw[sysvar_gp] = 0;
    putch(23);
    putch(0);
    putch(0x80);
    putch(0xAA);
    for (volatile uint32_t t = 0; t < 30000; t++) {
        if (sys_raw[sysvar_gp] == 0xAA) break;
    }

    printf("VDP:    %s\r\n", (sys_raw[sysvar_gp] == 0xAA) ? "Agon VDP (Online)" : "Agon VDP");
    printf("Screen: Mode %u (%ux%u, %u colours, %ux%u chars)\r\n",
           sv->scrMode, sv->scrWidth, sv->scrHeight, sv->scrColours, sv->scrCols, sv->scrRows);

    if (try_read_sysvar("Sys$Date", date_buf, sizeof(date_buf)) &&
        try_read_sysvar("Sys$Year", year_buf, sizeof(year_buf)) &&
        try_read_sysvar("Sys$Time", time_buf, sizeof(time_buf))) {
        printf("Date:   %s %s, %s\r\n", date_buf, year_buf, time_buf);
        }

        if (verbose) {
            if (try_read_sysvar("Current$Dir", date_buf, sizeof(date_buf))) {
                printf("Dir:    %s\r\n", date_buf);
            }
            printf("RTC:    %s\r\n", sv->rtcEnable ? "Enabled" : "Disabled");
            printf("Kbd:    Delay %u ms, Rate %u ms\r\n", sv->keydelay, sv->keyrate);
        }

        return 0;
}
