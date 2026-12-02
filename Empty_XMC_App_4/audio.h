/******************************************************************************
* audio.h - Load a WAV file from the SD card into memory and play it on the
* DAC (P14.8 -> amp A+).
*
* How it works ("load, then play"):
*   1. audio_load_wav() reads the whole clip into RAM (needs the SD card).
*   2. audio_play() starts a timer that hands the DAC one sample per tick.
*      The SD card is not touched while playing.
******************************************************************************/
#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <stdint.h>

/* Volume: bigger number = quieter. 1 = full DAC swing (too loud for the amp).
 * Same idea as the DIV_8 setting you tried earlier. */
#define AUDIO_VOLUME_DIV    (8)

/* Longest clip that fits in memory: 32000 samples = 2.0 s at 16 kHz.
 * Longer files are cut off at this length. */
#define AUDIO_MAX_SAMPLES   (32000U)

void audio_init(void);                  /* set up the DAC */
void audio_make_beep(void);             /* put a 0.3 s test beep in memory */
int  audio_load_wav(const char *path);  /* 0 = OK, -1 = error (reason printed) */
void audio_play(void);                  /* start playing what is in memory */
bool audio_is_busy(void);               /* true while still playing */

#endif /* AUDIO_H */
