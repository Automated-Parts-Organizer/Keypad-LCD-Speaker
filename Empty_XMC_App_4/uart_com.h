#ifndef uart_com_H
#define uart_com_H

#include <stdint.h>
#include <stdbool.h>

void UART1_Init(uint32_t baudrate);
void UART1_SendByte(uint8_t byte);
void UART1_SendString(const char *str);
bool UART1_HasData(void);
uint8_t UART1_ReadByte(void);

#endif