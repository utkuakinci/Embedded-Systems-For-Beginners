/*
 * I2C1 controller driver: PB8 = SCL (D15), PB9 = SDA (D14), 100 kHz.
 *
 * Every function waits until the transfer is finished, and gives up after a
 * few milliseconds instead of hanging when the bus is broken.
 */

#ifndef I2C_H
#define I2C_H

#include <stdint.h>

typedef enum
{
    I2C_OK = 0,
    I2C_NACK,        /* no device answered at this address */
    I2C_TIMEOUT,     /* a step didn't finish in time */
    I2C_BUSY         /* SDA or SCL is held low */
} i2c_status_t;

/* Sets up PB8 and PB9 and switches I2C1 on. Assumes a 16 MHz APB1 clock. */
void i2c_init(void);

/* Sends `length` bytes to the device with the 7-bit `address`. */
i2c_status_t i2c_write(uint8_t address, const uint8_t *data, uint32_t length);

/* Receives `length` bytes (1 or more) from the device with the 7-bit `address`. */
i2c_status_t i2c_read(uint8_t address, uint8_t *data, uint32_t length);

#endif
