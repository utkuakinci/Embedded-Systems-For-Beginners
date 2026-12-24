/*
 * Driver for a 128 x 64 SSD1306 OLED module on I2C.
 *
 * Drawing functions only change a frame buffer in RAM. oled_show() sends the
 * whole buffer to the display in one I2C transfer. Like the TMP102 driver, it
 * only uses the functions in i2c.h, so both share the same bus.
 *
 * SSD1306 facts from the Solomon Systech datasheet, Rev 1.1.
 */

#ifndef OLED_H
#define OLED_H

#include <stdint.h>
#include "i2c.h"

#define OLED_WIDTH      128U
#define OLED_HEIGHT     64U
#define OLED_ADDRESS    0x3CU                /* SA0 low (datasheet, 8.1.5). Some modules use 0x3D */

/* Sends the setup commands and switches the display on. */
i2c_status_t oled_init(void);

/* Clears the frame buffer. */
void oled_clear(void);

/* Sets one pixel. Pixels outside the screen are ignored. */
void oled_pixel(uint32_t x, uint32_t y);

/* Draws text with its top-left corner at (x, y). Each character is 6 x 8 pixels
   times `scale`. Lower-case letters are shown as capitals. */
void oled_text(uint32_t x, uint32_t y, const char *text, uint32_t scale);

/* Sends the frame buffer to the display: 1025 bytes, about 92 ms at 100 kHz. */
i2c_status_t oled_show(void);

#endif
