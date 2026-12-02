/******************************************************************************
* diskio.c - The "glue" between FatFs (the file system library) and our SD
* card driver. FatFs only knows "read block N" / "write block N"; this file
* tells it how to do that with sd_spi.c.
*
* This REPLACES the template diskio.c that comes in the FatFs download.
* Do not copy FatFs's own diskio.c into the project.
******************************************************************************/
#include "ff.h"
#include "diskio.h"
#include "sd_spi.h"

static DSTATUS s_status = STA_NOINIT;

DSTATUS disk_status(BYTE pdrv)
{
    return (pdrv == 0U) ? s_status : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0U)
    {
        return STA_NOINIT;
    }
    if (sd_init() == 0)
    {
        s_status &= (DSTATUS)~STA_NOINIT;
    }
    return s_status;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if ((pdrv != 0U) || (count == 0U))
    {
        return RES_PARERR;
    }
    if ((s_status & STA_NOINIT) != 0U)
    {
        return RES_NOTRDY;
    }
    return (sd_read_blocks(buff, (uint32_t)sector, (uint32_t)count) == 0) ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if ((pdrv != 0U) || (count == 0U))
    {
        return RES_PARERR;
    }
    if ((s_status & STA_NOINIT) != 0U)
    {
        return RES_NOTRDY;
    }
    return (sd_write_blocks(buff, (uint32_t)sector, (uint32_t)count) == 0) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    (void)buff;
    if (pdrv != 0U)
    {
        return RES_PARERR;
    }
    if ((s_status & STA_NOINIT) != 0U)
    {
        return RES_NOTRDY;
    }
    if (cmd == CTRL_SYNC)
    {
        return (sd_sync() == 0) ? RES_OK : RES_ERROR;
    }
    return RES_PARERR;                  /* other requests only matter for formatting */
}

/* FatFs asks for the time when it writes a file. The board has no clock set,
 * so every file gets stamped 2026-01-01 00:00:00. */
DWORD get_fattime(void)
{
    return ((DWORD)(2026U - 1980U) << 25) | ((DWORD)1U << 21) | ((DWORD)1U << 16);
}
