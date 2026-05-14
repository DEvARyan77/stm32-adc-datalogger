/**
 * @file  ring_buffer.h
 */

#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include "adc_driver.h"
#include <stdbool.h>
#include <stdint.h>

#define RING_BUFFER_SIZE    64U   /* must be power of 2 */

void     RingBuffer_Write(const processed_sample_t *sample);
bool     RingBuffer_Read(processed_sample_t *out);
uint32_t RingBuffer_Count(void);

#endif
