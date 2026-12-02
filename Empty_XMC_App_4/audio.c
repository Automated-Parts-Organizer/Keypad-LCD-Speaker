/******************************************************************************
* audio.c - WAV loader + DAC player. See audio.h for the big picture.
*
* Playback uses SysTick as the sample clock (16,000 ticks per second for a
* 16 kHz file). Later we will move this to a hardware timer + DMA.
******************************************************************************/
#include "audio.h"
#include "cybsp.h"
#include "xmc_dac.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>

#define AUDIO_DAC_CH    (0U)        /* DAC channel 0 = pin P14.8 */
#define DAC_MID         (2048)      /* middle of 0..4095 = speaker at rest */

/* The clip in memory, already converted to DAC numbers (0..4095) */
static uint16_t s_buf[AUDIO_MAX_SAMPLES];
static uint32_t s_loaded_len  = 0U;
static uint32_t s_loaded_rate = 16000U;

/* Playback state, shared with the interrupt */
static volatile uint32_t s_pos = 0U;
static volatile uint32_t s_len = 0U;
static volatile bool     s_playing = false;

/* Kept static (not on the stack): the stack is only 2 KB */
static FIL     s_file;
static uint8_t s_chunk[512];

typedef struct
{
    uint16_t format;        /* 1 = plain PCM */
    uint16_t channels;
    uint16_t bits;
    uint32_t rate;
    uint32_t data_size;     /* bytes of sound data */
} wav_info_t;

/*=============================================================================
* Helpers
*============================================================================*/
static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Convert a 16-bit sample (-32768..32767) to a DAC number (0..4095), with volume */
static uint16_t to_dac(int32_t s16)
{
    int32_t v = DAC_MID + ((s16 / 16) / AUDIO_VOLUME_DIV);
    if (v < 0)
    {
        v = 0;
    }
    if (v > 4095)
    {
        v = 4095;
    }
    return (uint16_t)v;
}

/*=============================================================================
* Setup
*============================================================================*/
void audio_init(void)
{
    /* Re-configure DAC channel 0 for "take numbers from me" mode.
     * (The Device Configurator set it up for the sine pattern; we override that.) */
    XMC_DAC_CH_CONFIG_t cfg =
    {
        .output_offset   = 0U,
        .data_type       = XMC_DAC_CH_DATA_TYPE_UNSIGNED,
        .output_scale    = XMC_DAC_CH_OUTPUT_SCALE_NONE,
        .output_negation = XMC_DAC_CH_OUTPUT_NEGATION_DISABLED,
    };

    XMC_DAC_Enable(XMC_DAC0);
    XMC_DAC_CH_Init(XMC_DAC0, AUDIO_DAC_CH, &cfg);
    XMC_DAC_CH_StartSingleValueMode(XMC_DAC0, AUDIO_DAC_CH);
    XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, DAC_MID);
}

void audio_make_beep(void)
{
    /* One cycle of a sine wave in 16 steps. At 16 kHz that is a 1 kHz tone. */
    static const int16_t sine16[16] =
    {
        0, 12539, 23170, 30273, 32767, 30273, 23170, 12539,
        0, -12539, -23170, -30273, -32767, -30273, -23170, -12539
    };
    uint32_t n = 4800U;                 /* 0.3 s at 16 kHz */

    for (uint32_t i = 0U; i < n; i++)
    {
        s_buf[i] = to_dac(sine16[i & 15U]);
    }
    s_loaded_len  = n;
    s_loaded_rate = 16000U;
}

/*=============================================================================
* WAV loading
*
* A WAV file is a list of labeled "chunks". We need two of them:
*   "fmt "  - the settings (sample rate, mono/stereo, 8/16 bit)
*   "data"  - the actual samples
* Other chunks (some programs add a "LIST" chunk with tags) are skipped.
*============================================================================*/
static int wav_find_data(wav_info_t *w)
{
    uint8_t  hdr[16];
    UINT     br;
    bool     have_fmt = false;

    if ((f_read(&s_file, hdr, 12U, &br) != FR_OK) || (br != 12U) ||
        (memcmp(hdr, "RIFF", 4) != 0) || (memcmp(hdr + 8, "WAVE", 4) != 0))
    {
        printf("    Not a WAV file (no RIFF/WAVE label)\r\n");
        return -1;
    }

    for (;;)
    {
        if ((f_read(&s_file, hdr, 8U, &br) != FR_OK) || (br != 8U))
        {
            printf("    WAV file ended before the sound data\r\n");
            return -1;
        }

        uint32_t size = rd32(hdr + 4);
        uint32_t skip = size + (size & 1U);     /* chunks are padded to even size */

        if (memcmp(hdr, "fmt ", 4) == 0)
        {
            if ((size < 16U) || (f_read(&s_file, hdr, 16U, &br) != FR_OK) || (br != 16U))
            {
                printf("    Bad 'fmt ' section\r\n");
                return -1;
            }
            w->format   = rd16(hdr + 0);
            w->channels = rd16(hdr + 2);
            w->rate     = rd32(hdr + 4);
            w->bits     = rd16(hdr + 14);
            have_fmt    = true;
            skip       -= 16U;
        }
        else if (memcmp(hdr, "data", 4) == 0)
        {
            if (!have_fmt)
            {
                printf("    'data' came before 'fmt '\r\n");
                return -1;
            }
            w->data_size = size;
            return 0;                           /* file is now at the first sample */
        }

        if (skip > 0U)
        {
            if (f_lseek(&s_file, f_tell(&s_file) + skip) != FR_OK)
            {
                return -1;
            }
        }
    }
}

int audio_load_wav(const char *path)
{
    wav_info_t w;
    UINT       br;
    FRESULT    fr;

    s_loaded_len = 0U;

    fr = f_open(&s_file, path, FA_READ);
    if (fr != FR_OK)
    {
        printf("    Could not open %s (FatFs error %d)\r\n", path, (int)fr);
        return -1;
    }

    if (wav_find_data(&w) != 0)
    {
        (void)f_close(&s_file);
        return -1;
    }

    printf("    %s: %lu Hz, %u channel(s), %u-bit\r\n",
           path, (unsigned long)w.rate, (unsigned)w.channels, (unsigned)w.bits);

    if ((w.format != 1U) || (w.channels != 1U) || ((w.bits != 16U) && (w.bits != 8U)) ||
        (w.rate < 4000U) || (w.rate > 48000U))
    {
        printf("    Unsupported format. Re-export as WAV, mono, 16-bit PCM, 16000 Hz.\r\n");
        (void)f_close(&s_file);
        return -1;
    }

    uint32_t bytes_per_sample = w.bits / 8U;
    uint32_t total = w.data_size / bytes_per_sample;
    if (total > AUDIO_MAX_SAMPLES)
    {
        printf("    Clip is longer than memory holds; playing the first %lu samples\r\n",
               (unsigned long)AUDIO_MAX_SAMPLES);
        total = AUDIO_MAX_SAMPLES;
    }

    /* Read 512 bytes at a time and convert each sample to a DAC number */
    uint32_t n = 0U;
    while (n < total)
    {
        uint32_t want = (total - n) * bytes_per_sample;
        if (want > sizeof(s_chunk))
        {
            want = sizeof(s_chunk);
        }
        fr = f_read(&s_file, s_chunk, (UINT)want, &br);
        if ((fr != FR_OK) || (br == 0U))
        {
            break;
        }
        for (uint32_t i = 0U; (i + bytes_per_sample) <= br; i += bytes_per_sample)
        {
            int32_t s;
            if (bytes_per_sample == 2U)
            {
                s = (int16_t)rd16(&s_chunk[i]);
            }
            else
            {
                s = ((int32_t)s_chunk[i] - 128) * 256;  /* 8-bit WAVs are 0..255 */
            }
            s_buf[n++] = to_dac(s);
        }
    }
    (void)f_close(&s_file);

    if (n == 0U)
    {
        printf("    No sound data could be read (FatFs error %d)\r\n", (int)fr);
        return -1;
    }

    s_loaded_len  = n;
    s_loaded_rate = w.rate;
    printf("    Loaded %lu samples = %lu ms of sound\r\n",
           (unsigned long)n, (unsigned long)((n * 1000U) / w.rate));
    return 0;
}

/*=============================================================================
* Playback
*============================================================================*/
void audio_play(void)
{
    if (s_loaded_len == 0U)
    {
        return;
    }
    SysTick->CTRL = 0U;                 /* stop any playback in progress */
    s_pos     = 0U;
    s_len     = s_loaded_len;
    s_playing = true;
    (void)SysTick_Config(SystemCoreClock / s_loaded_rate);
}

bool audio_is_busy(void)
{
    return s_playing;
}

/* Runs once per sample (e.g. 16,000 times a second): one flipbook page */
void SysTick_Handler(void)
{
    if (!s_playing)
    {
        SysTick->CTRL = 0U;
        return;
    }

    XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, s_buf[s_pos]);
    s_pos++;

    if (s_pos >= s_len)
    {
        s_playing = false;
        XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, DAC_MID);  /* speaker back to rest */
        SysTick->CTRL = 0U;
    }
}
