#ifndef KeypadToLCD_H
#define KeypadToLCD_H

#include <stdint.h>

void GPIO_INIT(void);
static void LCD_WriteBus(uint8_t data);
void delay_ms(uint32_t ms);
static void LCD_PulseEnable(void);
void LCD_SendCommand(uint8_t cmd);
void LCD_SendData(char data);
void LCD_Init(void);
static void Keypad_selection(int row);
static int Keypad_ReadCol(void);
char Keypad_GetKey(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void StageOne(void);
void StageTwo(char num);
void StageThree(void);
void StageFour(void);
void StageFive(void);

#endif