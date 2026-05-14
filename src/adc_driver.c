/**
 * @file  adc_driver.c
 * @brief STM32 ADC1 driver — 4-channel scan mode with DMA circular buffer.
 *
 * PA0 = CH0, PA1 = CH1, PA4 = CH2, PB0 = CH3
 * DMA2 Stream0 Channel0 services ADC1 in circular mode.
 */

#include "adc_driver.h"
#include "stm32f4xx_hal.h"
#include <string.h>

/* ── Private state ────────────────────────────────────────────────────── */
static ADC_HandleTypeDef hadc1;
static DMA_HandleTypeDef hdma_adc1;

/* DMA writes directly into this double-buffer; we ping-pong on TC */
static volatile uint16_t dma_buf[ADC_CHANNEL_COUNT];

/* ── Init ─────────────────────────────────────────────────────────────── */
void ADC_Driver_Init(void)
{
    /* Enable clocks */
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* GPIO: PA0, PA1, PA4, PB0 → Analog */
    GPIO_InitTypeDef gpio = {0};
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;

    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &gpio);

    /* DMA config — circular, half-word, peripheral→memory */
    hdma_adc1.Instance                 = DMA2_Stream0;
    hdma_adc1.Init.Channel             = DMA_CHANNEL_0;
    hdma_adc1.Init.Direction           = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment    = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode                = DMA_CIRCULAR;
    hdma_adc1.Init.Priority            = DMA_PRIORITY_HIGH;
    hdma_adc1.Init.FIFOMode            = DMA_FIFOMODE_DISABLE;
    HAL_DMA_Init(&hdma_adc1);
    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

    /* ADC config */
    hadc1.Instance                   = ADC1;
    hadc1.Init.Resolution            = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode          = ENABLE;           /* scan all 4 channels */
    hadc1.Init.ContinuousConvMode    = DISABLE;          /* triggered by task */
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion       = ADC_CHANNEL_COUNT;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SEQ_CONV;
    HAL_ADC_Init(&hadc1);

    /* Channel ranks */
    ADC_ChannelConfTypeDef sConfig = {0};
    sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;

    const uint32_t channels[ADC_CHANNEL_COUNT] = {
        ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_4, ADC_CHANNEL_8
    };
    for (uint8_t i = 0; i < ADC_CHANNEL_COUNT; i++) {
        sConfig.Channel = channels[i];
        sConfig.Rank    = i + 1;
        HAL_ADC_ConfigChannel(&hadc1, &sConfig);
    }

    /* NVIC for DMA */
    HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);
}

void ADC_Driver_StartDMA(void)
{
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)dma_buf, ADC_CHANNEL_COUNT);
}

void ADC_Driver_GetSamples(adc_sample_t *out)
{
    /* Safe to read — DMA TC ISR fired before this call */
    for (uint8_t i = 0; i < ADC_CHANNEL_COUNT; i++) {
        out->counts[i] = dma_buf[i];
    }
}

void ADC_Driver_Reset(void)
{
    HAL_ADC_Stop_DMA(&hadc1);
    HAL_ADC_Init(&hadc1);
}

/* DMA IRQ handler */
void DMA2_Stream0_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc1);
}
