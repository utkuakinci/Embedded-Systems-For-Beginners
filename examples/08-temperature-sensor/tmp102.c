#include "tmp102.h"

/* Pointer register values (datasheet, Table 6-7) */
#define REG_TEMPERATURE     0x00U
#define REG_CONFIGURATION   0x01U

static uint8_t device_address = TMP102_ADDRESS_GND;

static i2c_status_t read_register(uint8_t reg, uint16_t *value)
{
    uint8_t bytes[2];

    i2c_status_t status = i2c_write(device_address, &reg, 1U);   /* set the pointer register */
    if (status == I2C_OK)
    {
        status = i2c_read(device_address, bytes, 2U);            /* most significant byte first */
    }
    if (status == I2C_OK)
    {
        *value = (uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
    }
    return status;
}

i2c_status_t tmp102_init(uint8_t address)
{
    uint16_t configuration;

    device_address = address;
    /* Any answer proves that the sensor is there. After power-up, it reads 0x60A0 (Tables 6-10, 6-11). */
    return read_register(REG_CONFIGURATION, &configuration);
}

i2c_status_t tmp102_read_centi_celsius(int32_t *centi_celsius)
{
    uint16_t raw;

    i2c_status_t status = read_register(REG_TEMPERATURE, &raw);
    if (status == I2C_OK)
    {
        /* 12-bit two's complement in bits 15:4, the lower 4 bits are 0 (Tables 6-8, 6-9).
           As int16_t, the value is 16 times the count, so dividing by 16 is exact. */
        int32_t counts = (int32_t)(int16_t)raw / 16;

        /* one count = 0.0625 C = 6.25 hundredths */
        *centi_celsius = (counts * 625) / 100;
    }
    return status;
}
