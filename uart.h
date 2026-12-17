#ifndef UART_H
#define UART_H

#include <stdint.h>

void UART_Init(void);
void UART_Write(uint8_t data);
uint8_t UART_Read(void);


#endif