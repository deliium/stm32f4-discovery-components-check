/**
 * @file tft_spi.c
 * @brief SPI1-драйвер TFT 240x320 (ILI9341-совместимая команда 0x2A/0x2B/0x2C).
 *
 * Распиновка (STM32F4-Discovery):
 *   SCK   -> PA5 (SPI1_SCK, AF5)
 *   MISO  -> PA6 (SPI1_MISO, AF5, опционально)
 *   MOSI  -> PA7 (SPI1_MOSI, AF5)
 *   CS    -> PA4 (GPIO output, active low)
 *   D/C   -> PB0 (GPIO output)
 *   RESET -> PB1 (GPIO output, active low)
 */

#include "tft_spi.h"

#include "app_config.h"
#include "spi_common.h"
#include "timebase.h"

#define RCC_BASE               0x40023800UL
#define RCC_AHB1ENR            (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_AHB1ENR_GPIOBEN    (1UL << 1U)

#define GPIOB_BASE             0x40020400UL
#define GPIOB_MODER            (*(volatile uint32_t *)(GPIOB_BASE + 0x00UL))
#define GPIOB_OSPEEDR          (*(volatile uint32_t *)(GPIOB_BASE + 0x08UL))
#define GPIOB_PUPDR            (*(volatile uint32_t *)(GPIOB_BASE + 0x0CUL))
#define GPIOB_BSRR             (*(volatile uint32_t *)(GPIOB_BASE + 0x18UL))

#define PIN_DC                 0U   /* PB0 */
#define PIN_RESET              1U   /* PB1 */

#define ILI9341_SWRESET        0x01U
#define ILI9341_SLPOUT         0x11U
#define ILI9341_DISPON         0x29U
#define ILI9341_CASET          0x2AU
#define ILI9341_RASET          0x2BU
#define ILI9341_RAMWR          0x2CU
#define ILI9341_MADCTL         0x36U
#define ILI9341_COLMOD         0x3AU

#define FONT_W                 5U
#define FONT_H                 7U
#define FONT_X_ADV             6U
#define FONT_Y_ADV             8U

static void cs_set(bool high)
{
    spi_common_set_tft_cs(high);
}

static void dc_set(bool high)
{
    GPIOB_BSRR = high ? (1UL << PIN_DC) : (1UL << (PIN_DC + 16U));
}

static void reset_set(bool high)
{
    GPIOB_BSRR = high ? (1UL << PIN_RESET) : (1UL << (PIN_RESET + 16U));
}

static bool spi1_write_u8(uint8_t value)
{
    return spi_common_xfer_u8(value, APP_TFT_SPI_TIMEOUT_LOOPS, 0);
}

static bool write_cmd(uint8_t cmd)
{
    dc_set(false);
    return spi1_write_u8(cmd);
}

static bool write_data_u8(uint8_t data)
{
    dc_set(true);
    return spi1_write_u8(data);
}

static bool write_data_u16(uint16_t data)
{
    return write_data_u8((uint8_t)(data >> 8U)) && write_data_u8((uint8_t)(data & 0xFFU));
}

static void gpio_and_spi_init(void)
{
    spi_common_init_bus_pins();
    spi_common_init_tft_cs_pin();
    spi_common_enable_spi1_master_mode0();
    spi_common_set_baud_bits(0x0U); /* div2 */

    /* PB0 (D/C) и PB1 (RESET) -> GPIO output. */
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    GPIOB_MODER &= ~((3UL << (2U * PIN_DC)) | (3UL << (2U * PIN_RESET)));
    GPIOB_MODER |= (1UL << (2U * PIN_DC)) | (1UL << (2U * PIN_RESET));
    GPIOB_OSPEEDR |= (3UL << (2U * PIN_DC)) | (3UL << (2U * PIN_RESET));
    GPIOB_PUPDR &= ~((3UL << (2U * PIN_DC)) | (3UL << (2U * PIN_RESET)));

    cs_set(true);
    dc_set(true);
    reset_set(true);

}

static bool set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    return write_cmd(ILI9341_CASET) && write_data_u16(x0) && write_data_u16(x1)
        && write_cmd(ILI9341_RASET) && write_data_u16(y0) && write_data_u16(y1)
        && write_cmd(ILI9341_RAMWR);
}

static bool write_color_u16(uint16_t color)
{
    return spi1_write_u8((uint8_t)(color >> 8U)) && spi1_write_u8((uint8_t)(color & 0xFFU));
}

static const uint8_t *font5x7_for(char c)
{
    static const uint8_t glyph_space[FONT_W] = {0x00, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t glyph_dot[FONT_W] = {0x00, 0x60, 0x60, 0x00, 0x00};
    static const uint8_t glyph_dash[FONT_W] = {0x08, 0x08, 0x08, 0x08, 0x08};
    static const uint8_t glyph_slash[FONT_W] = {0x20, 0x10, 0x08, 0x04, 0x02};
    static const uint8_t glyph_lt[FONT_W] = {0x00, 0x08, 0x14, 0x22, 0x00};
    static const uint8_t glyph_gt[FONT_W] = {0x00, 0x22, 0x14, 0x08, 0x00};
    static const uint8_t glyph_colon[FONT_W] = {0x00, 0x36, 0x36, 0x00, 0x00};
    static const uint8_t glyph_underscore[FONT_W] = {0x40, 0x40, 0x40, 0x40, 0x40};
    static const uint8_t glyph_question[FONT_W] = {0x02, 0x01, 0x59, 0x09, 0x06};

    static const uint8_t digits[10][FONT_W] = {
        {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
        {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
        {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
        {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
        {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}
    };
    static const uint8_t letters[26][FONT_W] = {
        {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36},
        {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
        {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
        {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
        {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01},
        {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
        {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F},
        {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06},
        {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
        {0x26, 0x49, 0x49, 0x49, 0x32}, {0x01, 0x01, 0x7F, 0x01, 0x01},
        {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F},
        {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
        {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}
    };

    if (c >= '0' && c <= '9') {
        return digits[(unsigned int)(c - '0')];
    }
    if (c >= 'A' && c <= 'Z') {
        return letters[(unsigned int)(c - 'A')];
    }
    if (c >= 'a' && c <= 'z') {
        return letters[(unsigned int)(c - 'a')];
    }

    switch (c) {
    case ' ':
        return glyph_space;
    case '.':
        return glyph_dot;
    case '-':
        return glyph_dash;
    case '/':
        return glyph_slash;
    case '<':
        return glyph_lt;
    case '>':
        return glyph_gt;
    case ':':
        return glyph_colon;
    case '_':
        return glyph_underscore;
    default:
        return glyph_question;
    }
}

static void draw_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg)
{
    uint32_t row;
    uint32_t col;
    const uint8_t *glyph;

    if (x >= TFT_WIDTH || y >= TFT_HEIGHT) {
        return;
    }
    if ((x + FONT_W) > TFT_WIDTH || (y + FONT_H) > TFT_HEIGHT) {
        return;
    }

    glyph = font5x7_for(c);

    cs_set(false);
    if (!set_addr_window(x, y, (uint16_t)(x + FONT_W - 1U), (uint16_t)(y + FONT_H - 1U))) {
        cs_set(true);
        return;
    }
    dc_set(true);
    for (row = 0U; row < FONT_H; row++) {
        for (col = 0U; col < FONT_W; col++) {
            uint16_t color = ((glyph[col] & (1U << row)) != 0U) ? fg : bg;
            if (!write_color_u16(color)) {
                cs_set(true);
                return;
            }
        }
    }
    cs_set(true);
}

const char *tft_spi_banner_line(void)
{
    return "TFT SPI 240x320 (PA5/PA6/PA7 SPI1, PA4 CS, PB0 D/C, PB1 RESET)";
}

bool tft_spi_init(void)
{
    gpio_and_spi_init();

    reset_set(false);
    timebase_delay_ms(20U);
    reset_set(true);
    timebase_delay_ms(120U);

    cs_set(false);

    if (!write_cmd(ILI9341_SWRESET)) {
        cs_set(true);
        return false;
    }
    timebase_delay_ms(150U);

    if (!write_cmd(ILI9341_SLPOUT)) {
        cs_set(true);
        return false;
    }
    timebase_delay_ms(120U);

    if (!write_cmd(ILI9341_COLMOD) || !write_data_u8(0x55U)) { /* RGB565 */
        cs_set(true);
        return false;
    }

    if (!write_cmd(ILI9341_MADCTL) || !write_data_u8(0x48U)) {
        cs_set(true);
        return false;
    }

    if (!write_cmd(ILI9341_DISPON)) {
        cs_set(true);
        return false;
    }
    timebase_delay_ms(20U);

    cs_set(true);
    return true;
}

void tft_spi_fill_screen(uint16_t rgb565)
{
    uint32_t pixels = (uint32_t)TFT_WIDTH * (uint32_t)TFT_HEIGHT;

    cs_set(false);
    if (!set_addr_window(0U, 0U, (uint16_t)(TFT_WIDTH - 1U), (uint16_t)(TFT_HEIGHT - 1U))) {
        cs_set(true);
        return;
    }

    dc_set(true);
    while (pixels-- > 0U) {
        if (!write_color_u16(rgb565)) {
            break;
        }
    }

    cs_set(true);
}

void tft_spi_draw_text(uint16_t x, uint16_t y, const char *text, uint16_t fg, uint16_t bg)
{
    uint16_t cx = x;

    while ((text != 0) && (*text != '\0')) {
        draw_char(cx, y, *text, fg, bg);
        cx = (uint16_t)(cx + FONT_X_ADV);
        if ((cx + FONT_W) > TFT_WIDTH) {
            break;
        }
        text++;
    }
}
