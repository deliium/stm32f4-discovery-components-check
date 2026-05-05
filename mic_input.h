#ifndef MIC_INPUT_H
#define MIC_INPUT_H

#include <stdint.h>

/* Инициализация DWT и ADC1_IN11 (PC1) для съема аудио. */
void mic_input_init(void);

/* Снимает samples_count 8-битных сэмплов с заданной частотой. */
void mic_input_capture_u8(uint8_t *dst, uint32_t samples_count, uint32_t sample_rate_hz);

#endif /* MIC_INPUT_H */
