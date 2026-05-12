#ifndef TETRIS_MUSIC_H
#define TETRIS_MUSIC_H

#include <stdint.h>

/**
 * Коробейники (Tetris theme A), аранжировка как в arduino-songs (Robson Couto, 2019).
 *
 * Фоновое воспроизведение: вызывайте tetris_music_poll() достаточно часто (лучше
 * хотя бы раз в миллисекунду), например в основном цикле и во время ожидания кадра.
 */
void tetris_music_init(uint32_t t0_ms);

void tetris_music_poll(void);

#endif /* TETRIS_MUSIC_H */
