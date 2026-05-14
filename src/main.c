/**
 * @file    main.c
 * @brief   STM32 Multi-Channel ADC Data Logger
 *          Continuous DMA-backed ADC acquisition across 4 channels,
 *          double-buffered ring storage, FreeRTOS task pipeline,
 *          and UART telemetry output.
 *
 * Target:  STM32F411RE (Nucleo-64)
 * Toolchain: arm-none-eabi-gcc + STM32CubeMX HAL
 * Author:  Dev Aryan
 */

#include "main.h"
#include "adc_driver.h"
#include "uart_driver.h"
#include "ring_buffer.h"
#include "logger.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/* ── FreeRTOS handles ─────────────────────────────────────────────────── */
static TaskHandle_t  xAcqTask   = NULL;
static TaskHandle_t  xProcTask  = NULL;
static TaskHandle_t  xTxTask    = NULL;
static QueueHandle_t xSampleQ   = NULL;
static SemaphoreHandle_t xDmaSem = NULL;

/* ── Private function prototypes ──────────────────────────────────────── */
static void vAcquisitionTask(void *pvParameters);
static void vProcessingTask(void *pvParameters);
static void vTransmitTask(void *pvParameters);
static void SystemClock_Config(void);
static void Error_Handler(void);

/* ════════════════════════════════════════════════════════════════════════
 * main
 * ════════════════════════════════════════════════════════════════════════ */
int main(void)
{
    HAL_Init();
    SystemClock_Config();

    /* Peripheral init */
    ADC_Driver_Init();
    UART_Driver_Init(115200);
    Logger_Init();

    UART_Driver_Print("=== STM32 ADC Data Logger v1.0 ===\r\n");

    /* FreeRTOS objects */
    xSampleQ  = xQueueCreate(SAMPLE_QUEUE_DEPTH, sizeof(adc_sample_t));
    xDmaSem   = xSemaphoreCreateBinary();

    if (xSampleQ == NULL || xDmaSem == NULL) {
        Error_Handler();
    }

    /* Create tasks */
    xTaskCreate(vAcquisitionTask, "ACQ",  256, NULL, ACQ_TASK_PRIORITY,  &xAcqTask);
    xTaskCreate(vProcessingTask,  "PROC", 512, NULL, PROC_TASK_PRIORITY, &xProcTask);
    xTaskCreate(vTransmitTask,    "TX",   256, NULL, TX_TASK_PRIORITY,   &xTxTask);

    /* Start scheduler — never returns */
    vTaskStartScheduler();

    /* Should never reach here */
    Error_Handler();
    return 0;
}

/* ════════════════════════════════════════════════════════════════════════
 * Task: Acquisition
 * Triggers DMA ADC burst, waits on semaphore given by DMA complete ISR,
 * then pushes raw samples into the processing queue.
 * ════════════════════════════════════════════════════════════════════════ */
static void vAcquisitionTask(void *pvParameters)
{
    (void)pvParameters;
    adc_sample_t sample;
    TickType_t   xLastWake = xTaskGetTickCount();

    for (;;) {
        /* Trigger DMA conversion burst for all 4 channels */
        ADC_Driver_StartDMA();

        /* Block until DMA TC ISR gives the semaphore (max 10 ms) */
        if (xSemaphoreTake(xDmaSem, pdMS_TO_TICKS(10)) == pdPASS) {
            ADC_Driver_GetSamples(&sample);

            /* Push to processing queue; drop if full (non-blocking) */
            if (xQueueSend(xSampleQ, &sample, 0) != pdPASS) {
                Logger_LogWarning("ACQ: queue full, sample dropped");
            }
        } else {
            Logger_LogError("ACQ: DMA timeout");
            ADC_Driver_Reset();
        }

        /* Run at ADC_SAMPLE_RATE_HZ */
        vTaskDelayUntil(&xLastWake, pdMS_TO_TICKS(1000 / ADC_SAMPLE_RATE_HZ));
    }
}

/* ════════════════════════════════════════════════════════════════════════
 * Task: Processing
 * Receives raw ADC counts, applies calibration + IIR low-pass filter,
 * converts to physical units, writes to ring buffer.
 * ════════════════════════════════════════════════════════════════════════ */
static void vProcessingTask(void *pvParameters)
{
    (void)pvParameters;
    adc_sample_t raw;
    processed_sample_t proc;

    for (;;) {
        /* Block indefinitely until a sample arrives */
        if (xQueueReceive(xSampleQ, &raw, portMAX_DELAY) == pdPASS) {
            /* Apply per-channel calibration offsets */
            for (uint8_t ch = 0; ch < ADC_CHANNEL_COUNT; ch++) {
                int32_t calibrated = (int32_t)raw.counts[ch] + ADC_CAL_OFFSET[ch];
                if (calibrated < 0) calibrated = 0;

                /* IIR low-pass: y[n] = alpha * x[n] + (1-alpha) * y[n-1]
                 * Fixed-point alpha = IIR_ALPHA_FP / 256 */
                proc.filtered[ch] = (uint16_t)(
                    ((uint32_t)IIR_ALPHA_FP * (uint32_t)calibrated +
                     (uint32_t)(256 - IIR_ALPHA_FP) * (uint32_t)proc.filtered[ch]) >> 8
                );

                /* Convert counts → millivolts: mV = count * VREF_MV / ADC_MAX */
                proc.millivolts[ch] = (uint16_t)(
                    ((uint32_t)proc.filtered[ch] * VREF_MV) / ADC_MAX_COUNT
                );
            }

            proc.timestamp_ms = xTaskGetTickCount();

            /* Write to ring buffer; ring buffer is ISR-safe */
            RingBuffer_Write(&proc);
        }
    }
}

/* ════════════════════════════════════════════════════════════════════════
 * Task: Transmit
 * Drains the ring buffer and formats CSV telemetry over UART.
 * Runs at lower priority — won't starve acquisition.
 * ════════════════════════════════════════════════════════════════════════ */
static void vTransmitTask(void *pvParameters)
{
    (void)pvParameters;
    processed_sample_t proc;
    char line[TX_LINE_BUF_LEN];

    for (;;) {
        while (RingBuffer_Read(&proc)) {
            /* CSV: timestamp_ms, ch0_mV, ch1_mV, ch2_mV, ch3_mV */
            snprintf(line, sizeof(line),
                     "%lu,%u,%u,%u,%u\r\n",
                     (unsigned long)proc.timestamp_ms,
                     proc.millivolts[0], proc.millivolts[1],
                     proc.millivolts[2], proc.millivolts[3]);
            UART_Driver_Print(line);
        }
        /* Yield for 50 ms between drain cycles */
        vTaskDelay(pdMS_TO_TICKS(TX_DRAIN_PERIOD_MS));
    }
}

/* ════════════════════════════════════════════════════════════════════════
 * DMA Transfer-Complete callback (called from ISR context)
 * Gives semaphore to unblock the acquisition task.
 * ════════════════════════════════════════════════════════════════════════ */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    (void)hadc;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xSemaphoreGiveFromISR(xDmaSem, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* ── Minimal stubs (generated by CubeMX in full project) ─────────────── */
static void SystemClock_Config(void)
{
    /* 96 MHz via PLL from HSI16; configured via CubeMX */
}

static void Error_Handler(void)
{
    __disable_irq();
    while (1) { /* trap */ }
}
