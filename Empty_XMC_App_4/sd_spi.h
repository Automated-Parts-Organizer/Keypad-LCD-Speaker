/******************************************************************************
* sd_spi.h - Talk to a microSD card over SPI (bit-banged GPIO).
*
* Pin choice lives at the top of sd_spi.c.
******************************************************************************/
#ifndef SD_SPI_H
#define SD_SPI_H

#include <stdint.h>

/* Wake the card up and get it ready. Prints each step over UART.
 * Returns 0 on success, -1 on failure. */
int  sd_init(void);

/* Read / write whole 512-byte blocks ("lockers"). Return 0 on success. */
int  sd_read_blocks(uint8_t *buf, uint32_t sector, uint32_t count);
int  sd_write_blocks(const uint8_t *buf, uint32_t sector, uint32_t count);

/* Wait until the card has finished any internal write. Return 0 on success. */
int  sd_sync(void);

/* Simple busy-wait delay (uses the CPU cycle counter, not SysTick). */
void sd_delay_ms(uint32_t ms);

#endif /* SD_SPI_H */
