#ifndef KeypadToLCD_H
#define KeypadToLCD_H

#include <stdint.h>

typedef enum {
    STAGE_ONE,
    STAGE_TWO,
    STAGE_THREE,
    STAGE_FOUR,
    STAGE_FIVE,
    ERROR_STAGE,
} Stage_t;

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

Stage_t StageOne(char *selected_bin);
Stage_t StageTwo(char selected_bin);
Stage_t StageThree(void);
Stage_t StageFour(void);
Stage_t StageFive(void);
Stage_t Stage_Error(void);

void Run_Stages(void);

#endif