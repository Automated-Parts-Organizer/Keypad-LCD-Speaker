/******************************************************************************
* audio.h - Load a WAV file from the SD card into memory and play it on the
* DAC (P14.8 -> amp A+).
*
audio_load_wav() reads the whole clip into RAM (needs the SD card).
audio_play() starts a timer that hands the DAC one sample per tick.
******************************************************************************/
#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <stdint.h>

#define AUDIO_VOLUME_DIV    (8) //ok this is the volume divider. it is at 8 for now, but i might honestly change it to 1 for the day of the expo to make it as loud as possible for the loud atrium

/* Longest clip that fits in memory: 32000 samples = 2.0 s at 16 kHz.
 * Longer files are cut off at this length. */
#define AUDIO_MAX_SAMPLES   (32000U)

void audio_init(void);                  /* set up the DAC */
void audio_make_beep(void);             /* put a 0.3 s test beep in memory */
int  audio_load_wav(const char *path);  /* 0 = OK, -1 = error (reason printed) */
void audio_play(void);                  /* start playing what is in memory */
bool audio_is_busy(void);               /* true while still playing */

#endif /* AUDIO_H */
