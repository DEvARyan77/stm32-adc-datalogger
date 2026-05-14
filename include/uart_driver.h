#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

void UART_Driver_Init(uint32_t baud);
void UART_Driver_Print(const char *str);
void UART_Driver_PrintN(const uint8_t *data, uint16_t len);
bool UART_Driver_ReadByte(uint8_t *byte);

#endif
