#ifndef _DS3231_H
#define _DS3231_H

#include "ch32fun.h"
#include <stdio.h>

// DS3231 Constants
#define DS3231_I2C_ADDR      0x68
#define DS3231_WRITE_ADDR    (DS3231_I2C_ADDR << 1)
#define DS3231_READ_ADDR     ((DS3231_I2C_ADDR << 1) | 1)

// Register addresses
#define DS3231_REG_TIME      0x00  // Start of time registers (7 bytes)
#define DS3231_REG_CONTROL   0x0E
#define DS3231_REG_STATUS    0x0F
#define DS3231_REG_AGING     0x10
#define DS3231_REG_TEMP_MSB  0x11
#define DS3231_REG_TEMP_LSB  0x12

// Control Register (0x0E) bit definitions
#define DS3231_CTRL_EOSC     0x80  // Enable Oscillator (0 = enabled)
#define DS3231_CTRL_BBSQW    0x40  // Battery-Backed Square Wave Enable
#define DS3231_CTRL_CONV     0x20  // Force Temperature Conversion
#define DS3231_CTRL_RS2      0x10  // Rate Select bit 2
#define DS3231_CTRL_RS1      0x08  // Rate Select bit 1
#define DS3231_CTRL_INTCN    0x04  // Interrupt Control (0 = SQW output)
#define DS3231_CTRL_A2IE     0x02  // Alarm 2 Interrupt Enable
#define DS3231_CTRL_A1IE     0x01  // Alarm 1 Interrupt Enable

// Status Register (0x0F) bit definitions
#define DS3231_STAT_OSF      0x80  // Oscillator Stop Flag
#define DS3231_STAT_EN32KHZ  0x08  // Enable 32kHz Output
#define DS3231_STAT_BSY      0x04  // Busy (temperature conversion in progress)
#define DS3231_STAT_A2F      0x02  // Alarm 2 Flag
#define DS3231_STAT_A1F      0x01  // Alarm 1 Flag

// Square Wave Frequency Settings (RS2:RS1)
#define DS3231_SQW_1HZ       0x00  // RS2=0, RS1=0: 1 Hz
#define DS3231_SQW_1024HZ    0x08  // RS2=0, RS1=1: 1.024 kHz
#define DS3231_SQW_4096HZ    0x10  // RS2=1, RS1=0: 4.096 kHz
#define DS3231_SQW_8192HZ    0x18  // RS2=1, RS1=1: 8.192 kHz

// I2C Configuration
#define DS3231_SDA PC1
#define DS3231_SCL PC2
#define I2C_DELAY_US 5

// Macros for cleaner I2C operations
#define SDA_HIGH() funDigitalWrite(DS3231_SDA, 1)
#define SDA_LOW()  funDigitalWrite(DS3231_SDA, 0)
#define SCL_HIGH() funDigitalWrite(DS3231_SCL, 1)
#define SCL_LOW()  funDigitalWrite(DS3231_SCL, 0)
#define SDA_READ() funDigitalRead(DS3231_SDA)
#define I2C_DELAY() Delay_Us(I2C_DELAY_US)

// Time structure
typedef struct {
    uint8_t seconds, minutes, hours;
    uint8_t day, date, month, year;
} DS3231_Time;

// Static inline functions for better optimization
static inline uint8_t bcd_to_dec(uint8_t bcd) {
    return (bcd >> 4) * 10 + (bcd & 0x0F);
}

static inline uint8_t dec_to_bcd(uint8_t dec) {
    return ((dec / 10) << 4) | (dec % 10);
}

// I2C Functions
static inline void ds3231_i2c_init(void) {
    funGpioInitAll();
    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);
    funPinMode(DS3231_SCL, GPIO_CFGLR_OUT_10Mhz_OD);
    SDA_HIGH();
    SCL_HIGH();
    I2C_DELAY();
}

static inline void ds3231_i2c_start(void) {
    SDA_HIGH(); SCL_HIGH(); I2C_DELAY();
    SDA_LOW();  I2C_DELAY();
    SCL_LOW();  I2C_DELAY();
}

static inline void ds3231_i2c_stop(void) {
    SDA_LOW();  I2C_DELAY();
    SCL_HIGH(); I2C_DELAY();
    SDA_HIGH(); I2C_DELAY();
}

static uint8_t ds3231_i2c_write_byte(uint8_t data) {
    for(uint8_t i = 0; i < 8; i++) {
        if(data & 0x80) {
            SDA_HIGH();
        } else {
            SDA_LOW();
        }
        data <<= 1;
        I2C_DELAY();
        SCL_HIGH(); I2C_DELAY();
        SCL_LOW();  I2C_DELAY();
    }

    // Read ACK
    funPinMode(DS3231_SDA, GPIO_CFGLR_IN_PUPD);
    SDA_HIGH(); I2C_DELAY();
    SCL_HIGH(); I2C_DELAY();
    uint8_t ack = SDA_READ();
    SCL_LOW();  I2C_DELAY();
    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);

    return ack;
}

static uint8_t ds3231_i2c_read_byte(uint8_t send_ack) {
    uint8_t data = 0;

    funPinMode(DS3231_SDA, GPIO_CFGLR_IN_PUPD);
    SDA_HIGH();

    for(uint8_t i = 0; i < 8; i++) {
        data <<= 1;
        I2C_DELAY();
        SCL_HIGH(); I2C_DELAY();
        if(SDA_READ()) data |= 1;
        SCL_LOW();  I2C_DELAY();
    }

    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);
    if(send_ack) {
        SDA_LOW();
    } else {
        SDA_HIGH();
    }
    I2C_DELAY();
    SCL_HIGH(); I2C_DELAY();
    SCL_LOW();  I2C_DELAY();

    return data;
}

// Helper function to start I2C transaction
static uint8_t ds3231_start_write(uint8_t reg) {
    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_WRITE_ADDR)) return 1;
    if(ds3231_i2c_write_byte(reg)) return 1;
    return 0;
}

// Simplified register operations
static uint8_t ds3231_write_reg(uint8_t reg, uint8_t data) {
    if(ds3231_start_write(reg)) goto error;
    if(ds3231_i2c_write_byte(data)) goto error;
    ds3231_i2c_stop();
    return 0;
error:
    ds3231_i2c_stop();
    return 1;
}

static uint8_t ds3231_read_reg(uint8_t reg, uint8_t *data) {
    if(ds3231_start_write(reg)) goto error;
    ds3231_i2c_start();  // Repeated start
    if(ds3231_i2c_write_byte(DS3231_READ_ADDR)) goto error;
    *data = ds3231_i2c_read_byte(0);
    ds3231_i2c_stop();
    return 0;
error:
    ds3231_i2c_stop();
    return 1;
}

// Burst read multiple registers
static uint8_t ds3231_read_burst(uint8_t reg, uint8_t *data, uint8_t len) {
    if(ds3231_start_write(reg)) goto error;
    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_READ_ADDR)) goto error;

    for(uint8_t i = 0; i < len - 1; i++)
        data[i] = ds3231_i2c_read_byte(1);  // ACK
    data[len - 1] = ds3231_i2c_read_byte(0);  // NACK

    ds3231_i2c_stop();
    return 0;
error:
    ds3231_i2c_stop();
    return 1;
}

// High-level functions
static uint8_t ds3231_read_time(DS3231_Time *time) {
    uint8_t data[7];
    if(ds3231_read_burst(DS3231_REG_TIME, data, 7)) return 1;

    time->seconds = bcd_to_dec(data[0] & 0x7F);
    time->minutes = bcd_to_dec(data[1]);
    time->hours   = bcd_to_dec(data[2] & 0x3F);
    time->day     = data[3];
    time->date    = bcd_to_dec(data[4]);
    time->month   = bcd_to_dec(data[5] & 0x1F);
    time->year    = bcd_to_dec(data[6]);

    return 0;
}

static uint8_t ds3231_write_time(DS3231_Time *time) {
    if(ds3231_start_write(DS3231_REG_TIME)) goto error;

    uint8_t regs[] = {
        dec_to_bcd(time->seconds),
        dec_to_bcd(time->minutes),
        dec_to_bcd(time->hours),
        time->day,
        dec_to_bcd(time->date),
        dec_to_bcd(time->month),
        dec_to_bcd(time->year)
    };

    for(uint8_t i = 0; i < 7; i++)
        if(ds3231_i2c_write_byte(regs[i])) goto error;

    ds3231_i2c_stop();
    return 0;
error:
    ds3231_i2c_stop();
    return 1;
}

// Force a temperature conversion to apply aging offset immediately
static uint8_t ds3231_force_temp_conversion(void) {
    uint8_t status, control;

    // First check if a conversion is already in progress (BSY bit)
    if(ds3231_read_reg(DS3231_REG_STATUS, &status)) return 1;

    if(status & DS3231_STAT_BSY) {
        // Conversion already in progress, wait for it to complete
        // Timeout after ~10ms (typical conversion takes 2ms)
        for(int i = 0; i < 10; i++) {
            Delay_Ms(1);
            if(ds3231_read_reg(DS3231_REG_STATUS, &status)) return 1;
            if(!(status & DS3231_STAT_BSY)) break;
        }
        // If still busy after timeout, return error
        if(status & DS3231_STAT_BSY) return 1;
    }

    // Read current control register
    if(ds3231_read_reg(DS3231_REG_CONTROL, &control)) return 1;

    // Set CONV bit to force temperature conversion
    control |= DS3231_CTRL_CONV;

    // Write back control register
    if(ds3231_write_reg(DS3231_REG_CONTROL, control)) return 1;

    // Wait for conversion to complete (CONV bit will clear when done)
    // According to datasheet, this takes approximately 2ms
    for(int i = 0; i < 10; i++) {
        Delay_Ms(1);
        if(ds3231_read_reg(DS3231_REG_CONTROL, &control)) return 1;
        if(!(control & DS3231_CTRL_CONV)) {
            // Conversion complete
            return 0;
        }
    }

    // Timeout - conversion didn't complete in expected time
    return 1;
}

static inline uint8_t ds3231_set_aging_offset(int8_t offset) {
    // First, set the aging offset
    if(ds3231_write_reg(DS3231_REG_AGING, (uint8_t)offset)) return 1;

    // Force a temperature conversion to apply the new offset immediately
    // This makes the frequency adjustment take effect right away
    // instead of waiting up to 64 seconds for the next automatic conversion
    ds3231_force_temp_conversion();

    return 0;
}

static uint8_t ds3231_get_aging_offset(int8_t *offset) {
    uint8_t data;
    if(ds3231_read_reg(DS3231_REG_AGING, &data)) return 1;
    *offset = (int8_t)data;
    return 0;
}

// Returns temperature in hundredths of a degree Celsius
// e.g., 2525 = 25.25°C, -525 = -5.25°C
// Returns -99900 on error (equivalent to old -999.0)
static int32_t ds3231_get_temperature_x100(void) {
    uint8_t data[2];
    if(ds3231_read_burst(DS3231_REG_TEMP_MSB, data, 2)) return -99900;

    // MSB is signed integer degrees
    int32_t temp_x100 = ((int8_t)data[0]) * 100;

    // LSB bits 7-6 are fractional part in 0.25°C steps
    // 00 = 0.00, 01 = 0.25, 10 = 0.50, 11 = 0.75
    uint8_t frac_bits = (data[1] >> 6) & 0x03;
    temp_x100 += frac_bits * 25;  // Each step is 0.25°C = 25 hundredths

    return temp_x100;
}

// Square Wave Output Configuration
static uint8_t ds3231_set_sqw_output(uint8_t frequency, uint8_t battery_backed) {
    uint8_t control;

    // Read current control register
    if(ds3231_read_reg(DS3231_REG_CONTROL, &control)) return 1;

    // Clear INTCN bit to enable SQW output (bit 2)
    control &= ~DS3231_CTRL_INTCN;

    // Clear RS2 and RS1 bits (bits 4-3)
    control &= ~(DS3231_CTRL_RS2 | DS3231_CTRL_RS1);

    // Set the frequency bits
    control |= (frequency & (DS3231_CTRL_RS2 | DS3231_CTRL_RS1));

    // Set battery-backed square wave if requested
    if(battery_backed) {
        control |= DS3231_CTRL_BBSQW;
    } else {
        control &= ~DS3231_CTRL_BBSQW;
    }

    // Write back the control register
    return ds3231_write_reg(DS3231_REG_CONTROL, control);
}

// Disable Square Wave Output (enable interrupt mode)
static uint8_t ds3231_disable_sqw_output(void) {
    uint8_t control;

    // Read current control register
    if(ds3231_read_reg(DS3231_REG_CONTROL, &control)) return 1;

    // Set INTCN bit to disable SQW output and enable INT/SQW pin for interrupts
    control |= DS3231_CTRL_INTCN;

    // Write back the control register
    return ds3231_write_reg(DS3231_REG_CONTROL, control);
}

// Get current SQW configuration
static uint8_t ds3231_get_sqw_config(uint8_t *enabled, uint8_t *frequency, uint8_t *battery_backed) {
    uint8_t control;

    // Read control register
    if(ds3231_read_reg(DS3231_REG_CONTROL, &control)) return 1;

    // Check if SQW is enabled (INTCN = 0)
    *enabled = !(control & DS3231_CTRL_INTCN);

    // Get frequency setting (RS2:RS1 bits)
    *frequency = control & (DS3231_CTRL_RS2 | DS3231_CTRL_RS1);

    // Check if battery-backed
    *battery_backed = !!(control & DS3231_CTRL_BBSQW);

    return 0;
}

#endif