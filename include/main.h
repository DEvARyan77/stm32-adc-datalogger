#ifndef MAIN_H
#define MAIN_H

#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>
#include <stdio.h>

/* Task priorities (higher number = higher priority) */
#define ACQ_TASK_PRIORITY    (tskIDLE_PRIORITY + 3)
#define PROC_TASK_PRIORITY   (tskIDLE_PRIORITY + 2)
#define TX_TASK_PRIORITY     (tskIDLE_PRIORITY + 1)

/* Queue / buffer sizing */
#define SAMPLE_QUEUE_DEPTH   16U
#define TX_LINE_BUF_LEN      64U
#define TX_DRAIN_PERIOD_MS   50U

#endif
