/******************************************************************************
* sound.c - Simple front door to the audio code (audio.c + sd_spi.c + FatFs).

this is the interface for KeypadToLCD to use. it does checks like if the card is ready or if something is playing already or etc.
******************************************************************************/
#include "sound.h"
#include "audio.h"
#include "sd_spi.h"
#include "ff.h"
#include <stdio.h>

static FATFS s_fs;                      /* FatFs's notes about the card */
static bool  s_card_ready = false;

int sound_init(void) //this gets called once during startup in main
{
    audio_init();                       //sets up DAC pm 14.8. Even if card fails, beeps still technically work

    FRESULT fr = f_mount(&s_fs, "", 1U); //&s_fs is the address of the SD card, "" is which drive where empty means the default (only) drive, 1U means mount now. 0 means FF waits until first file is opened. If result is 0, all good. 3 means not ready, 13 means not FAT32
    if (fr != FR_OK) //if not 0 (FR_OK)
    {
        s_card_ready = false; //make sure global variable knows it is NOT ready
        return -1; //return error
    }
    s_card_ready = true; //update global variable to reflect that
    return 0; //return all good
}

int sound_play(const char *file) //this is the function that gets called to play a sound from the card
{
    if (!s_card_ready) //check the global variable
    {
        return -1;
    }
    sound_wait();                    //wait for any sound thats still playing to finish. there is only ONE sound buffer in memory (audio.c) and loading a new file while old is playing would overwrite samples the espeaker is still reading, so it would be garbage mix
    if (audio_load_wav(file) != 0) //load the wav file and check if it fails
    {
        return -1; //audio.c will print debug
    }
    audio_play(); //start the systick timer which feeds the DAC one sample at a time. audio_play returns immediately, so sound play will return as well and LCD code can keep running
    return 0; //return standard
}

void sound_beep(void) //basically just check the speaker
{
    sound_wait(); //wait until everything else done
    audio_make_beep(); //calculates a 1kHz tone into the buffer instead of reading a file
    audio_play(); //then just play the audio (a beep)
}

bool sound_is_busy(void)
{
    return audio_is_busy(); //passes it to audio.c
}

void sound_wait(void)
{
    while (audio_is_busy()) //normal busy wait loop. keep asking if audio is still playing. only return when done. important that we are using VOLATILE variables here #embeddedknowledge
    {
    }
}

void audio_selftest(const char *file) //a startup test
{
    sound_beep(); //play the beep
    sound_wait(); //wait
    sd_delay_ms(300U);
    //if i hear this, the DAC amp, and speaker work
    if (sound_play(file) == 0)
    {
        sound_wait();
    }
    //play a the file and wait for it to finish. if I hear it, SD card, FatFs, and WAV reader all work as well
}
