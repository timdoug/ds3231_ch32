#ifndef _DS3231_H
#define _DS3231_H

#include "ch32fun.h"
#include <stdio.h>

// DS3231 I2C address
#define DS3231_I2C_ADDR 0x68

// DS3231 Register addresses
#define DS3231_REG_SECONDS   0x00
#define DS3231_REG_MINUTES   0x01
#define DS3231_REG_HOURS     0x02
#define DS3231_REG_DAY       0x03
#define DS3231_REG_DATE      0x04
#define DS3231_REG_MONTH     0x05
#define DS3231_REG_YEAR      0x06
#define DS3231_REG_ALARM1    0x07
#define DS3231_REG_ALARM2    0x0B
#define DS3231_REG_CONTROL   0x0E
#define DS3231_REG_STATUS    0x0F
#define DS3231_REG_AGING     0x10
#define DS3231_REG_TEMP_MSB  0x11
#define DS3231_REG_TEMP_LSB  0x12

// I2C pin definitions
#define DS3231_SDA PC1
#define DS3231_SCL PC2

// I2C speed control
#define I2CDELAY() Delay_Us(5)

// Time structure
typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t day;      // Day of week (1-7)
    uint8_t date;     // Day of month (1-31)
    uint8_t month;
    uint8_t year;     // Year (00-99)
} DS3231_Time;

// Function prototypes
void ds3231_i2c_init(void);
void ds3231_i2c_start(void);
void ds3231_i2c_stop(void);
uint8_t ds3231_i2c_write_byte(uint8_t data);
uint8_t ds3231_i2c_read_byte(uint8_t ack);
uint8_t ds3231_write_reg(uint8_t reg, uint8_t data);
uint8_t ds3231_read_reg(uint8_t reg, uint8_t *data);
uint8_t ds3231_read_time(DS3231_Time *time);
uint8_t ds3231_write_time(DS3231_Time *time);
uint8_t ds3231_set_aging_offset(int8_t offset);
uint8_t ds3231_get_aging_offset(int8_t *offset);
float ds3231_get_temperature(void);
uint8_t bcd_to_dec(uint8_t bcd);
uint8_t dec_to_bcd(uint8_t dec);

// Implementation

void ds3231_i2c_init(void)
{
    funGpioInitAll();
    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);
    funPinMode(DS3231_SCL, GPIO_CFGLR_OUT_10Mhz_OD);
    funDigitalWrite(DS3231_SDA, 1);
    funDigitalWrite(DS3231_SCL, 1);
    I2CDELAY();
}

void ds3231_i2c_start(void)
{
    funDigitalWrite(DS3231_SDA, 1);
    funDigitalWrite(DS3231_SCL, 1);
    I2CDELAY();
    funDigitalWrite(DS3231_SDA, 0);
    I2CDELAY();
    funDigitalWrite(DS3231_SCL, 0);
    I2CDELAY();
}

void ds3231_i2c_stop(void)
{
    funDigitalWrite(DS3231_SDA, 0);
    I2CDELAY();
    funDigitalWrite(DS3231_SCL, 1);
    I2CDELAY();
    funDigitalWrite(DS3231_SDA, 1);
    I2CDELAY();
}

uint8_t ds3231_i2c_write_byte(uint8_t data)
{
    uint8_t i;
    for(i = 0; i < 8; i++)
    {
        if(data & 0x80)
        {
            funDigitalWrite(DS3231_SDA, 1);
        }
        else
        {
            funDigitalWrite(DS3231_SDA, 0);
        }
        data <<= 1;
        I2CDELAY();
        funDigitalWrite(DS3231_SCL, 1);
        I2CDELAY();
        funDigitalWrite(DS3231_SCL, 0);
        I2CDELAY();
    }

    // Read ACK
    funPinMode(DS3231_SDA, GPIO_CFGLR_IN_PUPD);
    funDigitalWrite(DS3231_SDA, 1);
    I2CDELAY();
    funDigitalWrite(DS3231_SCL, 1);
    I2CDELAY();
    i = funDigitalRead(DS3231_SDA);
    funDigitalWrite(DS3231_SCL, 0);
    I2CDELAY();
    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);

    return i;
}

uint8_t ds3231_i2c_read_byte(uint8_t ack)
{
    uint8_t data = 0;
    uint8_t i;

    funPinMode(DS3231_SDA, GPIO_CFGLR_IN_PUPD);
    funDigitalWrite(DS3231_SDA, 1);

    for(i = 0; i < 8; i++)
    {
        data <<= 1;
        I2CDELAY();
        funDigitalWrite(DS3231_SCL, 1);
        I2CDELAY();
        if(funDigitalRead(DS3231_SDA))
            data |= 0x01;
        funDigitalWrite(DS3231_SCL, 0);
        I2CDELAY();
    }

    funPinMode(DS3231_SDA, GPIO_CFGLR_OUT_10Mhz_OD);

    // Send ACK/NACK
    if(ack)
    {
        funDigitalWrite(DS3231_SDA, 0);
    }
    else
    {
        funDigitalWrite(DS3231_SDA, 1);
    }
    I2CDELAY();
    funDigitalWrite(DS3231_SCL, 1);
    I2CDELAY();
    funDigitalWrite(DS3231_SCL, 0);
    I2CDELAY();

    return data;
}

uint8_t ds3231_write_reg(uint8_t reg, uint8_t data)
{
    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_I2C_ADDR << 1)) // Write address
    {
        ds3231_i2c_stop();
        return 1;
    }
    if(ds3231_i2c_write_byte(reg)) // Register address
    {
        ds3231_i2c_stop();
        return 1;
    }
    if(ds3231_i2c_write_byte(data)) // Data
    {
        ds3231_i2c_stop();
        return 1;
    }
    ds3231_i2c_stop();
    return 0;
}

uint8_t ds3231_read_reg(uint8_t reg, uint8_t *data)
{
    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_I2C_ADDR << 1)) // Write address
    {
        ds3231_i2c_stop();
        return 1;
    }
    if(ds3231_i2c_write_byte(reg)) // Register address
    {
        ds3231_i2c_stop();
        return 1;
    }

    ds3231_i2c_start(); // Repeated start
    if(ds3231_i2c_write_byte((DS3231_I2C_ADDR << 1) | 1)) // Read address
    {
        ds3231_i2c_stop();
        return 1;
    }
    *data = ds3231_i2c_read_byte(0); // Read with NACK
    ds3231_i2c_stop();
    return 0;
}

uint8_t bcd_to_dec(uint8_t bcd)
{
    return (bcd >> 4) * 10 + (bcd & 0x0F);
}

uint8_t dec_to_bcd(uint8_t dec)
{
    return ((dec / 10) << 4) | (dec % 10);
}

uint8_t ds3231_read_time(DS3231_Time *time)
{
    uint8_t data[7];

    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_I2C_ADDR << 1)) // Write address
    {
        ds3231_i2c_stop();
        return 1;
    }
    if(ds3231_i2c_write_byte(DS3231_REG_SECONDS)) // Start register
    {
        ds3231_i2c_stop();
        return 1;
    }

    ds3231_i2c_start(); // Repeated start
    if(ds3231_i2c_write_byte((DS3231_I2C_ADDR << 1) | 1)) // Read address
    {
        ds3231_i2c_stop();
        return 1;
    }

    // Read 7 registers
    for(int i = 0; i < 6; i++)
        data[i] = ds3231_i2c_read_byte(1); // ACK
    data[6] = ds3231_i2c_read_byte(0); // NACK on last byte

    ds3231_i2c_stop();

    time->seconds = bcd_to_dec(data[0] & 0x7F);
    time->minutes = bcd_to_dec(data[1]);
    time->hours = bcd_to_dec(data[2] & 0x3F);
    time->day = data[3];
    time->date = bcd_to_dec(data[4]);
    time->month = bcd_to_dec(data[5] & 0x1F);
    time->year = bcd_to_dec(data[6]);

    return 0;
}

uint8_t ds3231_write_time(DS3231_Time *time)
{
    ds3231_i2c_start();
    if(ds3231_i2c_write_byte(DS3231_I2C_ADDR << 1)) // Write address
    {
        ds3231_i2c_stop();
        return 1;
    }
    if(ds3231_i2c_write_byte(DS3231_REG_SECONDS)) // Start register
    {
        ds3231_i2c_stop();
        return 1;
    }

    // Write time registers
    if(ds3231_i2c_write_byte(dec_to_bcd(time->seconds))) goto error;
    if(ds3231_i2c_write_byte(dec_to_bcd(time->minutes))) goto error;
    if(ds3231_i2c_write_byte(dec_to_bcd(time->hours))) goto error;
    if(ds3231_i2c_write_byte(time->day)) goto error;
    if(ds3231_i2c_write_byte(dec_to_bcd(time->date))) goto error;
    if(ds3231_i2c_write_byte(dec_to_bcd(time->month))) goto error;
    if(ds3231_i2c_write_byte(dec_to_bcd(time->year))) goto error;

    ds3231_i2c_stop();
    return 0;

error:
    ds3231_i2c_stop();
    return 1;
}

uint8_t ds3231_set_aging_offset(int8_t offset)
{
    return ds3231_write_reg(DS3231_REG_AGING, (uint8_t)offset);
}

uint8_t ds3231_get_aging_offset(int8_t *offset)
{
    uint8_t data;
    if(ds3231_read_reg(DS3231_REG_AGING, &data))
        return 1;
    *offset = (int8_t)data;
    return 0;
}

float ds3231_get_temperature(void)
{
    uint8_t msb, lsb;
    if(ds3231_read_reg(DS3231_REG_TEMP_MSB, &msb))
        return -999.0;
    if(ds3231_read_reg(DS3231_REG_TEMP_LSB, &lsb))
        return -999.0;

    return (float)((int8_t)msb) + (float)(lsb >> 6) * 0.25;
}

#endif