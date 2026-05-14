/**
 * @file  logger.c
 * @brief Lightweight severity-tagged logger over UART.
 *        Thread-safe via FreeRTOS mutex.
 */

#include "logger.h"
#include "uart_driver.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <stdio.h>
#include <string.h>

static SemaphoreHandle_t xLogMutex = NULL;

void Logger_Init(void)
{
    xLogMutex = xSemaphoreCreateMutex();
}

static void log_print(const char *level, const char *msg)
{
    char buf[LOG_LINE_MAX];
    snprintf(buf, sizeof(buf), "[%s] %lu: %s\r\n",
             level, (unsigned long)xTaskGetTickCount(), msg);

    if (xLogMutex && xSemaphoreTake(xLogMutex, pdMS_TO_TICKS(5)) == pdPASS) {
        UART_Driver_Print(buf);
        xSemaphoreGive(xLogMutex);
    }
}

void Logger_LogInfo(const char *msg)    { log_print("INFO ", msg); }
void Logger_LogWarning(const char *msg) { log_print("WARN ", msg); }
void Logger_LogError(const char *msg)   { log_print("ERROR", msg); }
