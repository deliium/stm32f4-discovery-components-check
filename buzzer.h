#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>

void buzzer_init(void);

/**
 * Пассивная пищалка: прямоугольный сигнал с частотой @p hz (~50 % скважность).
 * @param hz частота или 0 — выключить выход.
 */
void buzzer_tone_hz(uint16_t hz);

void buzzer_off(void);
void buzzer_poll(void);

const char *buzzer_wiring_banner(void);

#endif /* BUZZER_H */
