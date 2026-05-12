#include "tetris_music.h"

#include "app_config.h"
#include "buzzer.h"
#include "timebase.h"

#include <stdint.h>

typedef struct {
    uint16_t hz;
    int16_t div;
} tetris_step_t;

/* https://github.com/robsoncouto/arduino-songs — tetris.ino, tempo APP_TETRIS_TEMPO */
static const tetris_step_t tetris_melody[] = {
    { 659, 4 },  { 494, 8 },  { 523, 8 },  { 587, 4 },  { 523, 8 },  { 494, 8 },
    { 440, 4 },  { 440, 8 },  { 523, 8 },  { 659, 4 },  { 587, 8 },  { 523, 8 },
    { 494, -4 }, { 523, 8 },  { 587, 4 },  { 659, 4 },
    { 523, 4 },  { 440, 4 },  { 440, 4 },  { 0, 4 },

    { 0, 8 },    { 587, 4 },  { 698, 8 },  { 880, 4 },  { 784, 8 },  { 698, 8 },
    { 659, -4 }, { 523, 8 },  { 659, 4 },  { 587, 8 },  { 523, 8 },
    { 494, 4 },  { 494, 8 },  { 523, 8 },  { 587, 4 },  { 659, 4 },
    { 523, 4 },  { 440, 4 },  { 440, 4 },  { 0, 4 },

    { 659, 2 },  { 523, 2 },  { 587, 2 },  { 494, 2 },  { 523, 2 },  { 440, 2 },  { 494, 1 },

    { 659, 2 },  { 523, 2 },  { 587, 2 },  { 494, 2 },  { 523, 4 },  { 659, 4 },  { 880, 2 },  { 831, 1 },

    { 659, 4 },  { 494, 8 },  { 523, 8 },  { 587, 4 },  { 523, 8 },  { 494, 8 },
    { 440, 4 },  { 440, 8 },  { 523, 8 },  { 659, 4 },  { 587, 8 },  { 523, 8 },
    { 494, -4 }, { 523, 8 },  { 587, 4 },  { 659, 4 },
    { 523, 4 },  { 440, 4 },  { 440, 4 },  { 0, 4 },

    { 0, 8 },    { 587, 4 },  { 698, 8 },  { 880, 4 },  { 784, 8 },  { 698, 8 },
    { 0, 8 },    { 659, 4 },  { 523, 8 },  { 659, 4 },  { 587, 8 },  { 523, 8 },
    { 0, 8 },    { 494, 4 },  { 523, 8 },  { 587, 4 },  { 659, 4 },
    { 0, 8 },    { 523, 4 },  { 440, 8 },  { 440, 4 },  { 0, 4 },
};

#define tetris_notes_count ((uint32_t)(sizeof(tetris_melody) / sizeof(tetris_melody[0])))

static uint32_t s_whole_note_ms;

static uint32_t s_note_index;
/** Конец текущей ноты по timebase_now_ms(). */
static uint32_t s_note_end_ms;
/** Момент снять ШИМ (90 % длины); только если есть тон (= нота не пауза). */
static uint32_t s_tone_off_ms;

static uint16_t s_hz;
static uint8_t s_buzzer_live;

static uint32_t step_duration_ms(int16_t div)
{
    if (div > 0) {
        return s_whole_note_ms / (uint32_t)div;
    }
    if (div < 0) {
        uint32_t base = s_whole_note_ms / (uint32_t)(-div);

        return (base * 3U) / 2U;
    }
    return 0U;
}

static void start_note_at(uint32_t t0_ms)
{
    uint32_t note_ms;
    uint32_t on_ms;

    for (;;) {
        if (step_duration_ms(tetris_melody[s_note_index].div) != 0U) {
            break;
        }
        s_note_index = (s_note_index + 1U) % tetris_notes_count;
    }

    s_hz = tetris_melody[s_note_index].hz;
    note_ms = step_duration_ms(tetris_melody[s_note_index].div);
    s_note_end_ms = t0_ms + note_ms;

    buzzer_off();
    s_buzzer_live = 0U;

    if (s_hz == 0U) {
        /* REST / пауза внутри мелодии */
        s_tone_off_ms = t0_ms;
    } else {
        /* Делаем ноты более связными: короткий зазор между ними вместо грубого staccato. */
        on_ms = (note_ms * 97U) / 100U;
        if (on_ms == 0U) {
            on_ms = note_ms;
        }
        buzzer_tone_hz(s_hz);
        s_buzzer_live = 1U;
        s_tone_off_ms = t0_ms + on_ms;
    }
}

void tetris_music_init(uint32_t t0_ms)
{
    s_whole_note_ms = (60000U * 4U) / (uint32_t)APP_TETRIS_TEMPO;
    s_note_index = 0U;
    start_note_at(t0_ms);
}

void tetris_music_poll(void)
{
    uint32_t now;

    /* Раннее выключение тона (между нотами небольшой зазор). */
    if (s_buzzer_live != 0U) {
        now = timebase_now_ms();
        if ((int32_t)(now - s_tone_off_ms) >= 0) {
            buzzer_off();
            s_buzzer_live = 0U;
        }
    }

    /* Переход к следующей ноте. */
    now = timebase_now_ms();
    if ((int32_t)(now - s_note_end_ms) < 0) {
        return;
    }

    s_note_index = (s_note_index + 1U) % tetris_notes_count;

    /*
     * Стартуем следующую ноту от фактической границы, чтобы не накапливать дрейф,
     * но если цикл занял заметную паузу, привязка к now сохранит ритм.
     */
    start_note_at(now);
}
