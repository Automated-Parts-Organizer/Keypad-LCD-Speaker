/******************************************************************************
* sound.h - The ONE header the rest of the team needs for audio.
*
*   sound_init()          once at startup (after cybsp_init + retarget_io)
*   sound_play("X.WAV")   play a file from the SD card
*   sound_beep()          play a short beep from memory (no SD card needed)
*   sound_is_busy()       true while something is playing
*   sound_wait()          wait until the current sound finishes
*
* Notes:
*  - sound_play() pauses ~0.1-0.3 s to load the file, then returns while the
*    sound keeps playing in the background.
*  - If a sound is already playing, sound_play()/sound_beep() first wait for
*    it to finish (there is only one sound buffer).
*  - Audio uses SysTick. Nothing else in the project may use SysTick.
******************************************************************************/
#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

int  sound_init(void);                  /* 0 = ready, -1 = SD card problem (beep still works) */
int  sound_play(const char *file);      /* 0 = playing, -1 = error (reason printed) */
void sound_beep(void);
bool sound_is_busy(void);
void sound_wait(void);

/* Test helper: beep, then play `file` from the SD card, then return. */
void audio_selftest(const char *file);

#endif /* SOUND_H */
