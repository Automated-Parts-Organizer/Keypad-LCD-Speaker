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
#define Keypad_one = 0x88
#define Keypad_two = 0x84
#define Keypad_three = 0x82
#define Keypad_A = 0x81
#define Keypad_four = 0x48
#define Keypad_five = 0x44
#define Keypad_six = 0x42
#define Keypad_B = 0x41
#define Keypad_seven = 0x28
#define Keypad_eight = 0x24
#define Keypad_nine = 0x22
#define Keypad_C = 0x21
#define Keypad_asterisk = 0x18
#define Keypad_zero = 0x14
#define Keypad_hashtag = 0x12
#define Keypad_D = 0x11

// keypad gpios currently connected to XMC

// P3.3 - keypad position 8
*(volatile uint32_t *) 0x48028310 = 0x00000000; // P3_IOCR0 as input
uint32_t Keypad_pos8 = *(volatile uint32_t *) 0x48028324; // read input register
Keypad_pos8 = (0x00000008 & Keypad_pos8) >> 3;

// P0.8 - keypad position 7
*(volatile uint32_t *) 0x48028018 = 0x00000000; // P0_IOCR8 as input
uint32_t Keypad_pos7 = *(volatile uint32_t *) 0x48028024; // read input register
Keypad_pos7 = (0x00000100 & Keypad_pos7) >> 8;

// P6.0 - keypad position 6
*(volatile uint32_t *) 0x48028610 = 0x00000000; // P6_IOCR0 as input
uint32_t Keypad_pos6 = *(volatile uint32_t *) 0x48028624; // read input register 
Keypad_pos6 = (0x00000001 & Keypad_pos6) >> 0;

// P6.2 - keypad position 5
*(volatile uint32_t *) 0x48028610 = 0x00000000; // P6_IOCR0 as input
uint32_t Keypad_pos5 = *(volatile uint32_t *) 0x48028624; // read input register 
Keypad_pos5 = (0x00000004 & Keypad_pos5) >> 2;

// P6.1 - keypad position 4
*(volatile uint32_t *) 0x48028610 = 0x00000000; // P6_IOCR0 as input
uint32_t Keypad_pos4 = *(volatile uint32_t *) 0x48028624; // read input register 
Keypad_pos4 = (0x00000002 & Keypad_pos4) >> 1;

// P6.6 - keypad position 3
*(volatile uint32_t *) 0x48028614 = 0x00000000; // P6_IOCR0 as input
uint32_t Keypad_pos3 = *(volatile uint32_t *) 0x48028624; // read input register 
Keypad_pos3 = (0x00000040 & Keypad_pos3) >> 6;

// P5.0 - keypad position 2
*(volatile uint32_t *) 0x48028510 = 0x00000000; // P5_IOCR0 as input
uint32_t Keypad_pos2 = *(volatile uint32_t *) 0x48028524; // read input register 
Keypad_pos2 = (0x00000001 & Keypad_pos2) >> 0;

// P5.2 - keypad position 1
*(volatile uint32_t *) 0x48028510 = 0x00000000; // P5_IOCR0 as input
uint32_t Keypad_pos1 = *(volatile uint32_t *) 0x48028524; // read input register 
Keypad_pos1 = (0x00000004 & Keypad_pos1) >> 2;

// LCD screen position
#define Row_one = 0x00 // 0x00 through 0x0F
#define Row_two = 0x40 // 0x40 through 0x4F

// LCD commands
#define ClearDisplay = 0x001