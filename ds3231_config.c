#include "ch32fun.h"
#include <stdio.h>
#include <string.h>
#include "ds3231.h"

#define INPUT_BUFFER_SIZE 32
char input_buffer[INPUT_BUFFER_SIZE];
uint8_t input_pos = 0;

void print_menu(void)
{
    printf("\r\n==== DS3231 RTC Configuration ====\r\n");
    printf("1. Read time/date\r\n");
    printf("2. Set time (HH:MM:SS)\r\n");
    printf("3. Set date (DD/MM/YY)\r\n");
    printf("4. Set aging offset\r\n");
    printf("5. Read aging offset\r\n");
    printf("6. Read temperature\r\n");
    printf("7. Continuous time display\r\n");
    printf("h. Show this menu\r\n");
    printf("Select option: ");
}

void print_time(DS3231_Time *time)
{
    printf("Time: %02d:%02d:%02d  Date: %02d/%02d/20%02d  Day: %d\r\n",
           time->hours, time->minutes, time->seconds,
           time->date, time->month, time->year, time->day);
}

void read_line(void)
{
    input_pos = 0;
    memset(input_buffer, 0, INPUT_BUFFER_SIZE);

    while(1)
    {
        if(USART1->STATR & USART_STATR_RXNE)
        {
            char c = USART1->DATAR & 0xFF;

            // Echo the character
            printf("%c", c);

            if(c == '\r' || c == '\n')
            {
                printf("\r\n");
                break;
            }
            else if(c == '\b' || c == 0x7F) // Backspace
            {
                if(input_pos > 0)
                {
                    input_pos--;
                    input_buffer[input_pos] = 0;
                    printf(" \b"); // Erase character on screen
                }
            }
            else if(input_pos < INPUT_BUFFER_SIZE - 1)
            {
                input_buffer[input_pos++] = c;
            }
        }
    }
}

// Simple string to integer conversion
int simple_atoi(const char *str)
{
    int result = 0;
    int sign = 1;

    if (*str == '-') {
        sign = -1;
        str++;
    }

    while (*str >= '0' && *str <= '9') {
        result = result * 10 + (*str - '0');
        str++;
    }

    return result * sign;
}

// Parse time string (HH:MM:SS)
int parse_time(const char *str, int *hours, int *minutes, int *seconds)
{
    char temp[3];
    int idx = 0;

    // Parse hours
    if(str[0] < '0' || str[0] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *hours = simple_atoi(temp);

    if(str[idx++] != ':') return 0;

    // Parse minutes
    if(str[idx] < '0' || str[idx] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *minutes = simple_atoi(temp);

    if(str[idx++] != ':') return 0;

    // Parse seconds
    if(str[idx] < '0' || str[idx] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *seconds = simple_atoi(temp);

    return 1;
}

void set_time_interactive(void)
{
    printf("Enter time (HH:MM:SS): ");
    read_line();

    int hours, minutes, seconds;
    if(parse_time(input_buffer, &hours, &minutes, &seconds))
    {
        if(hours >= 0 && hours <= 23 && minutes >= 0 && minutes <= 59 && seconds >= 0 && seconds <= 59)
        {
            DS3231_Time time;
            if(ds3231_read_time(&time) == 0)
            {
                time.hours = hours;
                time.minutes = minutes;
                time.seconds = seconds;
                if(ds3231_write_time(&time) == 0)
                {
                    printf("Time set successfully!\r\n");
                }
                else
                {
                    printf("Error: Failed to write time\r\n");
                }
            }
            else
            {
                printf("Error: Failed to read current time\r\n");
            }
        }
        else
        {
            printf("Error: Invalid time values\r\n");
        }
    }
    else
    {
        printf("Error: Invalid format. Use HH:MM:SS\r\n");
    }
}

// Parse date string (DD/MM/YY)
int parse_date(const char *str, int *date, int *month, int *year)
{
    char temp[3];
    int idx = 0;

    // Parse day
    if(str[0] < '0' || str[0] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *date = simple_atoi(temp);

    if(str[idx++] != '/') return 0;

    // Parse month
    if(str[idx] < '0' || str[idx] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *month = simple_atoi(temp);

    if(str[idx++] != '/') return 0;

    // Parse year
    if(str[idx] < '0' || str[idx] > '9') return 0;
    temp[0] = str[idx++];
    if(str[idx] >= '0' && str[idx] <= '9') {
        temp[1] = str[idx++];
        temp[2] = '\0';
    } else {
        temp[1] = '\0';
    }
    *year = simple_atoi(temp);

    return 1;
}

void set_date_interactive(void)
{
    printf("Enter date (DD/MM/YY): ");
    read_line();

    int date, month, year;
    if(parse_date(input_buffer, &date, &month, &year))
    {
        if(date >= 1 && date <= 31 && month >= 1 && month <= 12 && year >= 0 && year <= 99)
        {
            DS3231_Time time;
            if(ds3231_read_time(&time) == 0)
            {
                time.date = date;
                time.month = month;
                time.year = year;

                // Calculate day of week (simplified - starts from Sunday=1)
                time.day = 1;

                if(ds3231_write_time(&time) == 0)
                {
                    printf("Date set successfully!\r\n");
                }
                else
                {
                    printf("Error: Failed to write date\r\n");
                }
            }
            else
            {
                printf("Error: Failed to read current time\r\n");
            }
        }
        else
        {
            printf("Error: Invalid date values\r\n");
        }
    }
    else
    {
        printf("Error: Invalid format. Use DD/MM/YY\r\n");
    }
}

void set_aging_offset_interactive(void)
{
    printf("Enter aging offset (-128 to +127): ");
    read_line();

    int offset = simple_atoi(input_buffer);
    if(offset >= -128 && offset <= 127)
    {
        if(ds3231_set_aging_offset((int8_t)offset) == 0)
        {
            printf("Aging offset set to %d\r\n", offset);
            printf("Note: Each LSB adds/subtracts 0.1ppm\r\n");
        }
        else
        {
            printf("Error: Failed to set aging offset\r\n");
        }
    }
    else
    {
        printf("Error: Offset must be between -128 and +127\r\n");
    }
}

void continuous_time_display(void)
{
    printf("Continuous time display (press any key to stop):\r\n");

    while(1)
    {
        DS3231_Time time;
        if(ds3231_read_time(&time) == 0)
        {
            printf("\r");
            print_time(&time);
            printf("\033[A"); // Move cursor up one line
        }

        // Check for key press to exit
        if(USART1->STATR & USART_STATR_RXNE)
        {
            USART1->DATAR; // Read and discard
            printf("\r\nExiting continuous display...\r\n");
            break;
        }

        Delay_Ms(100);
    }
}

int main()
{
    SystemInit();

    // Enable UART RX
    USART1->CTLR1 |= USART_CTLR1_RE;

    printf("\r\n\r\n");
    printf("===============================\r\n");
    printf("DS3231 RTC Configuration Tool\r\n");
    printf("===============================\r\n");

    // Initialize I2C for DS3231
    ds3231_i2c_init();
    printf("I2C initialized on PC1(SDA) PC2(SCL)\r\n");

    // Try to read time to verify communication
    DS3231_Time time;
    if(ds3231_read_time(&time) == 0)
    {
        printf("DS3231 detected! Current ");
        print_time(&time);
    }
    else
    {
        printf("Warning: Could not communicate with DS3231\r\n");
        printf("Check connections: SDA=PC1, SCL=PC2\r\n");
    }

    print_menu();

    while(1)
    {
        if(USART1->STATR & USART_STATR_RXNE)
        {
            char c = USART1->DATAR & 0xFF;
            printf("%c\r\n", c); // Echo the command

            switch(c)
            {
                case '1':
                {
                    DS3231_Time time;
                    if(ds3231_read_time(&time) == 0)
                    {
                        print_time(&time);
                    }
                    else
                    {
                        printf("Error: Failed to read time\r\n");
                    }
                    break;
                }

                case '2':
                    set_time_interactive();
                    break;

                case '3':
                    set_date_interactive();
                    break;

                case '4':
                    set_aging_offset_interactive();
                    break;

                case '5':
                {
                    int8_t offset;
                    if(ds3231_get_aging_offset(&offset) == 0)
                    {
                        printf("Aging offset: %d (%.1f ppm)\r\n", offset, offset * 0.1);
                    }
                    else
                    {
                        printf("Error: Failed to read aging offset\r\n");
                    }
                    break;
                }

                case '6':
                {
                    float temp = ds3231_get_temperature();
                    if(temp > -900)
                    {
                        printf("Temperature: %.2f°C\r\n", temp);
                    }
                    else
                    {
                        printf("Error: Failed to read temperature\r\n");
                    }
                    break;
                }

                case '7':
                    continuous_time_display();
                    break;

                case 'h':
                case 'H':
                    print_menu();
                    break;

                default:
                    printf("Unknown command. Press 'h' for help.\r\n");
                    break;
            }

            if(c != 'h' && c != 'H')
            {
                printf("\r\nSelect option: ");
            }
        }
    }
}