#include <stdint.h>
#define STM32F10X_MD
#include <stm32f10x.h>

#include "spi.h"

#define FONT_WIDTH 5



void delay(uint32_t ticks) {
	for (int i=0; i<ticks; i++) {
		__NOP();
	}
}

// Отправка команды
void display_cmd(uint8_t cmd) {
	GPIOA->ODR &= ~GPIO_ODR_ODR4; // CS = 0;
	GPIOA->ODR &= ~GPIO_ODR_ODR1; // DC=0
	delay(10);
	SPI1_Write(cmd);
	// ждём, пока SPI1 закончит передачу последнего бита
	while (SPI1->SR & SPI_SR_BSY) {}
	GPIOA->ODR |= GPIO_ODR_ODR4; // CS=1
}

// Отправка данных
void display_data(uint8_t data) {
	GPIOA->ODR &= ~GPIO_ODR_ODR4; // CS = 0;
	GPIOA->ODR |= GPIO_ODR_ODR1; // DC=1
	delay(10);
	SPI1_Write(data);
	while (SPI1->SR & SPI_SR_BSY) {}
	GPIOA->ODR |= GPIO_ODR_ODR4; // CS=1
}


// Цифры 0-9, 5 байт на символ, вертикальная ориентация (bit 0 = верхний пиксель)
const uint8_t digits[10][5] = {
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}  // 9
};

// Вывод одной цифры d в позицию (page, col) — page 0..7, col 0..122
void display_digit(uint8_t d, uint8_t page, uint8_t col) {
    // Установка страницы и колонки
    display_cmd(0xB0 | page);          // Set page
    display_cmd(0x00 | (col & 0x0F));  // Column LSB
    display_cmd(0x10 | (col >> 4));    // Column MSB

    for (uint8_t i = 0; i < FONT_WIDTH; i++) {
        display_data(digits[d][i]); // bitrev — если нужно
    }
    display_data(0x00); // промежуток 1 px
}

void TIM1_Init_1s(void) {
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    TIM1->PSC = 7199;  
    TIM1->ARR = 9999; 

	TIM1->EGR = TIM_EGR_UG;   // применить PSC/ARR и сбросить счётчик
	TIM1->CR1 = 0;
	TIM1->DIER = 0;
	TIM1->CCER = 0;
	TIM1->BDTR = 0;

    TIM1->DIER |= TIM_DIER_UIE;  // разрешить прерывание по обновлению
    TIM1->CR1  |= TIM_CR1_CEN;   // запустить таймер

    NVIC_ClearPendingIRQ(TIM1_UP_IRQn);
    NVIC_EnableIRQ(TIM1_UP_IRQn);
}

volatile uint8_t current_digit = 0;
volatile uint8_t need_redraw = 0;

void TIM1_UP_IRQHandler(void) {
    if (TIM1->SR & TIM_SR_UIF) {
        TIM1->SR &= ~TIM_SR_UIF; // Сбросить флаг
        current_digit = (current_digit + 1) % 10;
        need_redraw = 1;
    }
}

int __attribute((noreturn)) main(void) {
	SPI1_Init();

	// PA1 (DC), PA2 (/RES), PA4 (/CS)
	GPIOA->CRL &= ~(GPIO_CRL_MODE1 | GPIO_CRL_CNF1 |
				GPIO_CRL_MODE2 | GPIO_CRL_CNF2 |
			    GPIO_CRL_MODE4 | GPIO_CRL_CNF4);
	GPIOA->CRL |= (GPIO_CRL_MODE1 | GPIO_CRL_MODE2 | GPIO_CRL_MODE4);

	GPIOA->ODR |= GPIO_ODR_ODR4; // CS=1

	// Аппаратный сброс
	GPIOA->ODR &= ~GPIO_ODR_ODR2;
	delay(100000);
	GPIOA->ODR |= GPIO_ODR_ODR2;
	delay(100000);
	
	// Последовательность базовых команд инициализации дисплея (128×64)
	
	const uint8_t ssd1306_init_cmds[] = {
    	0xAE,       // Display OFF (выключить дисплей на время настройки)
    
    	0xD5, 0x80, // Set Display Clock Divide Ratio / Oscillator Frequency (стандартная частота)
    	0xA8, 0x3F, // Set Multiplex Ratio (0x3F = 63 для высоты 64 пикселя; для 128x32 нужно 0x1F)
    	0xD3, 0x00, // Set Display Offset (смещение дисплея = 0)
    	0x40,       // Set Display Start Line (начальная линия = 0)
    
    	0x8D, 0x14, // Charge Pump Setting (0x14 — включить внутренний преобразователь напряжения, критично!)
    
    	0x20, 0x00, // Memory Addressing Mode (0x00 — горизонтальная адресация для удобной заливки буфера)
    	0xA1,       // Segment Re-map (0xA1 — нормальная ориентация по горизонтали; 0xA0 — отзеркалить)
    	0xC8,       // COM Output Scan Direction (0xC8 — нормальная по вертикали; 0xC0 — перевернуть)
    
    	0xDA, 0x12, // Set COM Pins Hardware Configuration (0x12 для 128x64; для 128x32 нужно 0x02)
    	0x81, 0xCF, // Set Contrast Control (контрастность от 0x00 до 0xFF)
    	0xD9, 0xF1, // Set Pre-charge Period (фаза предзаряда)
    	0xDB, 0x40, // Set VCOMH Deselect Level (уровень напряжения VCOMH)
    
    	0xA4,       // Entire Display ON (0xA4 — вывод из RAM; 0xA5 — зажечь все пиксели принудительно)
    	0xA6,       // Set Normal/Inverse Display (0xA6 — обычный режим; 0xA7 — инверсия цветов)
    
    	0xAF        // Display ON (включить дисплей)
	};

	for (uint32_t i = 0; i < sizeof(ssd1306_init_cmds); i++)
		display_cmd(ssd1306_init_cmds[i]);

	// Устанавливаем окно вывода на весь экран (столбцы 0..127, страницы 0..7)
    const uint8_t window_cmds[] = {
        0x21, 0x00, 0x7F, // Column Address: от 0 до 127
        0x22, 0x00, 0x07  // Page Address: от 0 до 7
    };

	for (uint32_t i = 0; i < sizeof(window_cmds); i++)
		display_cmd(window_cmds[i]);

	// Очистка: заполнить все страницы нулями
    for (uint8_t page = 0; page < 8; page++) {
        display_cmd(0xB0 | page);
        display_cmd(0x00);
        display_cmd(0x10);
        for (uint8_t col = 0; col < 128; col++)
            display_data(0x00);
    }

    display_digit(0, 3, 60); // начальная цифра 0

    TIM1_Init_1s();

    while (1) {
        if (need_redraw) {
            need_redraw = 0;
            display_digit(current_digit, 3, 60);
        }
    }
}