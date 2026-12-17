#include <stdint.h>
#include <stdbool.h>

#define STM32F10X_MD
#include <stm32f10x.h>

#include "uart.h"


void delay(uint32_t ticks) {
	for (int i=0; i<ticks; i++) {
		__NOP();
	}
}

// Вспомогательные функции

// Запись по UART строки
void UART_WriteString(const char *s) {
    while (*s)
        UART_Write((uint8_t)*s++);
}

// Запись по UART целого числа
void UART_WriteInt(int32_t value) {
    char buf[12];
    int i = 0;

    if (value < 0) {
        UART_Write('-');
        value = -value;
    }
    if (value == 0) {
        UART_Write('0');
        return;
    }
    while (value > 0) {
        buf[i++] = '0' + (value % 10);
        value /= 10;
    }
    while (i--)
        UART_Write((uint8_t)buf[i]);
}

// Чтение строки до '\r' или '\n'. Эхо обратно в терминал.
// Возвращается число реально прочитанных символов.

void UART_ReadLine(char *buf, uint16_t max_len)
{
    uint16_t i = 0;

    while (i < max_len - 1) {
        uint8_t c = UART_Read();

        if (c == '\r' || c == '\n') {
            UART_Write('\r');
            UART_Write('\n');
            break;
        }
        // Обработка backspace для удобства
        if ((c == 0x08 || c == 0x7F) && i > 0) {
            i--;
            UART_WriteString("\b \b");
            continue;
        }
        buf[i++] = (char)c;
        UART_Write(c);   // эхо
    }
    buf[i] = '\0';
}

// Простой парсер: пропускает пробелы, читает число
static const char *parse_int(const char *s, int32_t *out) {
    int32_t sign = 1;
    int32_t val = 0;
    int     has = 0;

    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }

    while (*s >= '0' && *s <= '9') {
        val = val * 10 + (*s - '0');
        s++;
        has = 1;
    }
    if (!has) return 0;
    *out = sign * val;
    return s;
}


int __attribute((noreturn)) main(void) {
	UART_Init();

	UART_WriteString("\r\nSTM32 UART Calculator\r\n");
    UART_WriteString("Enter expression like: 12+34  or  12 * 34\r\n");
    UART_WriteString("Press Enter to calculate.\r\n\r\n");

	char line[64];

	while (1) {
		UART_WriteString("> ");
        UART_ReadLine(line, sizeof(line));

        const char *p = line;
        int32_t a = 0, b = 0;

		// Первый операнд
		p = parse_int(p, &a);
        if (!p) { 
			UART_WriteString("Error: operand A\r\n"); 
			continue; 
		}

		// Пропуск пробелов до оператора
        while (*p == ' ' || *p == '\t') p++;
        char op = *p;
        if (op == 0) { 
			UART_WriteString("Error: no operator\r\n"); 
			continue; 
		}
        p++;

		// Второй операнд
		p = parse_int(p, &b);
        if (!p) { 
			UART_WriteString("Error: operand B\r\n"); 
			continue; 
		}

		int32_t res = 0;
        bool ok = true;

		switch (op) {
        	case '+': res = a + b; break;
        	case '-': res = a - b; break;
        	case '*': res = a * b; break;
        	case '/':
            	if (b == 0) { 
					UART_WriteString("Error: division by zero\r\n"); 
					ok = false; 
				}
            	else res = a / b;
            break;
        	default:
            	UART_WriteString("Error: unknown operator\r\n");
            	ok = false;
            break;
        }
		
		if (ok) {
            UART_WriteInt(a);
            UART_Write(' ');
            UART_Write((uint8_t)op);
            UART_Write(' ');
            UART_WriteInt(b);
            UART_WriteString(" = ");
            UART_WriteInt(res);
            UART_WriteString("\r\n");
        }
	}
}