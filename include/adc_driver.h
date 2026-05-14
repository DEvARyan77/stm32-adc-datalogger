/**
 * @file  adc_driver.h
 * @brief Multi-channel ADC driver — DMA-backed, 4-channel simultaneous scan.
 */

#ifndef ADC_DRIVER_H
#define ADC_DRIVER_H

#include <stdint.h>

/* ── Configuration ────────────────────────────────────────────────────── */
#define ADC_CHANNEL_COUNT   4
#define ADC_MAX_COUNT       4095U      /* 12-bit */
#define VREF_MV             3300U      /* 3.3 V reference */
#define ADC_SAMPLE_RATE_HZ  100U       /* 100 Hz per channel */
#define IIR_ALPHA_FP        26U        /* ~0.1 in Q8 fixed-point */

/* Per-channel calibration offsets (counts) */
static const int16_t ADC_CAL_OFFSET[ADC_CHANNEL_COUNT] = {0, 0, 0, 0};

/* ── Types ────────────────────────────────────────────────────────────── */
typedef struct {
    uint16_t counts[ADC_CHANNEL_COUNT];
} adc_sample_t;

typedef struct {
    uint16_t filtered[ADC_CHANNEL_COUNT];
    uint16_t millivolts[ADC_CHANNEL_COUNT];
    uint32_t timestamp_ms;
} processed_sample_t;

/* ── API ──────────────────────────────────────────────────────────────── */
void ADC_Driver_Init(void);
void ADC_Driver_StartDMA(void);
void ADC_Driver_GetSamples(adc_sample_t *out);
void ADC_Driver_Reset(void);

#endif /* ADC_DRIVER_H */
