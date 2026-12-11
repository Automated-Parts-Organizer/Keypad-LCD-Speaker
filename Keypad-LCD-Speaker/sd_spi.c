//DISCLAIMER: Lots of this file is AI generated. mainly reading the SD itself. Lots of the SPI protocols I was able to do just like we did in lab but implementing with SD I had to use claude a lot for this. 
//I am obviously still going to go through it and annotate everything and make sure to understand it all

/******************************************************************************
* sd_spi.c - microSD card driver, SPI mode, bit-banged on plain GPIO pins.
*
* "Bit-banged" means the CPU wiggles the clock and data pins itself instead of
* using the chip's SPI hardware. It is slower (about 2 MHz here) but needs no
* Device Configurator setup, so it is the easiest way to get a first result.
* A 2-second clip still loads in well under a second. We can switch to the
* hardware SPI later without changing any code above this file.
*
* Based on the standard SD-card-over-SPI sequence (the same one used by
* ChaN's FatFs sample drivers).
******************************************************************************/
#include "sd_spi.h"
#include "cybsp.h"
#include "xmc_gpio.h"
#include <stdbool.h>
#include <stdio.h>

/*=============================================================================
* PIN SETTINGS  -  change these if you wire differently
*============================================================================*/
/* 0 = SD breakout on the breadboard (default)
 * 1 = the microSD slot built into the Relax Kit (no wiring needed) */
#define SD_USE_ONBOARD_SLOT   (0)

#if SD_USE_ONBOARD_SLOT
/* Built-in slot, from the Relax Kit user manual (SPI-mode pins) */
#define SD_CS_PORT    XMC_GPIO_PORT4
#define SD_CS_PIN     (1U)
#define SD_SCK_PORT   XMC_GPIO_PORT3
#define SD_SCK_PIN    (6U)
#define SD_MOSI_PORT  XMC_GPIO_PORT3
#define SD_MOSI_PIN   (5U)
#define SD_MISO_PORT  XMC_GPIO_PORT4
#define SD_MISO_PIN   (0U)
#else
/* Breakout board, wired to header X2 (pins not used by anything on the kit) */
#define SD_CS_PORT    XMC_GPIO_PORT3
#define SD_CS_PIN     (0U)
#define SD_SCK_PORT   XMC_GPIO_PORT3
#define SD_SCK_PIN    (4U)
#define SD_MOSI_PORT  XMC_GPIO_PORT0
#define SD_MOSI_PIN   (11U)
#define SD_MISO_PORT  XMC_GPIO_PORT0
#define SD_MISO_PIN   (9U)
#endif

/* Clock speeds. Cards must be woken up at <= 400 kHz. */
#define SD_SLOW_HZ    (250000U)
#define SD_FAST_HZ    (2000000U)

/*=============================================================================
* SD command numbers
*============================================================================*/
#define CMD0    (0U)            /* GO_IDLE_STATE: reset */
#define CMD1    (1U)            /* SEND_OP_COND (very old MMC cards) */
#define ACMD41  (0x80U | 41U)   /* SD_SEND_OP_COND: "wake up" (app command) */
#define CMD8    (8U)            /* SEND_IF_COND: voltage check */
#define CMD12   (12U)           /* STOP_TRANSMISSION */
#define CMD16   (16U)           /* SET_BLOCKLEN */
#define CMD17   (17U)           /* READ_SINGLE_BLOCK */
#define CMD18   (18U)           /* READ_MULTIPLE_BLOCK */
#define CMD24   (24U)           /* WRITE_BLOCK */
#define CMD55   (55U)           /* APP_CMD: "next command is an app command" */
#define CMD58   (58U)           /* READ_OCR: tells us SDHC or not */

/* Card type flags */
#define CT_MMC    (0x01U)
#define CT_SDC1   (0x02U)
#define CT_SDC2   (0x04U)
#define CT_BLOCK  (0x08U)       /* addresses are block numbers (SDHC/SDXC) */

static uint8_t  s_card_type = 0U;
static uint32_t s_half_period = 0U;   /* CPU cycles per half clock period */

/*=============================================================================
* Timing (DWT cycle counter: counts CPU clock cycles, independent of SysTick)
*============================================================================*/
//turns on DWT cycle counter, which is built into ARM core and goes up by 1 every CPU clock tick. This file doesnt use systick, it has to use DWT. because systick can only be used by 1 thing per board.
static void timer_init(void)
{
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U)
    {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0U;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
}

//busy waits until the cycle counter has advanced by n ticks. it stretches each half of the SPI clock signal to the correct length
static inline void wait_cycles(uint32_t n)
{
    uint32_t start = DWT->CYCCNT;
    while ((DWT->CYCCNT - start) < n)
    {
    }
}

//it answers if ms milliseconds have passed since start. it does it by comparing cycle counts. the card commands use it so code can give up rather than waiting forever on a card if it doesnt respond
static bool timed_out(uint32_t start, uint32_t ms)
{
    return (DWT->CYCCNT - start) >= (ms * (SystemCoreClock / 1000U));
}

//regular millisecond delay. it is the one timer thing that other files may use
void sd_delay_ms(uint32_t ms)
{
    timer_init();
    while (ms-- > 0U)
    {
        wait_cycles(SystemCoreClock / 1000U);
    }
}

//calculates how many CPU ticks each half of SPI should last.
static void set_speed(uint32_t hz)
{
    s_half_period = SystemCoreClock / (2U * hz);
}

/*=============================================================================
* Bit-banged SPI, mode 0 (clock idles low, data read on the rising edge)
*============================================================================*/
//set CS, CLK, and MOSI to push pull outputs and set MISO to input with pull up
static void pins_init(void)
{
    XMC_GPIO_SetOutputHigh(SD_CS_PORT, SD_CS_PIN);
    XMC_GPIO_SetOutputLow(SD_SCK_PORT, SD_SCK_PIN);
    XMC_GPIO_SetOutputHigh(SD_MOSI_PORT, SD_MOSI_PIN);

    XMC_GPIO_SetMode(SD_CS_PORT,   SD_CS_PIN,   XMC_GPIO_MODE_OUTPUT_PUSH_PULL);
    XMC_GPIO_SetMode(SD_SCK_PORT,  SD_SCK_PIN,  XMC_GPIO_MODE_OUTPUT_PUSH_PULL);
    XMC_GPIO_SetMode(SD_MOSI_PORT, SD_MOSI_PIN, XMC_GPIO_MODE_OUTPUT_PUSH_PULL);
    XMC_GPIO_SetMode(SD_MISO_PORT, SD_MISO_PIN, XMC_GPIO_MODE_INPUT_PULL_UP);
}

//use SPI. for each of the 8 bits for the next outgoing on MOSI, raise the clock, read the card's bit on MISO, and lower clock. Just like we learned in class. This uses the pins instead of the chips SPI hardware
static uint8_t spi_xfer(uint8_t out)
{
    uint8_t in = 0U;

    for (uint8_t bit = 0U; bit < 8U; bit++)
    {
        if ((out & 0x80U) != 0U)
        {
            XMC_GPIO_SetOutputHigh(SD_MOSI_PORT, SD_MOSI_PIN);
        }
        else
        {
            XMC_GPIO_SetOutputLow(SD_MOSI_PORT, SD_MOSI_PIN);
        }
        out = (uint8_t)(out << 1);

        wait_cycles(s_half_period);
        XMC_GPIO_SetOutputHigh(SD_SCK_PORT, SD_SCK_PIN);

        in = (uint8_t)(in << 1);
        if (XMC_GPIO_GetInput(SD_MISO_PORT, SD_MISO_PIN) != 0U)
        {
            in |= 1U;
        }

        wait_cycles(s_half_period);
        XMC_GPIO_SetOutputLow(SD_SCK_PORT, SD_SCK_PIN);
    }
    return in;
}

/*=============================================================================
* Card select / command helpers
*============================================================================*/
//raises CS to tell the card it is done talking, then send the extra byte of clock pulses for MISO
static void deselect(void)
{
    XMC_GPIO_SetOutputHigh(SD_CS_PORT, SD_CS_PIN);
    (void)spi_xfer(0xFFU);              /* extra clocks so the card lets go of MISO */
}

//keep reading until card answers 0xff
static bool wait_ready(uint32_t ms)
{
    uint32_t start = DWT->CYCCNT;
    do
    {
        if (spi_xfer(0xFFU) == 0xFFU)
        {
            return true;
        }
    } while (!timed_out(start, ms));
    return false;
}

//lower CS to start talking
static bool select_card(void)
{
    XMC_GPIO_SetOutputLow(SD_CS_PORT, SD_CS_PIN);
    (void)spi_xfer(0xFFU);
    if (wait_ready(500U))
    {
        return true;
    }
    deselect();
    return false;
}

//sends a 6-byte SD command: command number, 4-byte argument, and checksum byte. then waits for reply
static uint8_t send_cmd(uint8_t cmd, uint32_t arg)
{
    uint8_t res;
    uint8_t crc = 0x01U;

    if ((cmd & 0x80U) != 0U)            /* app command: send CMD55 first */
    {
        cmd &= 0x7FU;
        res = send_cmd(CMD55, 0U);
        if (res > 1U)
        {
            return res;
        }
    }

    if (cmd != CMD12)
    {
        deselect();
        if (!select_card())
        {
            return 0xFFU;
        }
    }

    (void)spi_xfer((uint8_t)(0x40U | cmd));
    (void)spi_xfer((uint8_t)(arg >> 24));
    (void)spi_xfer((uint8_t)(arg >> 16));
    (void)spi_xfer((uint8_t)(arg >> 8));
    (void)spi_xfer((uint8_t)arg);
    if (cmd == CMD0)
    {
        crc = 0x95U;                    /* only these two need a real checksum */
    }
    if (cmd == CMD8)
    {
        crc = 0x87U;
    }
    (void)spi_xfer(crc);

    if (cmd == CMD12)
    {
        (void)spi_xfer(0xFFU);          /* skip a stuff byte */
    }

    uint8_t tries = 10U;                /* reply arrives within 8 bytes */
    do
    {
        res = spi_xfer(0xFFU);
    } while (((res & 0x80U) != 0U) && (--tries > 0U));

    return res;
}

//wait for the card start token and then read len byts into buf
static bool receive_block(uint8_t *buf, uint32_t len)
{
    uint8_t token;
    uint32_t start = DWT->CYCCNT;

    do                                  /* wait for "data starts now" token 0xFE */
    {
        token = spi_xfer(0xFFU);
    } while ((token == 0xFFU) && !timed_out(start, 200U));

    if (token != 0xFEU)
    {
        return false;
    }
    for (uint32_t i = 0U; i < len; i++)
    {
        buf[i] = spi_xfer(0xFFU);
    }
    (void)spi_xfer(0xFFU);              /* discard 2-byte CRC */
    (void)spi_xfer(0xFFU);
    return true;
}

//wait until card is ready and send the start token and the 512 data bytes
static bool send_block(const uint8_t *buf)
{
    if (!wait_ready(500U))
    {
        return false;
    }
    (void)spi_xfer(0xFEU);              /* "data starts now" token */
    for (uint32_t i = 0U; i < 512U; i++)
    {
        (void)spi_xfer(buf[i]);
    }
    (void)spi_xfer(0xFFU);              /* dummy CRC */
    (void)spi_xfer(0xFFU);
    return ((spi_xfer(0xFFU) & 0x1FU) == 0x05U);   /* 0x05 = data accepted */
}

/*=============================================================================
* Public functions
*============================================================================*/
//normal initializer. 
int sd_init(void)
{
    uint8_t ocr[4];
    uint8_t r;
    uint8_t type = 0U;
    uint32_t start;

    timer_init();
    pins_init();
    set_speed(SD_SLOW_HZ);
    sd_delay_ms(10U);

    /* Step 1: at least 74 clock pulses with CS high, so the card wakes up */
    XMC_GPIO_SetOutputHigh(SD_CS_PORT, SD_CS_PIN);
    for (uint8_t i = 0U; i < 10U; i++)
    {
        (void)spi_xfer(0xFFU);
    }

    /* Step 2: CMD0 = reset into SPI mode */
    r = send_cmd(CMD0, 0U);
    printf("    CMD0   (reset)          -> 0x%02X  (want 0x01)\r\n", r);

    if (r == 0x01U)
    {
        /* Step 3: CMD8 = voltage check (only newer cards understand it) */
        r = send_cmd(CMD8, 0x1AAU);
        printf("    CMD8   (voltage check)  -> 0x%02X  (want 0x01)\r\n", r);

        if (r == 0x01U)
        {
            for (uint8_t i = 0U; i < 4U; i++)
            {
                ocr[i] = spi_xfer(0xFFU);
            }
            if ((ocr[2] == 0x01U) && (ocr[3] == 0xAAU))
            {
                /* Step 4: ACMD41 repeatedly until the card says "ready" (0x00) */
                start = DWT->CYCCNT;
                do
                {
                    r = send_cmd(ACMD41, 1UL << 30);
                } while ((r != 0U) && !timed_out(start, 1000U));
                printf("    ACMD41 (wake up)        -> 0x%02X  (want 0x00)\r\n", r);

                /* Step 5: CMD58 tells us whether it is SDHC (block addressed) */
                if ((r == 0U) && (send_cmd(CMD58, 0U) == 0U))
                {
                    for (uint8_t i = 0U; i < 4U; i++)
                    {
                        ocr[i] = spi_xfer(0xFFU);
                    }
                    type = ((ocr[0] & 0x40U) != 0U) ? (CT_SDC2 | CT_BLOCK) : CT_SDC2;
                }
            }
        }
        else
        {
            /* Very old card (SD v1 or MMC) */
            uint8_t cmd;
            if (send_cmd(ACMD41, 0U) <= 1U)
            {
                type = CT_SDC1;
                cmd = ACMD41;
            }
            else
            {
                type = CT_MMC;
                cmd = CMD1;
            }
            start = DWT->CYCCNT;
            do
            {
                r = send_cmd(cmd, 0U);
            } while ((r != 0U) && !timed_out(start, 1000U));
            if (r != 0U)
            {
                type = 0U;
            }
        }

        /* Byte-addressed cards need the block size set to 512 */
        if ((type != 0U) && ((type & CT_BLOCK) == 0U))
        {
            if (send_cmd(CMD16, 512U) != 0U)
            {
                type = 0U;
            }
        }
    }

    deselect();
    s_card_type = type;

    if (type == 0U)
    {
        printf("    Card did NOT initialize.\r\n");
        return -1;
    }

    printf("    Card ready (%s)\r\n", ((type & CT_BLOCK) != 0U) ? "SDHC/SDXC" : "SDSC");
    set_speed(SD_FAST_HZ);
    return 0;
}

//read 512 byte blocks starting at sector. it uses command 17 which is read single block. or it uses cmd 18 which is read multiple. then uses cmd12 to stop. older cards want byte address instead of block number, so multiplies by 512 for those
int sd_read_blocks(uint8_t *buf, uint32_t sector, uint32_t count)
{
    if ((s_card_type == 0U) || (count == 0U))
    {
        return -1;
    }
    if ((s_card_type & CT_BLOCK) == 0U)
    {
        sector *= 512U;                 /* old cards want a byte address */
    }

    if (count == 1U)
    {
        if ((send_cmd(CMD17, sector) == 0U) && receive_block(buf, 512U))
        {
            count = 0U;
        }
    }
    else
    {
        if (send_cmd(CMD18, sector) == 0U)
        {
            do
            {
                if (!receive_block(buf, 512U))
                {
                    break;
                }
                buf += 512U;
            } while (--count > 0U);
            (void)send_cmd(CMD12, 0U);
        }
    }

    deselect();
    return (count == 0U) ? 0 : -1;
}

//writes blocks with CMD24 which is write single block. FatFs needs this
int sd_write_blocks(const uint8_t *buf, uint32_t sector, uint32_t count)
{
    if ((s_card_type == 0U) || (count == 0U))
    {
        return -1;
    }

    while (count > 0U)
    {
        uint32_t addr = ((s_card_type & CT_BLOCK) != 0U) ? sector : (sector * 512U);
        if ((send_cmd(CMD24, addr) != 0U) || !send_block(buf))
        {
            break;
        }
        buf += 512U;
        sector++;
        count--;
    }

    deselect();
    return (count == 0U) ? 0 : -1;
}

//selects the card and waits until it finishes any internal work, then deselects. FatFs needs this
int sd_sync(void)
{
    int result = select_card() ? 0 : -1;
    deselect();
    return result;
}
