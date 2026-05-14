# STM32 Multi-Channel ADC Data Logger

Real-time 4-channel ADC acquisition pipeline on STM32F411RE with FreeRTOS task architecture, DMA-backed sampling, IIR filtering, and UART CSV telemetry.

## Architecture

```
[ADC HW] --DMA--> [ACQ Task] --Queue--> [PROC Task] --RingBuf--> [TX Task] --UART-->
```

Three FreeRTOS tasks at separate priorities:

| Task | Priority | Role |
|------|----------|------|
| ACQ  | 3 (highest) | Triggers DMA burst, waits on semaphore from TC ISR, enqueues raw samples |
| PROC | 2 | Calibration + IIR low-pass filter (Q8 fixed-point), converts counts → mV |
| TX   | 1 (lowest)  | Drains ring buffer, formats CSV, sends over UART at 115200 |

## Key Design Decisions

- **DMA circular mode** — ADC data lands in `dma_buf[]` without CPU involvement; TC ISR gives a binary semaphore to unblock ACQ task
- **Fixed-point IIR filter** — `alpha = 26/256 ≈ 0.1`, no floating-point unit required
- **Lock-free ring buffer** — SPSC with `__DMB()` memory barriers; no mutex overhead on the hot path
- **Queue between ACQ and PROC** — decouples jitter-sensitive acquisition from heavier processing

## Hardware

- **Board:** STM32F411RE Nucleo-64
- **ADC inputs:** PA0 (CH0), PA1 (CH1), PA4 (CH2), PB0 (CH3)
- **UART:** USART2 on PA2/PA3 → ST-Link virtual COM port
- **Sample rate:** 100 Hz per channel

## UART Output Format

```
timestamp_ms,ch0_mV,ch1_mV,ch2_mV,ch3_mV
1024,1650,823,3012,245
1034,1651,820,3015,247
```

## Build

```bash
# Using STM32CubeIDE: import project, build, flash
# Or arm-none-eabi-gcc + make (Makefile in root)
make -j4
make flash   # requires st-flash
```

## Dependencies

- STM32CubeF4 HAL v1.8+
- FreeRTOS v10+
- arm-none-eabi-gcc 10+
