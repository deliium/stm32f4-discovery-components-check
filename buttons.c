#include "buttons.h"

#define RCC_AHB1ENR_GPIOAEN    (1UL << 0U)

#define GPIOA_BASE             0x40020000UL
#define GPIOA_MODER            (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_PUPDR            (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIOA_IDR              (*(volatile uint32_t *)(GPIOA_BASE + 0x10UL))

#define RCC_AHB1ENR            (*(volatile uint32_t *)(0x40023800UL + 0x30UL))

#define PIN_PA0                0U
#define PIN_PA1                1U
#define PIN_PA2                2U
#define PIN_PA3                3U

#define RAW_PA1               (1U << 0U)
#define RAW_PA0               (1U << 1U)
#define RAW_PA2               (1U << 2U)
#define RAW_PA3               (1U << 3U)

#define DEBOUNCE_MS            38U
#define HORIZ_REPEAT_DELAY_MS  190U
#define HORIZ_REPEAT_RATE_MS   130U

static uint8_t s_stable;
static uint8_t s_candidate;
static uint32_t s_debounce_deadline;
static uint32_t s_pa1_next_repeat;
static uint32_t s_pa3_next_repeat;
static bool s_pa1_arm_repeat;
static bool s_pa3_arm_repeat;

static bool pin_pressed(uint32_t idr, uint32_t pin)
{
    return (idr & (1UL << pin)) == 0UL;
}

static uint8_t pack_raw(uint32_t idr)
{
    uint8_t v = 0U;

    if (pin_pressed(idr, PIN_PA1)) {
        v |= RAW_PA1;
    }
    if (pin_pressed(idr, PIN_PA0)) {
        v |= RAW_PA0;
    }
    if (pin_pressed(idr, PIN_PA2)) {
        v |= RAW_PA2;
    }
    if (pin_pressed(idr, PIN_PA3)) {
        v |= RAW_PA3;
    }
    return v;
}

void buttons_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    GPIOA_MODER &= ~((3UL << (2U * PIN_PA0)) | (3UL << (2U * PIN_PA1)) |
                     (3UL << (2U * PIN_PA2)) | (3UL << (2U * PIN_PA3)));
    GPIOA_PUPDR &= ~((3UL << (2U * PIN_PA0)) | (3UL << (2U * PIN_PA1)) |
                     (3UL << (2U * PIN_PA2)) | (3UL << (2U * PIN_PA3)));
    GPIOA_PUPDR |= (1UL << (2U * PIN_PA0)) | (1UL << (2U * PIN_PA1)) |
                   (1UL << (2U * PIN_PA2)) | (1UL << (2U * PIN_PA3));

    s_stable = 0U;
    s_candidate = 0U;
    s_debounce_deadline = 0U;
    s_pa1_next_repeat = 0U;
    s_pa3_next_repeat = 0U;
    s_pa1_arm_repeat = false;
    s_pa3_arm_repeat = false;

    s_candidate = pack_raw((uint32_t)GPIOA_IDR);
    s_stable = s_candidate;
}

void buttons_poll(uint32_t now_ms, Buttons *out)
{
    uint8_t raw = pack_raw((uint32_t)GPIOA_IDR);
    bool pa1_move = false;
    bool pa3_move = false;
    bool pa0_edge = false;
    bool pa2_edge = false;

    if (raw != s_candidate) {
        s_candidate = raw;
        s_debounce_deadline = now_ms + DEBOUNCE_MS;
    } else if (((int32_t)(now_ms - s_debounce_deadline) >= 0) && (s_stable != s_candidate)) {
        uint8_t prev = s_stable;

        s_stable = s_candidate;

        if ((((prev & RAW_PA0) == 0U) && ((s_stable & RAW_PA0) != 0U))) {
            pa0_edge = true;
        }
        if ((((prev & RAW_PA2) == 0U) && ((s_stable & RAW_PA2) != 0U))) {
            pa2_edge = true;
        }
    }

    out->pa0_held = ((s_stable & RAW_PA0) != 0U);
    out->pa1_held = ((s_stable & RAW_PA1) != 0U);
    out->pa2_held = ((s_stable & RAW_PA2) != 0U);
    out->pa3_held = ((s_stable & RAW_PA3) != 0U);

    out->pa0_press_edge = pa0_edge;
    out->pa2_press_edge = pa2_edge;

    if (out->pa1_held) {
        if (!s_pa1_arm_repeat) {
            pa1_move = true;
            s_pa1_arm_repeat = true;
            s_pa1_next_repeat = now_ms + HORIZ_REPEAT_DELAY_MS;
        } else if ((int32_t)(now_ms - s_pa1_next_repeat) >= 0) {
            pa1_move = true;
            s_pa1_next_repeat = now_ms + HORIZ_REPEAT_RATE_MS;
        }
    } else {
        s_pa1_arm_repeat = false;
    }

    if (out->pa3_held) {
        if (!s_pa3_arm_repeat) {
            pa3_move = true;
            s_pa3_arm_repeat = true;
            s_pa3_next_repeat = now_ms + HORIZ_REPEAT_DELAY_MS;
        } else if ((int32_t)(now_ms - s_pa3_next_repeat) >= 0) {
            pa3_move = true;
            s_pa3_next_repeat = now_ms + HORIZ_REPEAT_RATE_MS;
        }
    } else {
        s_pa3_arm_repeat = false;
    }

    out->pa1_move_tick = pa1_move;
    out->pa3_move_tick = pa3_move;
}
