#ifndef TETRIS_GAME_H
#define TETRIS_GAME_H

#include <stdint.h>

#include "app_config.h"
#include "buttons.h"

void tetris_init(uint32_t now_ms);

/** Один игровой кадр: обновляет логику и заполняет frame 8×N для max7219_blit_rows_u8. */
void tetris_step(uint32_t now_ms,
                 Buttons const *btn,
                 uint8_t (*frame)[APP_MAX7219_NUM_DEVICES]);

#endif /* TETRIS_GAME_H */
