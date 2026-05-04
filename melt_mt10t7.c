/**
 * @file melt_mt10t7.c
 * @brief Драйвер МТ-10Т7 (БИС К561КТ04 и аналоги): шина DB0…DB3, A0, WR1, ^WR2.
 *
 * Разводка по умолчанию (STM32F4-Discovery, порт PE):
 *   A0  -> PE8,  ^WR2 -> PE9 (активный L), WR1 -> PE10,
 *   DB0 -> PE11, DB1 -> PE12, DB2 -> PE13, DB3 -> PE14.
 * Запись при WR1=H и WR2=L. В неактивном состоянии WR1=L, WR2=H.
 */

#include "melt_mt10t7.h"

#include <stdint.h>

#include "app_config.h"
#include "timebase.h"

#define RCC_BASE            0x40023800UL
#define RCC_AHB1ENR         (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_AHB1ENR_GPIOEEN (1UL << 4)

#define GPIOE_BASE          0x40021000UL
#define GPIOE_MODER         (*(volatile uint32_t *)(GPIOE_BASE + 0x00UL))
#define GPIOE_OSPEEDR       (*(volatile uint32_t *)(GPIOE_BASE + 0x08UL))
#define GPIOE_PUPDR         (*(volatile uint32_t *)(GPIOE_BASE + 0x0CUL))
#define GPIOE_BSRR          (*(volatile uint32_t *)(GPIOE_BASE + 0x18UL))

/* Выводы PE8…PE14 */
enum melt_pin {
    PIN_A0  = 8U,
    PIN_WR2 = 9U,
    PIN_WR1 = 10U,
    PIN_DB0 = 11U,
    PIN_DB1 = 12U,
    PIN_DB2 = 13U,
    PIN_DB3 = 14U,
};

static void delay_wr(void)
{
    volatile unsigned int n;

    for (n = 0U; n < (unsigned int)APP_MELT_WR_DELAY_CYCLES; n++) {
        __asm volatile("" ::: "memory");
    }
}

/**
 * Установить уровни на линиях модуля (одна атомарная запись BSRR на PE8…14).
 * @param a0   уровень A0 (1 = данные, 0 = адрес)
 * @param wr1  WR1
 * @param wr2  WR2
 * @param db   младшие 4 бита на DB3…DB0 (DB3 — MSB полубайта)
 */
static void bus_levels(unsigned int a0, unsigned int wr1, unsigned int wr2, unsigned int db)
{
    uint32_t set = 0UL;
    uint32_t clr = 0UL;
    unsigned int d = db & 0xFU;

    if (a0 != 0U) {
        set |= 1UL << PIN_A0;
    } else {
        clr |= 1UL << (PIN_A0 + 16U);
    }
    if (wr1 != 0U) {
        set |= 1UL << PIN_WR1;
    } else {
        clr |= 1UL << (PIN_WR1 + 16U);
    }
    if (wr2 != 0U) {
        set |= 1UL << PIN_WR2;
    } else {
        clr |= 1UL << (PIN_WR2 + 16U);
    }
    if ((d & 1U) != 0U) {
        set |= 1UL << PIN_DB0;
    } else {
        clr |= 1UL << (PIN_DB0 + 16U);
    }
    if ((d & 2U) != 0U) {
        set |= 1UL << PIN_DB1;
    } else {
        clr |= 1UL << (PIN_DB1 + 16U);
    }
    if ((d & 4U) != 0U) {
        set |= 1UL << PIN_DB2;
    } else {
        clr |= 1UL << (PIN_DB2 + 16U);
    }
    if ((d & 8U) != 0U) {
        set |= 1UL << PIN_DB3;
    } else {
        clr |= 1UL << (PIN_DB3 + 16U);
    }

    GPIOE_BSRR = set | clr;
}

/** Неактивное состояние строба: WR1=L, WR2=H. */
static void wr_idle(unsigned int a0, unsigned int db)
{
    bus_levels(a0, 0U, 1U, db);
}

/** Импульс записи: предустановка -> активный WR -> удержание после снятия. */
static void wr_pulse(unsigned int a0, unsigned int db)
{
    wr_idle(a0, db);
    delay_wr();
    bus_levels(a0, 1U, 0U, db);
    delay_wr();
    wr_idle(a0, db);
    delay_wr();
}

static void write_address(uint8_t addr)
{
    wr_pulse(0U, (unsigned int)(addr & 0xFU));
}

static void write_data_nibble(uint8_t nib)
{
    wr_pulse(1U, (unsigned int)(nib & 0xFU));
}

/** Младшая / старшая тетрады: биты DB3…DB0 = a,d,e,g и f,c,b,h (см. даташит МЭЛТ). */
static const uint8_t s_seg_L[10] = {
    /* DB3=a, DB2=d, DB1=e, DB0=g — для 3, 5, 9 нужны a,d,g при e=0 → 0xD, не 0xB. */
    0xEU, 0x0U, 0xFU, 0xDU, 0x1U, 0xDU, 0xFU, 0x8U, 0xFU, 0xDU,
};
static const uint8_t s_seg_H[10] = {
    0xEU, 0x6U, 0x2U, 0x6U, 0xEU, 0xCU, 0xCU, 0x6U, 0xEU, 0xEU,
};

static void gpio_init(void)
{
    uint32_t moder;
    uint32_t mask;
    unsigned int p;

    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOEEN;

    /* MODER: 01 = выход для PE8…PE14 */
    mask = 0UL;
    for (p = 8U; p <= 14U; p++) {
        mask |= 3UL << (2U * p);
    }
    moder = GPIOE_MODER;
    moder &= ~mask;
    for (p = 8U; p <= 14U; p++) {
        moder |= 1UL << (2U * p);
    }
    GPIOE_MODER = moder;

    /* Скорость нарастания: 01 = 25 MHz class, 10 = 50 MHz — достаточно для WR. */
    {
        uint32_t ospeed = GPIOE_OSPEEDR;

        for (p = 8U; p <= 14U; p++) {
            ospeed &= ~(3UL << (2U * p));
            ospeed |= 2UL << (2U * p);
        }
        GPIOE_OSPEEDR = ospeed;
    }

    GPIOE_PUPDR &= ~((3UL << 16U) | (3UL << 18U) | (3UL << 20U) | (3UL << 22U) | (3UL << 24U)
        | (3UL << 26U) | (3UL << 28U));

    wr_idle(0U, 0U);
}

const char *melt_mt10t7_banner_line(void)
{
    return "MELT MT-10T7 class 4-bit parallel (PE8..PE14)";
}

bool melt_mt10t7_init(void)
{
    gpio_init();
    timebase_delay_ms(2U);

    /* Разблокировка шины: запись DB0=H по адресу 0Fh. */
    write_address(0x0FU);
    write_data_nibble(0x1U);

    melt_mt10t7_clear_all();
    return true;
}

void melt_mt10t7_clear_all(void)
{
    unsigned int i;

    write_address(0U);
    for (i = 0U; i < (unsigned int)MELT_MT10T7_NUM_POSITIONS; i++) {
        write_data_nibble(0U);
        write_data_nibble(0U);
    }
}

bool melt_mt10t7_put_digit(unsigned int position, unsigned int digit)
{
    if ((position >= (unsigned int)MELT_MT10T7_NUM_POSITIONS) || (digit > 9U)) {
        return false;
    }
    write_address((uint8_t)position);
    write_data_nibble(s_seg_L[digit]);
    write_data_nibble(s_seg_H[digit]);
    return true;
}

void melt_mt10t7_show_digits_0_through_9(void)
{
    unsigned int pos;

    write_address(0U);
    for (pos = 0U; pos < (unsigned int)MELT_MT10T7_NUM_POSITIONS; pos++) {
        write_data_nibble(s_seg_L[pos]);
        write_data_nibble(s_seg_H[pos]);
    }
}
