/**
 * @file ssd1306_spi.c
 * @brief Низкий уровень: SPI к OLED SSD1306 (0.96") или SH1107 (1.3") на STM32F407VG.
 *
 * @par Обвязка (Discovery + внешний модуль)
 * - SPI1: PA5 = SCK, PA7 = MOSI (alternate function AF5).
 * - PA4 = CS, PB0 = DC, PC0 = RES — выходы GPIO push-pull.
 *
 * @par Протокол модуля 4-wire SPI
 * - Прижать CS на время всей посылки одной операции: многобайтовая команда с аргументами —
 *   без перевода CS в «1» между аргументами; иначе контроллер теряет контекст команды.
 * - DC = L: следующие байты на SPI — команды/параметры; DC = H — данные памяти (картинка).
 *
 * @par Ветви компиляции
 * Режим задаёт APP_OLED_PANEL в app_config.h; неиспользуемые функции противоположной панели
 * исключаются на этапе препроцессора.
 */

#include "ssd1306_spi.h"

#include <stddef.h>
#include <stdint.h>

#include "app_config.h"
#include "timebase.h"

/*===========================================================================*
 * Регистры STM32F407 (RM0090), без заголовков CMSIS HAL.                       *
 *===========================================================================*/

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

#define SPI1_BASE            0x40013000UL
#define SPI1_CR1             (*(volatile uint32_t *)(SPI1_BASE + 0x00UL))
#define SPI1_CR2             (*(volatile uint32_t *)(SPI1_BASE + 0x04UL))
#define SPI1_SR              (*(volatile uint32_t *)(SPI1_BASE + 0x08UL))
/** Доступ 8-битным к DR снижает риск ошибочной ширины кадра на F4 SPI. */
#define SPI1_DR8             (*(volatile uint8_t *)(SPI1_BASE + 0x0CUL))

/* SPI CR1 биты управления режимом (master, Baud rate divider, программное NSS). */
#define SPI_CR1_SPE          (1UL << 6)
#define SPI_CR1_MSTR         (1UL << 2)
/** BR = 111 → деление fPCLK/256 (~62.5 kHz SPI при 16 MHz APB2) — медленнее, надёжнее на длинных проводках. */
#define SPI_CR1_BR           (7UL << 3)
#define SPI_CR1_SSM          (1UL << 8)
#define SPI_CR1_SSI          (1UL << 9)

#define SPI_SR_TXE           (1UL << 1)
#define SPI_SR_RXNE          (1UL << 0)
#define SPI_SR_BSY           (1UL << 7)

/*===========================================================================*
 * Назначение выводов (проект пользователя можно менять в одном enum).           *
 *===========================================================================*/

enum oled_spi_pin_assignment {
    PIN_CS   = 4U,  /* PA4 */
    PIN_SCK  = 5U,  /* PA5 AF5 SPI1_SCK */
    PIN_MOSI = 7U,  /* PA7 AF5 SPI1_MOSI */
    PIN_DC   = 0U,  /* PB0 */
    PIN_RES  = 0U,  /* PC0 */
};

static uint8_t s_fb[SSD1306_SPI_BUFLEN];

/*===========================================================================*
 * Публичные строки конфигурации (для ITM или отладочного вывода UART).        *
 *===========================================================================*/

const char *ssd1306_spi_driver_name(void)
{
#if APP_OLED_PANEL == OLED_PANEL_SH1107_130
    return "SH1107";
#else
    return "SSD1306";
#endif
}

const char *ssd1306_spi_panel_label(void)
{
#if APP_OLED_PANEL == OLED_PANEL_SH1107_130
    return "1.30\" SPI SH1107";
#else
    return "0.96\" SPI SSD1306";
#endif
}

/*===========================================================================*
 * Обвязка CS / DC / RST и тактирование периферии                             *
 *===========================================================================*/

/** CS активен по нулю на типичном модуле: «idle» высокий через BSRR set bit 4. */
static void gpio_set_cs_high(void)
{
    GPIOA_BSRR = (1UL << PIN_CS);
}

static void gpio_set_cs_low(void)
{
    GPIOA_BSRR = (1UL << PIN_CS) << 16UL; /* BR (reset) нижнее полое BSRR → к нулю */
}

/** DC=L : трактовать байты как команды OLED. */
static void gpio_dc_cmd(void)
{
    GPIOB_BSRR = (1UL << PIN_DC) << 16UL;
}

/** DC=H : поток записи GDDRAM после настройки адреса. */
static void gpio_dc_data(void)
{
    GPIOB_BSRR = (1UL << PIN_DC);
}

/** Жёсткий сброс модуля шиной RES: длинные паузы упрощают старт «зависшего» OLED. */
static void gpio_res_pulse(void)
{
    GPIOC_BSRR = (1UL << PIN_RES) << 16UL;
    timebase_delay_ms(10U);
    GPIOC_BSRR = (1UL << PIN_RES);
    timebase_delay_ms(120U);
}

/**
 * Такты включаются до любого доступа к регистрам чужой периферии.
 *
 * MOSI/SCK переводятся в AF5, CS — GPIO out. Спид «very high» на линии SPI допустим здесь потому что
 * фактический битрейт ограничен делителем SPI; при EMC-проблемах можно понизить OSPEEDR.
 */
static void spi_init_hw(void)
{
    uint32_t v;

    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    RCC_APB2ENR |= RCC_APB2ENR_SPI1EN;
    (void)RCC_AHB1ENR; /* синхронизация после включения тактов перед доступом к GPIO */
    (void)RCC_APB2ENR;

    v = GPIOA_MODER;
    v &= ~((3UL << (PIN_CS * 2U)) | (3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));
    v |= ((1UL << (PIN_CS * 2U)) | (2UL << (PIN_SCK * 2U)) | (2UL << (PIN_MOSI * 2U)));
    GPIOA_MODER = v;
    GPIOA_OTYPER &= ~((1UL << PIN_CS) | (1UL << PIN_SCK) | (1UL << PIN_MOSI));
    GPIOA_OSPEEDR |= ((3UL << (PIN_CS * 2U)) | (3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));
    GPIOA_PUPDR &= ~((3UL << (PIN_SCK * 2U)) | (3UL << (PIN_MOSI * 2U)));

    v = GPIOA_AFRL;
    v &= ~((15UL << (PIN_SCK * 4U)) | (15UL << (PIN_MOSI * 4U)));
    v |= ((5UL << (PIN_SCK * 4U)) | (5UL << (PIN_MOSI * 4U))); /* AF5 = SPI1 */
    GPIOA_AFRL = v;
    gpio_set_cs_high();

    v = GPIOB_MODER;
    v &= ~(3UL << (PIN_DC * 2U));
    v |= (1UL << (PIN_DC * 2U));
    GPIOB_MODER = v;
    GPIOB_OSPEEDR |= (3UL << (PIN_DC * 2U));
    gpio_dc_cmd();

    v = GPIOC_MODER;
    v &= ~(3UL << (PIN_RES * 2U));
    v |= (1UL << (PIN_RES * 2U));
    GPIOC_MODER = v;
    GPIOC_OSPEEDR |= (3UL << (PIN_RES * 2U));
    GPIOC_BSRR = (1UL << PIN_RES);

    SPI1_CR1 = 0U;
    SPI1_CR2 = 0U;
    SPI1_CR1 = SPI_CR1_MSTR | SPI_CR1_BR | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1_CR1 |= SPI_CR1_SPE;
}

/**
 * Один байт master TX full-duplex: приёмник всё равно сдвигает RX, нужно очистить DR,
 * чтобы не копился мусор / флаг overrun.
 */
static void spi_tx_u8(uint8_t b)
{
    while ((SPI1_SR & SPI_SR_TXE) == 0U) {
        /* Spin; при зависшем SPI здесь возможен вечный цикл — в отладчике ставить точку здесь */
    }
    SPI1_DR8 = b;
    while ((SPI1_SR & SPI_SR_RXNE) == 0U) {
    }
    (void)SPI1_DR8;
    while ((SPI1_SR & SPI_SR_BSY) != 0U) {
    }
}

/**
 * Одна транзакция команды OLED: несколько байт подряд, DC=L, CS активен между ними.
 */
static void ssd1306_spi_cmd_burst(const uint8_t *cmds, unsigned int len)
{
    unsigned int i;

    if ((len == 0U) || (cmds == NULL)) {
        return;
    }
    gpio_set_cs_low();
    gpio_dc_cmd();
    for (i = 0U; i < len; i++) {
        spi_tx_u8(cmds[i]);
    }
    gpio_set_cs_high();
}

static void ssd1306_write_cmd_byte(uint8_t c)
{
    ssd1306_spi_cmd_burst(&c, 1U);
}

/** Блок данных на запись памяти: DC=H. */
static void ssd1306_write_data_block(const uint8_t *buf, unsigned int len)
{
    unsigned int i;

    gpio_set_cs_low();
    gpio_dc_data();
    for (i = 0U; i < len; i++) {
        spi_tx_u8(buf[i]);
    }
    gpio_set_cs_high();
}

/** Две команды-два параметра без подъёма CS между первым и вторым байтом. */
static void ssd1306_cmd2(uint8_t op, uint8_t arg)
{
    uint8_t pair[2];

    pair[0] = op;
    pair[1] = arg;
    ssd1306_spi_cmd_burst(pair, 2U);
}

/*===========================================================================*
 * Общий доступ к локальному кадровому буферу RAM MCU                          *
 *===========================================================================*/

uint8_t *ssd1306_spi_fb_ptr(void)
{
    return s_fb;
}

void ssd1306_spi_fb_clear(uint8_t fill_byte)
{
    unsigned int i;

    for (i = 0U; i < SSD1306_SPI_BUFLEN; i++) {
        s_fb[i] = fill_byte;
    }
}

void ssd1306_spi_fb_set_byte(uint8_t page, uint8_t x, uint8_t v)
{
    if ((page >= SSD1306_SPI_PAGES) || (x >= SSD1306_SPI_WIDTH)) {
        return;
    }
    s_fb[(size_t)page * (size_t)SSD1306_SPI_WIDTH + (size_t)x] = v;
}

/*===========================================================================*
 * Вариант OLED_PANEL_SSD1306_096 — SSD1306                                    *
 *===========================================================================*/

#if APP_OLED_PANEL != OLED_PANEL_SH1107_130

/**
 * Полный прямоугольник памяти: горизонтальный режим, колонки 0…127 страницы 0…7.
 * Порядок байт в блоке ниже задаёт последовательность как ОДИН сеанс команд (см. даташит SSD1306).
 */
static void ssd1306_set_window_full(void)
{
    static const uint8_t k_window[] = {
        0x20U,
        0x00U, /* Memory addressing: horizontal mode */
        0x21U,
        0x00U,
        127U, /* Column end */
        0x22U,
        0x00U,
        7U /* Page end */
    };

    ssd1306_spi_cmd_burst(k_window, sizeof(k_window));
}

static bool oled_init_ssd1306(void)
{
    ssd1306_write_cmd_byte(0xAEU);                          /* DISP off */

    ssd1306_cmd2(0xD5U, (uint8_t)APP_OLED_REG_D5);            /* oscillator */
    ssd1306_cmd2(0xD9U, (uint8_t)APP_OLED_REG_D9);            /* precharge */
    ssd1306_cmd2(0xA8U, 0x3FU);                               /* multiplex 64 rows (−1) */

    ssd1306_cmd2(0xDAU, 0x12U);                               /* COM hardware cfg 128x64 OLED */
    ssd1306_cmd2(0xD3U, 0x00U);                               /* COM offset vertical */
    ssd1306_write_cmd_byte(0x40U);                             /* start line zero */

    ssd1306_write_cmd_byte(0xA1U);                            /* SEG remap typical */
    ssd1306_write_cmd_byte(0xC8U);                            /* COM scan remap dir */

    ssd1306_cmd2(0x81U, (uint8_t)APP_OLED_REG_CONTRAST);
    ssd1306_cmd2(0xDBU, (uint8_t)APP_OLED_REG_DB);             /* VCOMH */

    ssd1306_cmd2(0x8DU, 0x14U);                               /* Charge pump SSD1306 (не использовать на SH1107) */

    ssd1306_write_cmd_byte(0xA6U);                            /* normal not inverse */
    ssd1306_write_cmd_byte(0xA4U);                             /* следовать RAM GDDRAM */

    ssd1306_spi_fb_clear(0xFFU);
    ssd1306_set_window_full();
    ssd1306_write_data_block(s_fb, SSD1306_SPI_BUFLEN);
    ssd1306_write_cmd_byte(0xAFU);                            /* DISP ON */
    return true;
}

#else /* OLED_PANEL_SH1107_130 */

/*===========================================================================*
 * Вариант OLED_PANEL_SH1107_130 — страничное обновление 128×64                *
 *===========================================================================*/

/**
 * SH1107: для каждой страницы 8 px по Y посылаем Set Page Address (0xB0|page)
 * и Set Column low/high nibbles через 00h и 10h команды со смещением APP_OLED_SH1107_COL_OFFSET.
 */
static void oled_flush_sh1107(void)
{
    unsigned int page;
    uint8_t col = (uint8_t)(APP_OLED_SH1107_COL_OFFSET & 0x7FU);
    uint8_t col_lo = (uint8_t)(0x00U | (col & 0x0FU));
    uint8_t col_hi = (uint8_t)(0x10U | ((col >> 4) & 0x0FU));

    for (page = 0U; page < SSD1306_SPI_PAGES; page++) {
        uint8_t hdr[3];

        hdr[0] = (uint8_t)(0xB0U | (uint8_t)page);
        hdr[1] = col_lo;
        hdr[2] = col_hi;
        ssd1306_spi_cmd_burst(hdr, 3U);
        ssd1306_write_data_block(&s_fb[(size_t)page * (size_t)SSD1306_SPI_WIDTH], SSD1306_SPI_WIDTH);
    }
}

static bool oled_init_sh1107(void)
{
    ssd1306_write_cmd_byte(0xAEU);

    ssd1306_cmd2(0xD5U, (uint8_t)APP_OLED_REG_D5);
    ssd1306_cmd2(0xA8U, 0x3FU);
    ssd1306_cmd2(0xD3U, 0x00U);
    ssd1306_write_cmd_byte(0x40U);

    /*
     * IREF Selection / booster SH1107: 0xAD 0x8B типичный для плат формата 128×64 по Adafruit-драйверам.
     * Не подменять случайным SSD1306 charge pump 0x8D 0x14 — разный кремний.
     */
    ssd1306_cmd2(0xADU, 0x8BU);

    ssd1306_write_cmd_byte(0xA1U);
    ssd1306_write_cmd_byte(0xC8U);
    ssd1306_cmd2(0xDAU, 0x12U);
    ssd1306_cmd2(0x81U, (uint8_t)APP_OLED_REG_CONTRAST);
    ssd1306_cmd2(0xD9U, (uint8_t)APP_OLED_REG_D9);
    ssd1306_cmd2(0xDBU, (uint8_t)APP_OLED_REG_DB);
    ssd1306_write_cmd_byte(0xA6U);
    ssd1306_write_cmd_byte(0xA4U);

    ssd1306_spi_fb_clear(0xFFU);
    oled_flush_sh1107();
    ssd1306_write_cmd_byte(0xAFU);
    return true;
}

#endif /* OLED_PANEL_* */

/*===========================================================================*
 * Экспортируемые точки входа                                                    *
 *===========================================================================*/

bool ssd1306_spi_display_init(void)
{
    spi_init_hw();
    gpio_res_pulse();
#if APP_OLED_PANEL == OLED_PANEL_SH1107_130
    return oled_init_sh1107();
#else
    return oled_init_ssd1306();
#endif
}

void ssd1306_spi_flush(void)
{
#if APP_OLED_PANEL == OLED_PANEL_SH1107_130
    oled_flush_sh1107();
#else
    ssd1306_set_window_full();
    ssd1306_write_data_block(s_fb, SSD1306_SPI_BUFLEN);
#endif
}
