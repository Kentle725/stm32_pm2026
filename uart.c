#define STM32F10X_MD
#include <stm32f10x.h>

#include "uart.h"

/*
 USART1: PA9 = TX, PA10 = RX
 FCLK = 72 МГц (стандартная настройка)
 BAUD = 115200
 USARTDIV = FCLK / (16 * BAUD) = 72000000 / (16 * 115200) = 39.0625
 Целая часть = 39 = 0x27
 Дробная часть = 0.0625 * 16 = 1 = 0x1
 BRR = (39 << 4) | 1 = 0x271
 */
#define UART_BRR_115200  0x271

void UART_Init(void) {
    // Тактирование GPIOA и USART1
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;

    // PA9 — Alt function output push-pull, 10 МГц
    GPIOA->CRH &= ~(GPIO_CRH_MODE9 | GPIO_CRH_CNF9);
    GPIOA->CRH |= (GPIO_CRH_MODE9_0 | GPIO_CRH_CNF9_1);

    // PA10 — Input with pull-up
    GPIOA->CRH &= ~(GPIO_CRH_MODE10 | GPIO_CRH_CNF10);
    GPIOA->CRH |= GPIO_CRH_CNF10_1;
    GPIOA->ODR |= GPIO_ODR_ODR10;   // pull-up на RX

    // Настройка USART1
    USART1->CR1 = 0;                // сброс 
    USART1->BRR = UART_BRR_115200;  // скорость 
    USART1->CR2 = 0;                // 1 стоп-бит
    USART1->CR3 = 0;

    // 8 бит данных, без чётности, приёмник и передатчик включены
    USART1->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void UART_Write(uint8_t data) {
    while ((USART1->SR & USART_SR_TXE) == 0) { }
    USART1->DR = data;
}

uint8_t UART_Read(void) {
    while ((USART1->SR & USART_SR_RXNE) == 0) { }
    return (uint8_t)USART1->DR;
}