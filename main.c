/**
 * @file main.c
 * @brief Демо STM32F407-Discovery: Tetris + MAX7219 + музыка Tetris через JACK.
 */

#include <stdint.h>

#include "app_config.h"
#include "buttons.h"
#include "buzzer.h"
#include "itm_trace.h"
#include "max7219.h"
#include "tetris_game.h"
#include "tetris_music.h"
#include "timebase.h"

#define MAIN_FRAME_MS  13U

int main(void)
{
    uint8_t frame[8][APP_MAX7219_NUM_DEVICES];

    itm_trace_init();
    timebase_init((uint32_t)APP_SYSCLK_HZ);

    itm_trace_puts("STM32F407-Discovery boot, HCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts(" Hz\r\n");
    itm_trace_puts(max7219_wiring_banner());
    itm_trace_puts("\r\n");
    itm_trace_puts(buzzer_wiring_banner());
    itm_trace_puts("\r\n");

    buzzer_init();

    if (!max7219_init()) {
        itm_trace_puts("max7219: init FAILED\r\n");
        for (;;) {
            buzzer_poll();
        }
    }
    itm_trace_puts("max7219: init OK\r\n");

    buttons_init();
    tetris_init(timebase_now_ms());
    tetris_music_init(timebase_now_ms());
    itm_trace_puts("tetris: music via JACK stereo (L=R)\r\n");

    for (;;) {
        uint32_t t0 = timebase_now_ms();
        Buttons btn;

        buttons_poll(t0, &btn);
        tetris_step(t0, &btn, frame);
        max7219_blit_rows_u8(frame);
        tetris_music_poll();
        buzzer_poll();

        while ((int32_t)(timebase_now_ms() - (t0 + MAIN_FRAME_MS)) < 0) {
            tetris_music_poll();
            buzzer_poll();
        }
    }
}
