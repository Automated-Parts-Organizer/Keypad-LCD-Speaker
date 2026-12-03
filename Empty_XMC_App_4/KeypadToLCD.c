#include "KeypadToLCDdefinitions.h"
#include "KeypadToLCD.h"
#include <stdlib.h>
#include "sound.h"

// LCD information:
// -Has two 8-bit registers, an instruction (IR) and a data (DR) register
// -IR: stores instruction code and address information
// -DR: temporarily stores data to be written or read from DDRAM or CGRAM

// these are the current gpios that I have connected to the keypad

void GPIO_INIT(void) {

// P0_HWSEL: give P0.7 (bits 15:14) and P0.8 (bits 17:16) back to software GPIO
*(volatile uint32_t *) 0x48028074 &= ~(0x0003C000); // thank you claude if this works

// Assign rows as open-drain outputs
    // P3.3 - keypad position 8
    *(volatile uint32_t *) 0x48028310 &= ~(0xF8000000); // clear bits 31-27
    *(volatile uint32_t *) 0x48028310 |= 0xC0000000; // P3_IOCR0 as open-drain output
    *(volatile uint32_t *) 0x48028300 |= (1 << 3); // initialize P3.3 to HIGH (1) so it starts idle/floating (because of open-drain)

    // P0.8 - keypad position 7
    *(volatile uint32_t *) 0x48028018 &= ~(0x000000F8); // clear bits 7-3
    *(volatile uint32_t *) 0x48028018 |= 0x000000C0; // P0_IOCR8 as open-drain output
    *(volatile uint32_t *) 0x48028000 |= (1 << 8); // initialize P0.8 to HIGH (1) so it starts idle/floating (because of open-drain)

    // P6.0 - keypad position 6
    *(volatile uint32_t *) 0x48028610 &= ~(0x000000F8); // clear bits 7-3
    *(volatile uint32_t *) 0x48028610 |= 0x000000C0; // P6_IOCR0 as open-drain output 
    *(volatile uint32_t *) 0x48028600 |= (1 << 0); // initialize P6.0 to HIGH (1) so it starts idle/floating (because of open-drain)

    // P6.2 - keypad position 5
    *(volatile uint32_t *) 0x48028610 &= ~(0x00F80000); // clear bits 23-19
    *(volatile uint32_t *) 0x48028610 |= 0x00C00000; // P6_IOCR0 as open-drain output
    *(volatile uint32_t *) 0x48028600 |= (1 << 2); // initialize P6.0 to HIGH (1) so it starts idle/floating (because of open-drain)

// assign columns as pull-up inputs
    // P6.4 - keypad position 4
    *(volatile uint32_t *) 0x48028614 &= ~(0x000000F8); // clear bits 7-3
    *(volatile uint32_t *) 0x48028614 |= 0x00000010; // P6_IOCR4 as input pull-up

    // P6.6 - keypad position 3
    *(volatile uint32_t *) 0x48028614 &= ~(0x00F80000); // clear bits 23-19
    *(volatile uint32_t *) 0x48028614 |= 0x00100000; // P6_IOCR0 as input pull-up

    // P5.0 - keypad position 2
    *(volatile uint32_t *) 0x48028510 &= ~(0x000000F8); // clear bits 7-3
    *(volatile uint32_t *) 0x48028510 |= 0x00000010; // P5_IOCR0 as input pull-up

    // P5.2 - keypad position 1
    *(volatile uint32_t *) 0x48028510 &= ~(0x00F80000); // clear bits 23-19
    *(volatile uint32_t *) 0x48028510 |= 0x00100000; // P5_IOCR0 as input pull-up

// LCD Pins:
    // P0.0 = D0
    // P0.1 = D1
    // P0.2 = D2
    // P0.3 = D3
    // P0.4 = D4
    // P0.5 = D5
    // P0.6 = D6
    // P0.7 = D7
    // P3.1 = E
    // P3.2 = RS

    // configure data pins first
    // Configure P0.0 - P0.3 (D0-D3) as Push-Pull Outputs (0x80 per pin)
    *(volatile uint32_t *) 0x48028010 = 0x80808080; // P0_IOCR0

    // Configure P0.4 - P0.7 (D4-D7) as Push-Pull Outputs (0x80 per pin)
    *(volatile uint32_t *) 0x48028014 = 0x80808080; // P0_IOCR4

    // Initialize P0.0 - P0.7 to LOW (0) without disturbing P0.8 (keypad)
    *(volatile uint32_t *) 0x48028000 &= ~(0x000000FF); // P0_OUT

    // configure RS and E pins
    *(volatile uint32_t *) 0x48028310 &= ~(0x00F8F800); // clear bits 23-19 and 15-11
    *(volatile uint32_t *) 0x48028310 |= 0x00808000; // set as push-pull outputs
    *(volatile uint32_t *) 0x48028300 &= ~((1 << 1) | (1 << 2)); // P3_OUT: Initialize E & RS LOW (keeps P3.3 intact)

}

static void LCD_WriteBus(uint8_t data) {
    // Clear lower 8 bits of P0_OUT and write 'data' without touching P0.8
    *(volatile uint32_t *) 0x48028000 = (*(volatile uint32_t *) 0x48028000 & ~0xFF) | data;
}

void delay_ms(uint32_t ms) {
    for (volatile uint32_t i = 0; i < ms * 50000; i++);
}

// This function allows for the data on the data pins to be read
static void LCD_PulseEnable(void) {
    *(volatile uint32_t *) 0x48028300 |= (1 << 1);  // P3.1 (E) HIGH
    delay_ms(5);
    // reads data on falling edge
    *(volatile uint32_t *) 0x48028300 &= ~(1 << 1); // P3.1 (E) LOW
    delay_ms(5);
}

void LCD_SendCommand(uint8_t cmd) {
    *(volatile uint32_t *) 0x48028300 &= ~(1 << 2); // P3.2 (RS) LOW = Command
    LCD_WriteBus(cmd);
    LCD_PulseEnable();
}

void LCD_SendData(char data) {
    *(volatile uint32_t *) 0x48028300 |= (1 << 2);  // P3.2 (RS) HIGH = Data
    LCD_WriteBus((uint8_t)data);
    LCD_PulseEnable();
}

void LCD_Init(void) {
    delay_ms(50);          // Wait > 40ms after VDD > 2.7V (or > 15ms after 4.5V)
    
// Function Set: 0 0 1 DL N F x x -> DL=1 (8-bit), N=1 (2 lines), F=0 (5x8)
    LCD_SendCommand(0x38);
    delay_ms(5);
    LCD_SendCommand(0x38);     // sending it more than once is the "wake-up" ritual many controllers want
    delay_ms(1);
    LCD_SendCommand(0x38);

    // Display ON/OFF: 0 0 0 0 1 D C B -> D=1 display on, C=1 cursor, B=1 blink
    LCD_SendCommand(0x0F);     // use 0x0C once it works if you don't want the blinking cursor

    LCD_SendCommand(ClearDisplay);   // Clear Display (needs 1.53 ms)
    delay_ms(2);

    // Entry Mode: 0 0 0 0 0 1 I/D SH -> I/D=1 (cursor moves right), SH=0
    LCD_SendCommand(0x06); 


}

// keymap for keypad:
static const char keymap[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

static void Keypad_selection(int row) {
    // Reset all rows to HIGH (idle) first
    *(volatile uint32_t *) 0x48028300 |= (1 << 3); // P3.3 (Row 0)
    *(volatile uint32_t *) 0x48028000 |= (1 << 8); // P0.8 (Row 1)
    *(volatile uint32_t *) 0x48028600 |= (1 << 0); // P6.0 (Row 2)
    *(volatile uint32_t *) 0x48028600 |= (1 << 2); // P6.2 (Row 3)

    // pull only the selected row LOW
    switch (row) {
        case 0: *(volatile uint32_t *) 0x48028300 &= ~(1 << 3); break;
        case 1: *(volatile uint32_t *) 0x48028000 &= ~(1 << 8); break;
        case 2: *(volatile uint32_t *) 0x48028600 &= ~(1 << 0); break;
        case 3: *(volatile uint32_t *) 0x48028600 &= ~(1 << 2); break;
    }
} 

// reads if one of the colums is pulled low
static int Keypad_ReadCol(void) {
    uint32_t p6_in = *(volatile uint32_t *) 0x48028624; // port 6 input register
    uint32_t p5_in = *(volatile uint32_t *) 0x48028524; // port 5 input register

    if (((p6_in >> 4) & 1) == 0) return 0; // P6.4 (Pos 4)
    if (((p6_in >> 6) & 1) == 0) return 1; // P6.6 (Pos 3)
    if (((p5_in >> 0) & 1) == 0) return 2; // P5.0 (Pos 2)
    if (((p5_in >> 2) & 1) == 0) return 3; // P5.2 (Pos 1)
    return -1; // No column pressed  
}

// scans the full 4x4 matrix and returns the character pressed
char Keypad_GetKey(void) {
    for (int row = 0; row < 4; row++) {
        Keypad_selection(row);
        for (volatile int i = 0; i < 100; i++);

        int col = Keypad_ReadCol();
        if (col != -1) {
            return keymap[row][col]; // Just return 'C' normally
        }
    }
    return '\0';
}

// row: 0 for Line 1, 1 for Line 2
// col: 0 to 15
void LCD_SetCursor(uint8_t row, uint8_t col) {
    // 7-bit address from datasheet row 1: 0x00 - 0x0F 
    // 7-bit address from datasheet row 2: 0x40 - 0x4F
    // 8-bit address format row 1: 0x80 - 0x8F
    // 8-bit address format row 2: 0xC0 - 0xCF
    uint8_t address = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_SendCommand(address);
}

       // program psedo code
    // 6 different containers - container has a specific inventory screen setup
    //   - each has default number of boxes to start with, load cell will update inventory live
    // sequence of events:
    // 1. user gets asked which box they want 1-6 - "Which box _? (1-6)" - use 1-6 on keypad
    // 2. ask user if they're sure yes/no "are you sure?" "y/n" - go to step 3 if yes and back to step 1 if no
    // 3. xy-plotter grabs the box - while this happens screen displays "fetching..." with black dots continuously going 
    // 4. once box is detected in the loading area, display inventory of the box live based on load cell and wait for user to click "done?"
    //      -load cell voltage will update inventory live 
    // 5. xy-plotter returns the bin - while this happens screen displays "returning..." with black dots continuously going, then back to step 1
    //
    // Notes:
    // - I am thinking having individual functions for each of the stages and then a top level functions that runs the whole process
    // - Maybe the audio reads what's on the screen for each stage - like "Which box would you like to fetch?"

// need key as a global variable
char key = 't';

void StageOne(void) {
    LCD_SendCommand(ClearDisplay);
    sound_play("TEST.WAV");
    LCD_SendData('W');
    LCD_SendData('h');
    LCD_SendData('i');
    LCD_SendData('c');
    LCD_SendData('h');
    LCD_SendData(' ');
    LCD_SendData('b');
    LCD_SendData('i');
    LCD_SendData('n');
    LCD_SendData('?');
    LCD_SendData(' ');
    LCD_SendData(' ');
    LCD_SendData(' ');
    LCD_SendData('1');
    LCD_SendData('-');
    LCD_SendData('6');

    LCD_SetCursor(0, 11);
    delay_ms(20);

    // "Which box would you like? Click a number between 1 and 6." - Andrew Deng
    // have music playing while waiting for user input?
    while (1){
        key = Keypad_GetKey();
        if (key != '\0') {
                delay_ms(20); // Debounce mechanical switch bounce
        
            if (Keypad_GetKey() == key) { // Confirm it's still pressed
                    if ((key == 'B') || (key == 'C') || (key == 'D') || (key == '#') || (key == 'A')
                        || (key == '*') || (key == '0') || (key == '8') || (key == '7') || (key == '9')) {
                            // do nothing for now
                            // eventually implement sound buzzer to tell user that they shouldn't press those buttons
                            // - use interrupts to do this??
                        sound_play("TEST2.WAV"); //play sound 2, this will be replaced w some other audio obviously
                        while (Keypad_GetKey() != '\0'){
                            delay_ms(10); //this basically prevents audio from spamming if someone is HOLDING the button
                        }
                    } else {
                        LCD_SendData(key);
                        delay_ms(40);
                        break;
                    }
                //
            }
        }
    }
    // go to stage two
    StageTwo(key);
}

void StageTwo(char key) {
    LCD_SendCommand(ClearDisplay);
    delay_ms(20);

    sound_play("TEST2.WAV");

    // initialize row and column position
    int row = 1;
    int column = 1;

    LCD_SendData('A');
    LCD_SendData('r');
    LCD_SendData('e');
    LCD_SendData(' ');
    LCD_SendData('y');
    LCD_SendData('o');
    LCD_SendData('u');
    LCD_SendData(' ');
    LCD_SendData('s');
    LCD_SendData('u');
    LCD_SendData('r');
    LCD_SendData('e');
    LCD_SendData('?'); // 13

    LCD_SetCursor(1,0);

    LCD_SendData(' ');
    LCD_SendData(' ');
    LCD_SendData('y');
    LCD_SendData('/');
    LCD_SendData('n');
    LCD_SendData(' ');
    LCD_SendData('b');
    LCD_SendData('i');
    LCD_SendData('n');
    LCD_SendData(' ');
    LCD_SendData(key);

    LCD_SetCursor(row, column);

    while (1){
        key = Keypad_GetKey();
        if (key != '\0') {
                delay_ms(20); // Debounce mechanical switch bounce
            if (Keypad_GetKey() == key) { // Confirm it's still pressed
                  // Move right ('9')
                if (key == '9') {
                    if (column < 15) {
                        column++;
                    } else {
                        column = 0;
                        row = (row == 0) ? 1 : 0; // Toggle between Line 0 and Line 1
                    }
                    LCD_SetCursor(row, column);
                }
                
                // move left cases
                else if (key == '7') { 
                    if (column > 0) {
                        column--;
                    } else {
                        column = 15;
                        row = (row == 0) ? 1 : 0; // Toggle between Line 0 and Line 1
                    }
                    LCD_SetCursor(row, column);
                }
                else if (key == 'A' && row == 1 && column == 2) {
                    // user pressed "y"
                    StageThree();
                }
                else if (key == 'A' && row == 1 && column == 4) {
                    // user pressed "n"
                    // break and go back to stage one
                    break;
                }
                while (Keypad_GetKey() != '\0') {
                    delay_ms(10);
                }
                delay_ms(20);
            }
        }
    }
    StageOne();
}

void StageThree(void) {
    LCD_SendCommand(ClearDisplay);
    delay_ms(20);

    sound_play("TEST.WAV");

    LCD_SetCursor(0,0);
    LCD_SendData('F');
    LCD_SendData('e');
    LCD_SendData('t');
    LCD_SendData('c');
    LCD_SendData('h');
    LCD_SendData('i');
    LCD_SendData('n');
    LCD_SendData('g');
    for (/* waiting for xy plotter to put bin in loading area*/
                /* place holder:*/ int i = 0; i < 2; ++i) {
        // make loading dot animation
        LCD_SendData('.');
        delay_ms(200);
        LCD_SendData('.');
        delay_ms(200);
        LCD_SendData('.');
        delay_ms(200);
        LCD_SetCursor(0, 8);
        LCD_SendData(' ');
        LCD_SendData(' ');
        LCD_SendData(' ');
        LCD_SetCursor(0, 8);
    }
    LCD_SendCommand(ClearDisplay);
    delay_ms(50);
    StageFour();
}

void StageFour(void) {
    LCD_SendCommand(0x0C);
    sound_play("TEST2.WAV");
    const char characterarray[] = "Boxes: ";
    const char characterarray2[] = "Done? (ENTER)";
    LCD_SetCursor(0, 0);

    for (int i = 0; i < sizeof(characterarray) - 1; ++i) {
        LCD_SendData(characterarray[i]);
    }
    LCD_SetCursor(1, 0);
    for (int i = 0; i < sizeof(characterarray2) - 1; ++i) {
        LCD_SendData(characterarray2[i]);
    }

    // Live update cursor position with # of boxes: row = 0, column = 7
    while (1) {
        static unsigned int elapsed_ms = 0;

    if (elapsed_ms >= 300) {
            // placeholder:
            int digit = rand() % 10;  // 0 through 9
            char digit_char = '0' + digit;
            LCD_SetCursor(0, 7);
            LCD_SendData(digit_char);

            elapsed_ms = 0;
    }

        key = Keypad_GetKey();
        if (key != '\0') {
                delay_ms(20); // Debounce mechanical switch bounce
            if (Keypad_GetKey() == key) { // Confirm it's still pressed
                if (key == 'A') {
                    // go to stage five
                    break;
                }
            }
        }
        delay_ms(1);
        elapsed_ms++;
    }
    delay_ms(10);
    StageFive();
}

void StageFive(void) {
    LCD_SendCommand(0x0F);
    delay_ms(20);
    LCD_SendCommand(ClearDisplay);
    delay_ms(20);

    sound_play("TEST.WAV");

    LCD_SetCursor(0,0);
    LCD_SendData('R');
    LCD_SendData('e');
    LCD_SendData('t');
    LCD_SendData('u');
    LCD_SendData('r');
    LCD_SendData('n');
    LCD_SendData('i');
    LCD_SendData('n');
    LCD_SendData('g');
    for (/* waiting for xy plotter to return bin */
                /* place holder:*/ int i = 0; i < 2; ++i) {
        // make loading dot animation
        LCD_SendData('.');
        delay_ms(200);
        LCD_SendData('.');
        delay_ms(200);
        LCD_SendData('.');
        delay_ms(200);
        LCD_SetCursor(0, 9);
        LCD_SendData(' ');
        LCD_SendData(' ');
        LCD_SendData(' ');
        LCD_SetCursor(0, 9);
    }
    StageOne();
}