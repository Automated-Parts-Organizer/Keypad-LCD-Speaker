/******************************************************************************
* sound.c - Simple front door to the audio code (audio.c + sd_spi.c + FatFs).
******************************************************************************/
#include "sound.h"
#include "audio.h"
#include "sd_spi.h"
#include "ff.h"
#include <stdio.h>

static FATFS s_fs;                      /* FatFs's notes about the card */
static bool  s_card_ready = false;

int sound_init(void)
{
    audio_init();                       /* DAC on P14.8 */

    FRESULT fr = f_mount(&s_fs, "", 1U);
    if (fr != FR_OK)
    {
        printf("[sound] SD card mount FAILED (FatFs error %d). Beeps still work.\r\n", (int)fr);
        s_card_ready = false;
        return -1;
    }
    printf("[sound] Ready (SD card mounted)\r\n");
    s_card_ready = true;
    return 0;
}

int sound_play(const char *file)
{
    if (!s_card_ready)
    {
        printf("[sound] Can't play %s: SD card not ready\r\n", file);
        return -1;
    }
    sound_wait();                       /* don't swap pages mid-flipbook */
    if (audio_load_wav(file) != 0)
    {
        return -1;                      /* audio.c already printed why */
    }
    audio_play();
    return 0;
}

void sound_beep(void)
{
    sound_wait();
    audio_make_beep();
    audio_play();
}

bool sound_is_busy(void)
{
    return audio_is_busy();
}

void sound_wait(void)
{
    while (audio_is_busy())
    {
    }
}

void audio_selftest(const char *file)
{
    printf("[audio test] 1. Beep from memory (tests speaker)\r\n");
    sound_beep();
    sound_wait();
    sd_delay_ms(300U);

    printf("[audio test] 2. Playing %s from SD card (tests card + loading)\r\n", file);
    if (sound_play(file) == 0)
    {
        sound_wait();
        printf("[audio test] Done\r\n");
    }
}
