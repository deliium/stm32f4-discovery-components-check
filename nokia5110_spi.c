/**
 * @file nokia5110_spi.c
 * @brief Низкоуровневый драйвер PCD8544 (Nokia 5110) для STM32F407VG @ 3.3 V логика.
 *
 * Не использует HAL: прямой доступ к RCC/GPIO/SPI1 по RM0090. Обвязка задаётся локальными
 * константами пинов; при другой разводке достаточно поправить блок n5110_pinmap.
 */

#include "nokia5110_spi.h"

#include <stddef.h>
#include <stdint.h>

#include "app_config.h"
#include "timebase.h"

/* ======================================================================== *
 * Регистровая карта STM32F407 (часть используемых периферий)                    *
 * ======================================================================== */

#define RCC_BASE             0x40023800UL
#define RCC_AHB1ENR          (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB2ENR          (*(volatile uint32_t *)(RCC_BASE + 0x44UL))
#define RCC_AHB1ENR_GPIOAEN  (1UL << 0)
#define RCC_AHB1ENR_GPIOBEN  (1UL << 1)
#define RCC_AHB1ENR_GPIOCEN  (1UL << 2)
#define RCC_APB2ENR_SPI1EN   (1UL << 12)

#define GPIOA_BASE           0x40020000UL
#define GPIOA_MODER          (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_OTYPER         (*(volatile uint32_t *)(GPIOA_BASE + 0x04UL))
#define GPIOA_OSPEEDR        (*(volatile uint32_t *)(GPIOA_BASE + 0x08UL))
#define GPIOA_PUPDR          (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIOA_AFRL           (*(volatile uint32_t *)(GPIOA_BASE + 0x20UL))
#define GPIOA_BSRR           (*(volatile uint32_t *)(GPIOA_BASE + 0x18UL))

#define GPIOB_BASE           0x40020400UL
#define GPIOB_MODER          (*(volatile uint32_t *)(GPIOB_BASE + 0x00UL))
#define GPIOB_OSPEEDR        (*(volatile uint32_t *)(GPIOB_BASE + 0x08UL))
#define GPIOB_BSRR           (*(volatile uint32_t *)(GPIOB_BASE + 0x18UL))

#define GPIOC_BASE           0x40020800UL
#define GPIOC_MODER          (*(volatile uint32_t *)(GPIOC_BASE + 0x00UL))
#define GPIOC_OSPEEDR        (*(volatile uint32_t *)(GPIOC_BASE + 0x08UL))
#define GPIOC_BSRR           (*(volatile uint32_t *)(GPIOC_BASE + 0x18UL))

#if !APP_NOKIA5110_SOFT_SPI
#define SPI1_BASE            0x40013000UL
#define SPI1_CR1             (*(volatile uint32_t *)(SPI1_BASE + 0x00UL))
#define SPI1_CR2             (*(volatile uint32_t *)(SPI1_BASE + 0x04UL))
#define SPI1_SR              (*(volatile uint32_t *)(SPI1_BASE + 0x08UL))
#define SPI1_DR8             (*(volatile uint8_t *)(SPI1_BASE + 0x0CUL))
#define SPI_CR1_SPE          (1UL << 6)
#define SPI_CR1_MSTR         (1UL << 2)
#define SPI_CR1_BR           (7UL << 3) /* f_PCLK/256: медленно, устойчиво на навесных проводах */
#define SPI_CR1_SSM          (1UL << 8)
#define SPI_CR1_SSI          (1UL << 9)
#define SPI_SR_TXE           (1UL << 1)
#define SPI_SR_RXNE          (1UL << 0)
#define SPI_SR_BSY           (1UL << 7)
#endif /* !APP_NOKIA5110_SOFT_SPI */

/* ======================================================================== *
 * Команды / тайминг PCD8544 (см. datasheet Philips PCD8544)                    *
 * ======================================================================== */

/** Function set: расширенный набор инструкций (H=1). */
#define PCD8544_FNSET_EXT    0x21U
/** Function set: базовый набор (H=0), нормальная работа. */
#define PCD8544_FNSET_BASIC  0x20U
/** Базовая команда температуры: к ней добавляются TC0..TC1 (обычно достаточно 0x04). */
#define PCD8544_CMD_TEMP_BASE 0x04U
/** Базовая команда bias: младшие 3 бита задают BS2..0 (часто 0x10|4 для 1:48 MUX). */
#define PCD8544_CMD_BIAS_BASE 0x10U
/** Установка столбца RAM: 0x80 | column, column 0…83. */
#define PCD8544_CMD_SET_X    0x80U
/** Установка банка по Y: 0x40 | bank, bank 0…5 (полоса из 8 строк). */
#define PCD8544_CMD_SET_Y    0x40U

#ifndef N5110_SOFTSPI_DELAY_HI
/** Пауза после фронта SCK в циклах пустого волатильного счётчика (soft-SPI). */
#define N5110_SOFTSPI_DELAY_HI  120U
#endif
#ifndef N5110_SOFTSPI_DELAY_LO
#define N5110_SOFTSPI_DELAY_LO  40U
#endif

/* ======================================================================== *
 * Назначение выводов Discovery ↔ модуль                                            *
 * ======================================================================== */

enum n5110_pinmap {
    PIN_CE   = 4U,  /* PA4  — chip enable, низкий активный */
    PIN_SCK  = 5U,  /* PA5  — SPI1_SCK или bit-bang такт */
    PIN_MOSI = 7U,  /* PA7  — MOSI / DIN */
    PIN_DC   = 0U,  /* PB0  — 0: команда, 1: данные в RAM */
    PIN_RST  = 0U,  /* PC0  — аппаратный сброс дисплея */
};

/* ======================================================================== *
 * Состояние драйвера                                                             *
 * ======================================================================== */

static uint8_t s_fb[NOKIA5110_SPI_BUFLEN];

/* ======================================================================== *
 * Публичные строки                                                                *
 * ======================================================================== */

const char *nokia5110_spi_banner_line(void)
{
    return "Nokia 5110 84x48 PCD8544";
}

/* ======================================================================== *
 * GPIO: CE, D/C, RST, и при soft-SPI — SCK/MOSI                               *
 * ======================================================================== */

static void gpio_ce_high(void)
{
    GPIOA_BSRR = (1UL << PIN_CE);
}

static void gpio_ce_low(void)
{
    GPIOA_BSRR = (1UL << PIN_CE) << 16UL;
}

static void gpio_dc_cmd(void)
{
    GPIOB_BSRR = (1UL << PIN_DC) << 16UL;
}

static void gpio_dc_data(void)
{
    GPIOB_BSRR = (1UL << PIN_DC);
}

/** Низкий уровень на RST дисплея, затем высокий с паузами (известное состояние контроллера). */
static void gpio_rst_pulse(void)
{
    GPIOC_BSRR = (1UL << PIN_RST) << 16UL;
    timebase_delay_ms(10U);
    GPIOC_BSRR = (1UL << PIN_RST);
    timebase_delay_ms(80U);
}

static inline void gpio_sck_low(void)
{
    GPIOA_BSRR = (1UL << PIN_SCK) << 16UL;
}

static inline void gpio_sck_high(void)
{
    GPIOA_BSRR = (1UL << PIN_SCK);
}

static inline void gpio_mosi_set(int level)
{
    if (level) {
        GPIOA_BSRR = (1UL << PIN_MOSI);
    } else {
        GPIOA_BSRR = (1UL << PIN_MOSI) << 16UL;
    }
}

/**
 * Программный SPI, Motorola mode 0: CPOL=0, CPHA=0, MSB first.
 * Данные на MOSI стабильны до нарастающего фронта SCK (как в распространённых примерах Arduino).
 */
static void soft_spi_shift_u8(uint8_t b)
{
    unsigned int bit;

    gpio_sck_low();
    for (bit = 0U; bit < 8U; bit++) {
        gpio_mosi_set((int)((b & 0x80U) != 0U));
        b = (uint8_t)(b << 1);
        gpio_sck_high();
        {
            volatile uint32_t spin;
            for (spin = 0U; spin < N5110_SOFTSPI_DELAY_HI; spin++) {
            }
        }
        gpio_sck_low();
        {
            volatile uint32_t spin;
            for (spin = 0U; spin < N5110_SOFTSPI_DELAY_LO; spin++) {
            }
        }
    }
}

/* ======================================================================== *
 * Инициализация тактирования и линий                                            *
 * ======================================================================== */

#if !APP_NOKIA5110_SOFT_SPI
static void spi_hw_tx_u8(uint8_t b)
{
    while ((SPI1_SR & SPI_SR_TXE) == 0U) {
    }
    SPI1_DR8 = b;
    while ((SPI1_SR & SPI_SR_RXNE) == 0U) {
    }
    (void)SPI1_DR8;
    while ((SPI1_SR & SPI_SR_BSY) != 0U) {
    }
}

static void spi_peripheral_init(void)
{
    uint32_t cr1;

    SPI1_CR1 = 0U;
    SPI1_CR2 = 0U;
    cr1 = SPI_CR1_MSTR | SPI_CR1_BR | SPI_CR1_SSM | SPI_CR1_SSI | SPI_CR1_SPE;
#if APP_SPI_MODE == 3U
    cr1 |= 3UL; /* CPOL=1, CPHA=1 */
#elif APP_SPI_MODE == 1U
    cr1 |= 1UL; /* CPHA=1 */
#elif APP_SPI_MODE == 2U
    cr1 |= 2UL; /* CPOL=1 */
#endif
    SPI1_CR1 = cr1;
}
#endif /* !APP_NOKIA5110_SOFT_SPI */

static void bus_gpio_init(void)
{
    uint32_t moder_a;

    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
#if !APP_NOKIA5110_SOFT_SPI
    RCC_APB2ENR |= RCC_APB2ENR_SPI1EN;
#endif
    (void)RCC_AHB1ENR;
#if !APP_NOKIA5110_SOFT_SPI
    (void)RCC_APB2ENR;
#endif

    moder_a = GPIOA_MODER;
    moder_a &= ~((3UL << (PIN_CE * 2U)) | (3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));
#if APP_NOKIA5110_SOFT_SPI
    moder_a |= ((1UL << (PIN_CE * 2U)) | (1UL << (PIN_SCK * 2U)) | (1UL << (PIN_MOSI * 2U)));
#else
    moder_a |= ((1UL << (PIN_CE * 2U)) | (2UL << (PIN_SCK * 2U)) | (2UL << (PIN_MOSI * 2U)));
#endif
    GPIOA_MODER = moder_a;
    GPIOA_OTYPER &= ~((1UL << PIN_CE) | (1UL << PIN_SCK) | (1UL << PIN_MOSI));
    GPIOA_OSPEEDR |= ((3UL << (PIN_CE * 2U)) | (3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));
    GPIOA_PUPDR &= ~((3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));

#if APP_NOKIA5110_SOFT_SPI
    gpio_sck_low();
    gpio_mosi_set(0);
#else
    {
        uint32_t afrl;

        afrl = GPIOA_AFRL;
        afrl &= ~((15UL << (PIN_SCK * 4U)) | (15UL << (PIN_MOSI * 4U)));
        afrl |= ((5UL << (PIN_SCK * 4U)) | (5UL << (PIN_MOSI * 4U))); /* AF5 = SPI1 */
        GPIOA_AFRL = afrl;
    }
#endif
    gpio_ce_high();

    moder_a = GPIOB_MODER;
    moder_a &= ~(3UL << (PIN_DC * 2U));
    moder_a |= (1UL << (PIN_DC * 2U));
    GPIOB_MODER = moder_a;
    GPIOB_OSPEEDR |= (3UL << (PIN_DC * 2U));
    gpio_dc_cmd();

    moder_a = GPIOC_MODER;
    moder_a &= ~(3UL << (PIN_RST * 2U));
    moder_a |= (1UL << (PIN_RST * 2U));
    GPIOC_MODER = moder_a;
    GPIOC_OSPEEDR |= (3UL << (PIN_RST * 2U));
    GPIOC_BSRR = (1UL << PIN_RST);

#if !APP_NOKIA5110_SOFT_SPI
    spi_peripheral_init();
#endif
}

/* ======================================================================== *
 * Передача байта на линию DIN (CE и D/C снаружи)                                *
 * ======================================================================== */

static void n5110_shift_out_u8(uint8_t b)
{
#if APP_NOKIA5110_SOFT_SPI
    soft_spi_shift_u8(b);
#else
    spi_hw_tx_u8(b);
#endif
}

/**
 * Один байт команды: D/C=0, CE вниз на время сдвига (по байту — как в SparkFun).
 * Удержание CE на несколько байт подряд на части модулей даёт «пустой» экран.
 */
static void n5110_tx_cmd_byte(uint8_t c)
{
    gpio_dc_cmd();
    gpio_ce_low();
    n5110_shift_out_u8(c);
    gpio_ce_high();
}

static void n5110_tx_data_byte(uint8_t d)
{
    gpio_dc_data();
    gpio_ce_low();
    n5110_shift_out_u8(d);
    gpio_ce_high();
}

/** Адрес для записи в RAM: сначала столбец, затем банк Y (согласовано с gotoXY в Arduino-примерах). */
static void n5110_goto_xy(uint8_t column, uint8_t bank)
{
    n5110_tx_cmd_byte((uint8_t)(PCD8544_CMD_SET_X | (column & 0x7FU)));
    n5110_tx_cmd_byte((uint8_t)(PCD8544_CMD_SET_Y | (bank & 0x07U)));
}

#if APP_NOKIA5110_BITREV_COLUMNS
static uint8_t reverse_u8(uint8_t v)
{
    v = (uint8_t)(((v & 0xF0U) >> 4) | ((v & 0x0FU) << 4));
    v = (uint8_t)(((v & 0xCCU) >> 2) | ((v & 0x33U) << 2));
    v = (uint8_t)(((v & 0xAAU) >> 1) | ((v & 0x55U) << 1));
    return v;
}
#endif

static uint8_t n5110_prepare_column_byte(uint8_t raw)
{
#if APP_NOKIA5110_BITREV_COLUMNS
    return reverse_u8(raw);
#else
    return raw;
#endif
}

/* ======================================================================== *
 * Публичный API буфера                                                          *
 * ======================================================================== */

uint8_t *nokia5110_spi_fb_ptr(void)
{
    return s_fb;
}

void nokia5110_spi_fb_clear(uint8_t fill_byte)
{
    unsigned int i;

    for (i = 0U; i < NOKIA5110_SPI_BUFLEN; i++) {
        s_fb[i] = fill_byte;
    }
}

void nokia5110_spi_fb_set_byte(uint8_t page, uint8_t x, uint8_t v)
{
    if ((page >= NOKIA5110_SPI_PAGES) || (x >= NOKIA5110_SPI_WIDTH)) {
        return;
    }
    s_fb[(size_t)page * (size_t)NOKIA5110_SPI_WIDTH + (size_t)x] = v;
}

/* ======================================================================== *
 * Инициализация контроллера и выгрузка кадра                                   *
 * ======================================================================== */

bool nokia5110_spi_display_init(void)
{
    uint8_t vop;

    bus_gpio_init();
    gpio_rst_pulse();

    /* Расширенные команды: VOP, температурный коэффициент, bias; затем базовый набор + display on. */
    n5110_tx_cmd_byte(PCD8544_FNSET_EXT);
    vop = (uint8_t)(0x80U | ((uint8_t)APP_NOKIA5110_CONTRAST & 0x7FU));
    n5110_tx_cmd_byte(vop);
    n5110_tx_cmd_byte((uint8_t)(PCD8544_CMD_TEMP_BASE | ((uint8_t)APP_NOKIA5110_TEMP & 3U)));
    n5110_tx_cmd_byte((uint8_t)(PCD8544_CMD_BIAS_BASE | ((uint8_t)APP_NOKIA5110_BIAS & 7U)));
    n5110_tx_cmd_byte(PCD8544_FNSET_BASIC);
    n5110_tx_cmd_byte((uint8_t)APP_NOKIA5110_DISPCTRL);

    nokia5110_spi_fb_clear(0x00U);
    nokia5110_spi_flush();
    return true;
}

void nokia5110_spi_flush(void)
{
#if APP_NOKIA5110_FLUSH_STREAM504
    unsigned int i;

    n5110_goto_xy(0U, 0U);
    for (i = 0U; i < (unsigned int)NOKIA5110_SPI_BUFLEN; i++) {
        n5110_tx_data_byte(n5110_prepare_column_byte(s_fb[i]));
    }
#else
    unsigned int bank;
    unsigned int col;

    for (bank = 0U; bank < (unsigned int)NOKIA5110_SPI_PAGES; bank++) {
        n5110_goto_xy(0U, (uint8_t)bank);
        for (col = 0U; col < (unsigned int)NOKIA5110_SPI_WIDTH; col++) {
            n5110_tx_data_byte(
                n5110_prepare_column_byte(s_fb[(size_t)bank * (size_t)NOKIA5110_SPI_WIDTH + (size_t)col]));
        }
    }
#endif
}
