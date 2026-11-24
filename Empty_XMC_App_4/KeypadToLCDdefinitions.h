// what you need to do next:
// reconfigure the 8 GPIOs for the keypad
// then write function that takes the output from the keypad and compares to keypad commands
// then figure out how to write this to the LCD screen


#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
// define all configurations for each button on keypad
// make function(s) that converts keypad inputs to corrsponding output on LCD screen

// these are all the keypad commands in hex
#define Keypad_one 0x88
#define Keypad_two 0x84
#define Keypad_three 0x82
#define Keypad_A 0x81
#define Keypad_four 0x48
#define Keypad_five 0x44
#define Keypad_six 0x42
#define Keypad_B 0x41
#define Keypad_seven 0x28
#define Keypad_eight 0x24
#define Keypad_nine 0x22
#define Keypad_C 0x21
#define Keypad_asterisk 0x18
#define Keypad_zero 0x14
#define Keypad_hashtag 0x12
#define Keypad_D 0x11

// LCD screen position
#define Row_one 0x00 // 0x00 through 0x0F
#define Row_two 0x40 // 0x40 through 0x4F

// LCD commands
#define ClearDisplay 0x001