/**
 * @file  ring_buffer.c
 * @brief Lock-free single-producer single-consumer ring buffer.
 *        Writer = processing task, Reader = transmit task.
 *        Uses memory barriers for correctness without a mutex.
 */

#include "ring_buffer.h"
#include "cmsis_gcc.h"   /* __DMB() */
#include <string.h>

/* ── Storage ──────────────────────────────────────────────────────────── */
static processed_sample_t rb_buf[RING_BUFFER_SIZE];
static volatile uint32_t  rb_head = 0;   /* written by producer */
static volatile uint32_t  rb_tail = 0;   /* written by consumer */

void RingBuffer_Write(const processed_sample_t *sample)
{
    uint32_t next_head = (rb_head + 1) % RING_BUFFER_SIZE;

    if (next_head == rb_tail) {
        /* Buffer full — overwrite oldest (telemetry is best-effort) */
        rb_tail = (rb_tail + 1) % RING_BUFFER_SIZE;
    }

    rb_buf[rb_head] = *sample;
    __DMB();                        /* ensure write visible before head update */
    rb_head = next_head;
}

bool RingBuffer_Read(processed_sample_t *out)
{
    if (rb_tail == rb_head) {
        return false;               /* empty */
    }

    *out = rb_buf[rb_tail];
    __DMB();
    rb_tail = (rb_tail + 1) % RING_BUFFER_SIZE;
    return true;
}

uint32_t RingBuffer_Count(void)
{
    return (rb_head - rb_tail + RING_BUFFER_SIZE) % RING_BUFFER_SIZE;
}
