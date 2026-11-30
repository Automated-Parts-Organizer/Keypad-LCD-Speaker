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
// void LCD_Conversion(/* your parameters here */);

#endif