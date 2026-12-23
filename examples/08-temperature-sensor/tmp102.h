/*
 * Driver for the TI TMP102 temperature sensor (datasheet SBOS397).
 *
 * The driver only uses the functions in i2c.h. It doesn't know which pins or
 * which I2C peripheral are used, so it works unchanged on another board.
 */

#ifndef TMP102_H
#define TMP102_H

#include <stdint.h>
#include "i2c.h"

/* The 7-bit address depends on the ADD0 pin (datasheet, Table 6-4) */
#define TMP102_ADDRESS_GND  0x48U
#define TMP102_ADDRESS_VCC  0x49U
#define TMP102_ADDRESS_SDA  0x4AU
#define TMP102_ADDRESS_SCL  0x4BU

/* Checks that a TMP102 answers at `address` and remembers the address. */
i2c_status_t tmp102_init(uint8_t address);

/* Reads the newest temperature in hundredths of a degree Celsius: 2356 = 23.56 C. */
i2c_status_t tmp102_read_centi_celsius(int32_t *centi_celsius);

#endif
