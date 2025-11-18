#include "ch32fun.h"
#include <stdio.h>
#include <string.h>
#include "ds3231.h"

// Define abs() for embedded use (avoid stdlib.h)
#ifndef abs
#define abs(x) ((x) < 0 ? -(x) : (x))
#endif

#define INPUT_BUFFER_SIZE 32

static char input_buffer[INPUT_BUFFER_SIZE];

// ANSI escape codes for better display
#define CLEAR_LINE "\r\033[K"
#define CURSOR_UP  "\033[A"

// Menu structure for cleaner organization
typedef void (*menu_handler)(void);
typedef struct {
    char key;
    const char *description;
    menu_handler handler;
} MenuItem;

// Forward declarations
static void handle_read_time(void);
static void handle_set_time(void);
static void handle_set_date(void);
static void handle_set_aging(void);
static void handle_read_aging(void);
static void handle_temperature(void);
static void handle_continuous(void);
static void handle_sqw_config(void);

// Menu table
static const MenuItem menu_items[] = {
    {'1', "Read time/date",         handle_read_time},
    {'2', "Set time (HH:MM:SS)",    handle_set_time},
    {'3', "Set date (YYYY-MM-DD)",  handle_set_date},
    {'4', "Set aging offset",       handle_set_aging},
    {'5', "Read aging offset",      handle_read_aging},
    {'6', "Read temperature",       handle_temperature},
    {'7', "Continuous display",     handle_continuous},
    {'8', "Configure SQW output",   handle_sqw_config},
    {0, NULL, NULL}  // Terminator
};

// Utility functions
static void print_menu(void) {
    printf("\r\n==== DS3231 RTC Configuration ====\r\n");
    for(const MenuItem *item = menu_items; item->key; item++) {
        printf("%c. %s\r\n", item->key, item->description);
    }
    printf("h. Show this menu\r\n");
    printf("Select option: ");
}

static void print_time(const DS3231_Time *time) {
    // Day names - Based on empirical observation: 1=Saturday for Nov 1, 2025
    // Array indexed 0-7 where index matches DS3231 day value
    const char *day_names[] = {"???", "Sat", "Sun", "Mon", "Tue", "Wed", "Thu", "Fri"};

    // Ensure day is in valid range (1-7)
    const char *day_name = (time->day >= 1 && time->day <= 7) ? day_names[time->day] : "???";

    printf("Time: %02d:%02d:%02d  Date: %04d-%02d-%02d  Day: %s\r\n",
           time->hours, time->minutes, time->seconds,
           2000 + time->year, time->month, time->date, day_name);
}

static char get_char(void) {
    while(!(USART1->STATR & USART_STATR_RXNE));
    return USART1->DATAR & 0xFF;
}

static void read_line(void) {
    uint8_t pos = 0;
    memset(input_buffer, 0, INPUT_BUFFER_SIZE);

    while(1) {
        char c = get_char();
        printf("%c", c);  // Echo

        if(c == '\r' || c == '\n') {
            printf("\r\n");
            break;
        }
        if((c == '\b' || c == 0x7F) && pos > 0) {
            input_buffer[--pos] = 0;
            printf(" \b");
        }
        else if(pos < INPUT_BUFFER_SIZE - 1 && c >= ' ') {
            input_buffer[pos++] = c;
        }
    }
}


// Robust integer parsing with validation
// Returns 1 on success, 0 on failure
static int parse_int_validated(const char *str, int *result) {
    int sign = 1;
    int value = 0;

    // Skip whitespace
    while(*str == ' ' || *str == '\t') str++;

    // Check for empty string
    if(*str == '\0' || *str == '\r' || *str == '\n') return 0;

    // Handle sign
    if(*str == '-') {
        sign = -1;
        str++;
    } else if(*str == '+') {
        str++;
    }

    // Must have at least one digit after sign
    if(*str < '0' || *str > '9') return 0;

    // Parse digits
    while(*str >= '0' && *str <= '9') {
        // Check for overflow (simple check for int bounds)
        if(value > 214748364) return 0; // Will overflow on next multiply
        value = value * 10 + (*str - '0');
        str++;
    }

    // Check for trailing garbage (should only have whitespace or end)
    while(*str == ' ' || *str == '\t') str++;
    if(*str != '\0' && *str != '\r' && *str != '\n') return 0;

    *result = value * sign;
    return 1;
}


// Robust format parsing with validation for time inputs (HH:MM:SS)
// Returns 1 on success, 0 on failure
static int parse_time_validated(const char *str, int *h, int *m, int *s) {
    int val1 = 0, val2 = 0, val3 = 0;
    int digits;

    // Skip whitespace
    while(*str == ' ' || *str == '\t') str++;

    // Parse hours (2 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        val1 = val1 * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 2) return 0;
    }
    if(digits == 0) return 0;

    // Check separator
    if(*str++ != ':') return 0;

    // Parse minutes (2 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        val2 = val2 * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 2) return 0;
    }
    if(digits == 0) return 0;

    // Check separator
    if(*str++ != ':') return 0;

    // Parse seconds (2 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        val3 = val3 * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 2) return 0;
    }
    if(digits == 0) return 0;

    // Check for trailing garbage
    while(*str == ' ' || *str == '\t') str++;
    if(*str != '\0' && *str != '\r' && *str != '\n') return 0;

    *h = val1;
    *m = val2;
    *s = val3;
    return 1;
}

// Robust date parsing for YYYY-MM-DD format
// Returns 1 on success, 0 on failure
static int parse_date_validated(const char *str, int *year, int *month, int *day) {
    int y = 0, m = 0, d = 0;
    int digits;

    // Skip whitespace
    while(*str == ' ' || *str == '\t') str++;

    // Parse year (4 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        y = y * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 4) return 0;
    }
    if(digits != 4) return 0; // Must be exactly 4 digits for year

    // Check separator
    if(*str++ != '-') return 0;

    // Parse month (2 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        m = m * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 2) return 0;
    }
    if(digits == 0 || digits > 2) return 0;

    // Check separator
    if(*str++ != '-') return 0;

    // Parse day (2 digits)
    if(*str < '0' || *str > '9') return 0;
    digits = 0;
    while(*str >= '0' && *str <= '9') {
        d = d * 10 + (*str - '0');
        str++;
        digits++;
        if(digits > 2) return 0;
    }
    if(digits == 0 || digits > 2) return 0;

    // Check for trailing garbage
    while(*str == ' ' || *str == '\t') str++;
    if(*str != '\0' && *str != '\r' && *str != '\n') return 0;

    *year = y;
    *month = m;
    *day = d;
    return 1;
}

// Calculate day of week from date using Zeller's congruence
// Returns 1-7 for Sat-Fri (matching DS3231 convention)
static int calculate_day_of_week(int year, int month, int day) {
    // Zeller's congruence algorithm
    // Adjust month and year for Zeller's formula (Jan/Feb are months 13/14 of previous year)
    if (month < 3) {
        month += 12;
        year--;
    }

    int century = year / 100;
    int year_of_century = year % 100;

    // Zeller's formula
    int h = (day + (13 * (month + 1)) / 5 + year_of_century +
             year_of_century / 4 + century / 4 - 2 * century) % 7;

    // Convert Zeller's output (0=Sat, 1=Sun, 2=Mon, ..., 6=Fri)
    // to DS3231 format (1=Sat, 2=Sun, 3=Mon, ..., 7=Fri)
    return h + 1;
}

// Menu handlers
static void handle_read_time(void) {
    DS3231_Time time;
    if(ds3231_read_time(&time) == 0) {
        print_time(&time);
    } else {
        printf("Error: Failed to read time\r\n");
    }
}

static void handle_set_time(void) {
    printf("Enter time (HH:MM:SS): ");
    read_line();

    int h, m, s;
    if(!parse_time_validated(input_buffer, &h, &m, &s)) {
        printf("Error: Invalid format. Use HH:MM:SS (e.g., 14:30:00)\r\n");
        return;
    }

    if(h > 23 || m > 59 || s > 59) {
        printf("Error: Invalid time values (hours: 0-23, minutes/seconds: 0-59)\r\n");
        return;
    }

    DS3231_Time time;
    if(ds3231_read_time(&time) == 0) {
        time.hours = h;
        time.minutes = m;
        time.seconds = s;
        if(ds3231_write_time(&time) == 0) {
            printf("Time set successfully!\r\n");
        } else {
            printf("Error: Failed to write time\r\n");
        }
    } else {
        printf("Error: Failed to read current time\r\n");
    }
}

static void handle_set_date(void) {
    printf("Enter date (YYYY-MM-DD): ");
    read_line();

    int year, month, day;
    if(!parse_date_validated(input_buffer, &year, &month, &day)) {
        printf("Error: Invalid format. Use YYYY-MM-DD (e.g., 2024-12-25)\r\n");
        return;
    }

    // Basic range validation
    if(year < 2000 || year > 2099) {
        printf("Error: Year must be between 2000 and 2099\r\n");
        return;
    }
    if(month < 1 || month > 12) {
        printf("Error: Invalid month (1-12)\r\n");
        return;
    }
    if(day < 1 || day > 31) {
        printf("Error: Invalid day (1-31)\r\n");
        return;
    }

    // Additional validation for month-specific days
    if((month == 4 || month == 6 || month == 9 || month == 11) && day > 30) {
        printf("Error: Month %d only has 30 days\r\n", month);
        return;
    }

    // Leap year calculation for February
    int is_leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    if(month == 2) {
        if(day > 29 || (day > 28 && !is_leap)) {
            printf("Error: February %d has only %d days\r\n", year, is_leap ? 29 : 28);
            return;
        }
    }

    DS3231_Time time;
    if(ds3231_read_time(&time) == 0) {
        time.date = day;
        time.month = month;
        time.year = year - 2000;  // DS3231 stores 2-digit year (00-99 for 2000-2099)
        time.day = calculate_day_of_week(year, month, day);  // Calculate correct day-of-week
        if(ds3231_write_time(&time) == 0) {
            printf("Date set successfully!\r\n");
        } else {
            printf("Error: Failed to write date\r\n");
        }
    } else {
        printf("Error: Failed to read current time\r\n");
    }
}

// Helper function to print aging offset with PPM value
static void print_aging_offset(const char* prefix, int8_t offset) {
    // Each unit of aging offset = 0.1 ppm
    int ppm_whole = offset / 10;
    int ppm_decimal = abs(offset) % 10;

    // Handle negative values properly
    if (offset < 0 && offset > -10) {
        // For values like -5 which should display as -0.5 ppm
        printf("%s %d (-0.%d ppm)\r\n", prefix, offset, ppm_decimal);
    } else {
        printf("%s %d (%d.%d ppm)\r\n", prefix, offset, ppm_whole, ppm_decimal);
    }
}

static void handle_set_aging(void) {
    printf("Enter aging offset (-128 to +127): ");
    read_line();

    int offset;
    if(!parse_int_validated(input_buffer, &offset)) {
        printf("Error: Invalid input. Please enter a number.\r\n");
        return;
    }

    if(offset >= -128 && offset <= 127) {
        if(ds3231_set_aging_offset(offset) == 0) {
            print_aging_offset("Aging offset set to", offset);
            // Note: The frequency adjustment is applied immediately via forced temperature conversion
            printf("Frequency adjustment applied immediately.\r\n");
        } else {
            printf("Error: Failed to set aging offset\r\n");
        }
    } else {
        printf("Error: Offset out of range (-128 to +127)\r\n");
    }
}

static void handle_read_aging(void) {
    int8_t offset;
    if(ds3231_get_aging_offset(&offset) == 0) {
        print_aging_offset("Aging offset:", offset);
    } else {
        printf("Error: Failed to read aging offset\r\n");
    }
}

static void handle_temperature(void) {
    float temp = ds3231_get_temperature();
    if(temp > -900) {
        // Convert to integer representation (multiply by 100 for 2 decimal places)
        int temp_x100 = (int)(temp * 100);
        int temp_whole = temp_x100 / 100;
        int temp_decimal = abs(temp_x100) % 100;

        // Handle negative temperatures properly
        if (temp < 0 && temp > -1) {
            // For values like -0.25 which should display as -0.25°C
            printf("Temperature: -0.%02d°C\r\n", temp_decimal);
        } else {
            printf("Temperature: %d.%02d°C\r\n", temp_whole, temp_decimal);
        }
    } else {
        printf("Error: Failed to read temperature\r\n");
    }
}

static void handle_continuous(void) {
    printf("Continuous display (press any key to stop):\r\n");

    while(1) {
        DS3231_Time time;
        if(ds3231_read_time(&time) == 0) {
            printf(CLEAR_LINE);
            print_time(&time);
            printf(CURSOR_UP);
        }

        // Check for exit with timeout
        for(int i = 0; i < 10; i++) {
            if(USART1->STATR & USART_STATR_RXNE) {
                get_char();  // Consume character
                printf("\r\nExiting continuous display...\r\n");
                return;
            }
            Delay_Ms(10);
        }
    }
}

static void handle_sqw_config(void) {
    uint8_t enabled, frequency, battery_backed;

    // First, read current configuration
    if(ds3231_get_sqw_config(&enabled, &frequency, &battery_backed) == 0) {
        printf("\r\nCurrent SQW Configuration:\r\n");
        printf("  Status: %s\r\n", enabled ? "Enabled" : "Disabled");

        if(enabled) {
            const char *freq_str;
            switch(frequency) {
                case DS3231_SQW_1HZ:      freq_str = "1 Hz"; break;
                case DS3231_SQW_1024HZ:   freq_str = "1.024 kHz"; break;
                case DS3231_SQW_4096HZ:   freq_str = "4.096 kHz"; break;
                case DS3231_SQW_8192HZ:   freq_str = "8.192 kHz"; break;
                default:                  freq_str = "Unknown"; break;
            }
            printf("  Frequency: %s\r\n", freq_str);
            printf("  Battery-backed: %s\r\n", battery_backed ? "Yes" : "No");
        }
    } else {
        printf("Error: Failed to read SQW configuration\r\n");
    }

    printf("\r\nSQW Output Options:\r\n");
    printf("1. Enable 1 Hz output\r\n");
    printf("2. Enable 1.024 kHz output\r\n");
    printf("3. Enable 4.096 kHz output\r\n");
    printf("4. Enable 8.192 kHz output\r\n");
    printf("5. Enable 1 Hz (battery-backed)\r\n");
    printf("6. Disable SQW output\r\n");
    printf("0. Cancel\r\n");
    printf("Select option: ");

    char choice = get_char();
    printf("%c\r\n", choice);

    switch(choice) {
        case '1':
            if(ds3231_set_sqw_output(DS3231_SQW_1HZ, 0) == 0) {
                printf("SQW output enabled at 1 Hz\r\n");
            } else {
                printf("Error: Failed to configure SQW output\r\n");
            }
            break;

        case '2':
            if(ds3231_set_sqw_output(DS3231_SQW_1024HZ, 0) == 0) {
                printf("SQW output enabled at 1.024 kHz\r\n");
            } else {
                printf("Error: Failed to configure SQW output\r\n");
            }
            break;

        case '3':
            if(ds3231_set_sqw_output(DS3231_SQW_4096HZ, 0) == 0) {
                printf("SQW output enabled at 4.096 kHz\r\n");
            } else {
                printf("Error: Failed to configure SQW output\r\n");
            }
            break;

        case '4':
            if(ds3231_set_sqw_output(DS3231_SQW_8192HZ, 0) == 0) {
                printf("SQW output enabled at 8.192 kHz\r\n");
            } else {
                printf("Error: Failed to configure SQW output\r\n");
            }
            break;

        case '5':
            if(ds3231_set_sqw_output(DS3231_SQW_1HZ, 1) == 0) {
                printf("SQW output enabled at 1 Hz (battery-backed)\r\n");
                printf("Note: SQW will continue on battery power if main power fails\r\n");
            } else {
                printf("Error: Failed to configure SQW output\r\n");
            }
            break;

        case '6':
            if(ds3231_disable_sqw_output() == 0) {
                printf("SQW output disabled\r\n");
            } else {
                printf("Error: Failed to disable SQW output\r\n");
            }
            break;

        case '0':
            printf("Cancelled\r\n");
            break;

        default:
            printf("Invalid option\r\n");
            break;
    }
}

int main(void) {
    SystemInit();
    USART1->CTLR1 |= USART_CTLR1_RE;  // Enable UART RX

    printf("\r\n\r\n===============================\r\n");
    printf("DS3231 RTC Configuration Tool\r\n");
    printf("===============================\r\n");

    ds3231_i2c_init();
    printf("I2C initialized on PC1(SDA) PC2(SCL)\r\n");

    // Test communication
    DS3231_Time time;
    if(ds3231_read_time(&time) == 0) {
        printf("DS3231 detected! Current ");
        print_time(&time);
    } else {
        printf("Warning: Could not communicate with DS3231\r\n");
        printf("Check connections: SDA=PC1, SCL=PC2\r\n");
    }

    print_menu();

    while(1) {
        char cmd = get_char();
        printf("%c\r\n", cmd);  // Echo command

        // Look up command in menu table
        const MenuItem *item;
        for(item = menu_items; item->key; item++) {
            if(item->key == cmd) {
                item->handler();
                break;
            }
        }

        if(!item->key) {  // Not found in table
            if(cmd == 'h' || cmd == 'H') {
                print_menu();
            } else {
                printf("Unknown command. Press 'h' for help.\r\n");
            }
        }

        if(cmd != 'h' && cmd != 'H') {
            printf("\r\nSelect option: ");
        }
    }
}