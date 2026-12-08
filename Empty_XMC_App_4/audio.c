/******************************************************************************
* audio.c - WAV loader + DAC player. See audio.h for the big picture.
*
* Playback uses SysTick as the sample clock (16,000 ticks per second for a
* 16 kHz file).
******************************************************************************/
#include "audio.h"
#include "cybsp.h"
#include "xmc_dac.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>

#define AUDIO_DAC_CH    (0U)        //DAC channel 0 is pin P14.8
#define DAC_MID         (2048)      //DAC takes 0-4095 since its 12 bit. so 2048 is middle which means speaker will be at rest (quiet) at this value

static uint16_t s_buf[AUDIO_MAX_SAMPLES]; //sound buffer w 32000 slots. The samples in here are alr converted to DAC numbers so playback doesnt have to do math, just copies
static uint32_t s_loaded_len  = 0U; //how many slots hold an actual sound rn (like 1 second clip uses 16k slots)
static uint32_t s_loaded_rate = 16000U; //sample rate from WAV file. sets how fast timer ticks

//NEED VOLATILE FOR THESE
static volatile uint32_t s_pos = 0U; //sound position, aka the index into the buffer
static volatile uint32_t s_len = 0U; //how long sound is aka where to stop
static volatile bool     s_playing = false; //keep track if a sound is playing or not

static FIL     s_file; //FatFs thing, its basically ff's notebook on the open file like where it starts and how far we are
static uint8_t s_chunk[512]; //a temp buffer for WAV data from the SD card before getting converted in DAC

//THESE ALL NEED TO BE STATIC TO AVOID USING SPACE ON THE CHIP

typedef struct
{
    uint16_t format;
    uint16_t channels;
    uint16_t bits;
    uint32_t rate;
    uint32_t data_size;
} wav_info_t;

/*=============================================================================
* Helpers. Disclaimer: these functions were claude/AI generated, and it made sense to include them. It made everything make a lot more sense and honestly easier. all comments are still made by me to help anyone understand them and to prove i read through the code as well
WAV files store multi-byte values little endian, so p[0] is LSB.
*============================================================================*/

//Example: bytes 0x80 0x3E get converted to 0x3E80 = 16000. this is for reading a 2 byte number from buffer
static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8)); //shifts p1 8 to become MSB essentially since we read in big endian
}

//this is the same thing, except for a 4 bute number. 0x80 0x3E 0x00 0x00 -> 0x00003E80 = 16000
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); //same process as before, just shift the later bits more to left since we using larger bit numbers
}

//Convert a 16-bit sample (-32768..32767) to a DAC number (0..4095)
static uint16_t to_dac(int32_t s16)
{
    int32_t v = DAC_MID + ((s16 / 16) / AUDIO_VOLUME_DIV); //squeeze the range from -32768 - 32767 to -2048 - 2047. Then divide it again by our volume divider. Ill probably change it to 1 for day of expo to make it loudest. DAC_MID shifts silence to 0
    if (v < 0) //make sure it doest go below 0
    {
        v = 0; //otherwise make it 0
    }
    if (v > 4095) //same for above 4095
    {
        v = 4095; //otherwise set it to max
    }
    return (uint16_t)v; //return the converted value
}

/*=============================================================================
* Setup
*============================================================================*/
void audio_init(void)
{

    XMC_DAC_CH_CONFIG_t cfg =
    {
        .output_offset   = 0U, //means dont add anything to our numbers
        .data_type       = XMC_DAC_CH_DATA_TYPE_UNSIGNED, //choose unsigned to match DAC function converted
        .output_scale    = XMC_DAC_CH_OUTPUT_SCALE_NONE, //turn it off since we take care of volume in to_dac
        .output_negation = XMC_DAC_CH_OUTPUT_NEGATION_DISABLED, //dont do this. dont negate it
    };

    XMC_DAC_Enable(XMC_DAC0); //turns on DAC peripheral
    XMC_DAC_CH_Init(XMC_DAC0, AUDIO_DAC_CH, &cfg); //pass in the config settings and use channel 0 which maps to P14.8
    XMC_DAC_CH_StartSingleValueMode(XMC_DAC0, AUDIO_DAC_CH); //just pass in channel 0 again
    XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, DAC_MID); //claude said i need this to make sure it starts at 2048 rather than 0? it says starting at 0 would jerk the speaker cone, making it pop. makes sense.
}

//this function is basically a test to make sure wiring works. Had claude generate it for me. Does a lot of math stuff including taking into account sine waves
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
*   fmt aka settings
*   data aka the actual samples
*============================================================================*/
static int wav_find_data(wav_info_t *w)
{
    uint8_t  hdr[16]; //scratch area for labels
    UINT     br; //the bytes read, where FatFs tells us how many bytes it actually delivered
    bool     have_fmt = false; //whether we have seen the settings part yet

    if ((f_read(&s_file, hdr, 12U, &br) != FR_OK) || (br != 12U) ||
        (memcmp(hdr, "RIFF", 4) != 0) || (memcmp(hdr + 8, "WAVE", 4) != 0)) //read the first 12 bytes and check if the read worked, if we actually read 12 bytes, bytes 0-3 are RIFF, and bytes 8-11 spell WAVE. like this is just how the file is formatted
    {
        return -1;
    }

    for (;;)
    {
        if ((f_read(&s_file, hdr, 8U, &br) != FR_OK) || (br != 8U)) //keep reading an 8 byte chunk and make sure we read okay and we got 8 bytes read
        {
            return -1;
        }

        uint32_t size = rd32(hdr + 4); //chunks length, read from bytes 4-7 of WAV file
        uint32_t skip = size + (size & 1U); //how far to jump to reach next chunk. do a bitwise & to cover padding and even or odd 

        if (memcmp(hdr, "fmt ", 4) == 0) //find the settings chunk
        {
            if ((size < 16U) || (f_read(&s_file, hdr, 16U, &br) != FR_OK) || (br != 16U)) //make sure the read worked fine
            {
                return -1;
            }

            //set the struct with settings in WAV file
            w->format   = rd16(hdr + 0);
            w->channels = rd16(hdr + 2);
            w->rate     = rd32(hdr + 4);
            w->bits     = rd16(hdr + 14);
            have_fmt    = true;
            skip       -= 16U;
        }
        else if (memcmp(hdr, "data", 4) == 0) //find the data part of it
        {
            if (!have_fmt) //make sure we have all the settings first though
            {
                return -1;
            }
            w->data_size = size; //just set the size now
            return 0;
        }

        if (skip > 0U) //for any other chunk, skip past it
        {
            if (f_lseek(&s_file, f_tell(&s_file) + skip) != FR_OK)
            {
                return -1;
            }
        }
    }
}

//this function is to actually load the whole clip
int audio_load_wav(const char *path)
{
    //initialize variables
    wav_info_t w;
    UINT       br;
    FRESULT    fr;

    s_loaded_len = 0U; //set it to empty for now. this way, if loading fails partway, audio_play will see 0 and not play half loaded bad stuff

    fr = f_open(&s_file, path, FA_READ);//open the file to read it
    if (fr != FR_OK) //make sure it read correctly
    {
        return -1;
    }

    if (wav_find_data(&w) != 0) //make sure it reads the label correctly
    {
        (void)f_close(&s_file);
        return -1;
    }

    if ((w.format != 1U) || (w.channels != 1U) || ((w.bits != 16U) && (w.bits != 8U)) ||
        (w.rate < 4000U) || (w.rate > 48000U)) //the format must be correct. must be 16 or 8 bits, must be between 4k and 48kHz, must be ints, etc.
    {
        (void)f_close(&s_file);
        return -1;
    }

    uint32_t bytes_per_sample = w.bits / 8U; //16 bits is 2 bytes per sample
    uint32_t total = w.data_size / bytes_per_sample; //divide it by 2
    if (total > AUDIO_MAX_SAMPLES) //make sure it doesnt exceed length
    {
        total = AUDIO_MAX_SAMPLES; //otherwise just keep up to 2 seconds
    }

    uint32_t n = 0U; //variable to count samples stored so far
    while (n < total) //while we havent reached the total yet
    {
        uint32_t want = (total - n) * bytes_per_sample; //the amount we want is the remaining samples multipleid by the amount of byts per sample
        if (want > sizeof(s_chunk)) //make sure it doesnt exceed size
        {
            want = sizeof(s_chunk);
        }
        fr = f_read(&s_file, s_chunk, (UINT)want, &br); //read the file
        if ((fr != FR_OK) || (br == 0U)) //make sure it read all good
        {
            break;
        }
        for (uint32_t i = 0U; (i + bytes_per_sample) <= br; i += bytes_per_sample) //iterate through
        {
            int32_t s;
            if (bytes_per_sample == 2U)
            {
                s = (int16_t)rd16(&s_chunk[i]); //for 16-bit, read the numbers. use the reading 16 bit function that claude made earlier.
            }
            else
            {
                s = ((int32_t)s_chunk[i] - 128) * 256; //if its not 2 bytes, it will be 8-bit. just subtract 128 to get -128-127 and then multiply by 256 to get into 16-bit range
            }
            s_buf[n++] = to_dac(s); //now just call the to_dac function and add it to the buffer
        }
    }
    (void)f_close(&s_file); //close files

    if (n == 0U)
    {
        return -1;
    }

    s_loaded_len  = n; //update the length
    s_loaded_rate = w.rate; //and rate
    return 0;
}

/*=============================================================================
* Playback
*============================================================================*/
void audio_play(void)
{
    if (s_loaded_len == 0U) //do nothing if nothing is loaded
    {
        return;
    }
    SysTick->CTRL = 0U; //turn systick off in case a sound is already playing
    s_pos     = 0U; //set up now at position 0
    s_len     = s_loaded_len; //stop at length
    s_playing = true; //mark playing as true
    (void)SysTick_Config(SystemCoreClock / s_loaded_rate); //now configure systick to be system clock / load rate to make sure we fire an interrupt at the perfect time
}

bool audio_is_busy(void)
{
    return s_playing;
}

void SysTick_Handler(void)
{
    if (!s_playing) //if somehow called while not playing, switch timer off and leave
    {
        SysTick->CTRL = 0U;
        return;
    }

    XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, s_buf[s_pos]); //take the next sample from buffer and put it on the DAC
    s_pos++; //move position forward

    if (s_pos >= s_len)
    {
        s_playing = false;
        XMC_DAC_CH_Write(XMC_DAC0, AUDIO_DAC_CH, DAC_MID);  /* speaker back to rest */
        SysTick->CTRL = 0U;
    }
}
