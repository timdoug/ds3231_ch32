#include "ch32fun.h"
#include <stdio.h>
#include <string.h>
#include "ds3231.h"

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

// Menu table
static const MenuItem menu_items[] = {
    {'1', "Read time/date",         handle_read_time},
    {'2', "Set time (HH:MM:SS)",    handle_set_time},
    {'3', "Set date (DD/MM/YY)",    handle_set_date},
    {'4', "Set aging offset",       handle_set_aging},
    {'5', "Read aging offset",      handle_read_aging},
    {'6', "Read temperature",       handle_temperature},
    {'7', "Continuous display",     handle_continuous},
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
    printf("Time: %02d:%02d:%02d  Date: %02d/%02d/20%02d  Day: %d\r\n",
           time->hours, time->minutes, time->seconds,
           time->date, time->month, time->year, time->day);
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

// Simplified number parsing
static int parse_int(const char **str) {
    int result = 0;
    while(**str >= '0' && **str <= '9') {
        result = result * 10 + (*(*str)++ - '0');
    }
    return result;
}

static int parse_format(const char *str, int *v1, int *v2, int *v3, char sep) {
    *v1 = parse_int(&str);
    if(*str++ != sep) return 0;
    *v2 = parse_int(&str);
    if(*str++ != sep) return 0;
    *v3 = parse_int(&str);
    return 1;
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
    if(parse_format(input_buffer, &h, &m, &s, ':') &&
       h <= 23 && m <= 59 && s <= 59) {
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
        }
    } else {
        printf("Error: Invalid time format\r\n");
    }
}

static void handle_set_date(void) {
    printf("Enter date (DD/MM/YY): ");
    read_line();

    int d, m, y;
    if(parse_format(input_buffer, &d, &m, &y, '/') &&
       d >= 1 && d <= 31 && m >= 1 && m <= 12 && y <= 99) {
        DS3231_Time time;
        if(ds3231_read_time(&time) == 0) {
            time.date = d;
            time.month = m;
            time.year = y;
            time.day = 1;  // Default to Sunday
            if(ds3231_write_time(&time) == 0) {
                printf("Date set successfully!\r\n");
            } else {
                printf("Error: Failed to write date\r\n");
            }
        }
    } else {
        printf("Error: Invalid date format\r\n");
    }
}

static void handle_set_aging(void) {
    printf("Enter aging offset (-128 to +127): ");
    read_line();

    const char *p = input_buffer;
    int sign = 1;
    if(*p == '-') { sign = -1; p++; }
    int offset = parse_int(&p) * sign;

    if(offset >= -128 && offset <= 127) {
        if(ds3231_set_aging_offset(offset) == 0) {
            printf("Aging offset set to %d (%.1f ppm)\r\n", offset, offset * 0.1);
        } else {
            printf("Error: Failed to set aging offset\r\n");
        }
    } else {
        printf("Error: Offset out of range\r\n");
    }
}

static void handle_read_aging(void) {
    int8_t offset;
    if(ds3231_get_aging_offset(&offset) == 0) {
        printf("Aging offset: %d (%.1f ppm)\r\n", offset, offset * 0.1);
    } else {
        printf("Error: Failed to read aging offset\r\n");
    }
}

static void handle_temperature(void) {
    float temp = ds3231_get_temperature();
    if(temp > -900) {
        printf("Temperature: %.2f°C\r\n", temp);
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