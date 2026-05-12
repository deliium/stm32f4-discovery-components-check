#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    /** USER на Discovery + внешняя кнопка на PA0 (подтяжка вверх, активный низкий уровень). */
    bool pa0_held;
    bool pa1_held;
    /** Внешняя кнопка на PA2 (меню / ускоренное падение при удержании в игре). */
    bool pa2_held;
    bool pa3_held;
    /** Фронт нажатия только PA0 — поворот фигуры в игре. */
    bool pa0_press_edge;
    /** Фронт нажатия только PA2 — старт с титула при наличии второй кнопки. */
    bool pa2_press_edge;
    /** Тик горизонтального сдвига (первый кадр нажатия + авто-повтор). */
    bool pa1_move_tick;
    bool pa3_move_tick;
} Buttons;

void buttons_init(void);

/**
 * Опрос с дребезгом и авто-повтором для PA1/PA3; отдельные фронты для PA0 и PA2.
 * @param now_ms monotonic из timebase_now_ms()
 */
void buttons_poll(uint32_t now_ms, Buttons *out);

#endif /* BUTTONS_H */
