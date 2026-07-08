#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/mos.h>

#define FILENAME "/Mos/uptime.txt"

// Helper structure using standard integers to prevent fscanf issues
typedef struct {
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
} simple_time_t;

// Function to calculate days in a given month
int days_in_month(int month, int year) {
    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2) {
        if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))
            return 29;
    }
    return days[month - 1];
}

// Converts date and time into total approximate seconds since year 2000
uint32_t datetime_to_seconds(simple_time_t t) {
    uint32_t total_sec = 0;

    for (int y = 2000; y < t.year; y++) {
        total_sec += ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)) ? (366UL * 86400UL) : (365UL * 86400UL);
    }
    for (int m = 1; m < t.month; m++) {
        total_sec += (uint32_t)days_in_month(m, t.year) * 86400UL;
    }
    total_sec += (uint32_t)(t.day - 1) * 86400UL;
    total_sec += (uint32_t)t.hour * 3600UL;
    total_sec += (uint32_t)t.minute * 60UL;
    total_sec += t.second;

    return total_sec;
}

int main(int argc, char *argv[]) {
    char rtc_string[32];
    vdp_time_t time_data;
    FILE *file;

    if (argc > 1) {
        // PARAMETER -s: Save system startup time
        if (strcmp(argv[1], "-s") == 0) {
            mos_getrtc(rtc_string);
            if (rtc_string[0] != 0) {
                mos_unpackrtc(&time_data, 0);

                file = fopen(FILENAME, "w");
                if (file == NULL) {
                    printf("Error: Could not create the file at %s\n", FILENAME);
                    printf("Please verify that the /Mos directory exists on your SD card.\n");
                    return 1;
                }

                int y = time_data.year;
                if (y < 100) y += 2000;

                fprintf(file, "%d %d %d %d %d %d\n",
                        y, (int)time_data.month, (int)time_data.day,
                        (int)time_data.hour, (int)time_data.minute, (int)time_data.second);
                fclose(file);

                printf("Uptime initialized. Startup time saved successfully.\n");
            } else {
                printf("Error: RTC is not available to set startup time.\n");
            }
            return 0;
        }
        // PARAMETER -c: Delete historical log file
        else if (strcmp(argv[1], "-c") == 0) {
            if (remove(FILENAME) == 0) {
                printf("File %s removed successfully.\n", FILENAME);
            } else {
                printf("Notice: File did not exist or could not be removed.\n");
            }
            return 0;
        }
        else {
            printf("Usage:\n  uptime      - Display current system uptime\n  uptime -s   - Record system startup time\n  uptime -c   - Clear the uptime log\n");
            return 1;
        }
    }

    // RUN WITHOUT PARAMETERS: Calculate current uptime
    file = fopen(FILENAME, "r");
    if (file == NULL) {
        printf("Error: Uptime service is not initialized. Run 'uptime -s' first.\n");
        return 1;
    }

    simple_time_t start_time;
    if (fscanf(file, "%d %d %d %d %d %d",
        &start_time.year, &start_time.month, &start_time.day,
        &start_time.hour, &start_time.minute, &start_time.second) != 6) {
        printf("Error: The log file is corrupted.\n");
    fclose(file);
    return 1;
        }
        fclose(file);

        // Get current system time
        mos_getrtc(rtc_string);
        if (rtc_string[0] == 0) {
            printf("Error: Cannot read the current RTC.\n");
            return 1;
        }
        mos_unpackrtc(&time_data, 0);

        int cur_y = time_data.year;
        if (cur_y < 100) cur_y += 2000;

        simple_time_t current_time = {
            .year = cur_y,
            .month = time_data.month,
            .day = time_data.day,
            .hour = time_data.hour,
            .minute = time_data.minute,
            .second = time_data.second
        };

        // Calculate real difference using 32-bit linear seconds
        uint32_t start_sec = datetime_to_seconds(start_time);
        uint32_t current_sec = datetime_to_seconds(current_time);

        if (current_sec < start_sec) {
            printf("Error: System clock has changed or is earlier than the stored startup time.\n");
            return 1;
        }

        uint32_t diff_sec = current_sec - start_sec;

        // Unpack differences
        uint32_t days = diff_sec / 86400UL;
        diff_sec %= 86400UL;
        uint32_t hours = diff_sec / 3600UL;
        diff_sec %= 3600UL;
        uint32_t minutes = diff_sec / 60UL;
        uint32_t seconds = diff_sec % 60UL;

        // Linux-like output format
        printf(" %02d:%02d:%02d up ", current_time.hour, current_time.minute, current_time.second);
        if (days > 0) {
            printf("%lu day%s, ", days, days > 1 ? "s" : "");
        }
        printf("%2lu:%02lu:%02lu\n", hours, minutes, seconds);

        return 0;
}
