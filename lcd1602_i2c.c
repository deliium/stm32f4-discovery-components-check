/**
 * @file lcd1602_i2c.c
 * @brief Реализация I2C1 master на PB6/PB7 и протокола HD44780 в режиме 4 бита через PCF8574.
 */

#include "lcd1602_i2c.h"

#include <stdint.h>

/* RCC */
#define RCC_BASE                    0x40023800UL
#define RCC_AHB1ENR                 (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR                 (*(volatile uint32_t *)(RCC_BASE + 0x40))
#define RCC_AHB1ENR_GPIOBEN         (1UL << 1)
#define RCC_APB1ENR_I2C1EN          (1UL << 21)

/* GPIOB */
#define GPIOB_BASE                  0x40020400UL
#define GPIOB_MODER                 (*(volatile uint32_t *)(GPIOB_BASE + 0x00))
#define GPIOB_OTYPER                (*(volatile uint32_t *)(GPIOB_BASE + 0x04))
#define GPIOB_OSPEEDR               (*(volatile uint32_t *)(GPIOB_BASE + 0x08))
#define GPIOB_PUPDR                 (*(volatile uint32_t *)(GPIOB_BASE + 0x0C))
#define GPIOB_AFRL                  (*(volatile uint32_t *)(GPIOB_BASE + 0x20))

/* I2C1 */
#define I2C1_BASE                   0x40005400UL
#define I2C1_CR1                    (*(volatile uint32_t *)(I2C1_BASE + 0x00))
#define I2C1_CR2                    (*(volatile uint32_t *)(I2C1_BASE + 0x04))
#define I2C1_SR1                    (*(volatile uint32_t *)(I2C1_BASE + 0x14))
#define I2C1_SR2                    (*(volatile uint32_t *)(I2C1_BASE + 0x18))
#define I2C1_DR                     (*(volatile uint32_t *)(I2C1_BASE + 0x10))
#define I2C1_CCR                    (*(volatile uint32_t *)(I2C1_BASE + 0x1C))
#define I2C1_TRISE                  (*(volatile uint32_t *)(I2C1_BASE + 0x20))

#define I2C_CR1_PE                  (1UL << 0)
#define I2C_CR1_START               (1UL << 8)
#define I2C_CR1_STOP                (1UL << 9)
#define I2C_CR1_SWRST               (1UL << 15)
#define I2C_SR1_SB                  (1UL << 0)
#define I2C_SR1_ADDR                (1UL << 1)
#define I2C_SR1_TXE                 (1UL << 7)
#define I2C_SR1_BTF                 (1UL << 2)
#define I2C_SR1_RXNE                (1UL << 6)
#define I2C_SR1_AF                  (1UL << 10)
#define I2C_SR2_BUSY                (1UL << 1)
#define I2C_CR1_ACK                 (1UL << 10)

typedef struct {
    uint8_t rs_mask;
    uint8_t rw_mask;
    uint8_t en_mask;
    uint8_t bl_mask;
    uint8_t data_shift; /* 4 => D4..D7 on P4..P7, 0 => D4..D7 on P0..P3 */
} lcd_map_t;

static const lcd_map_t s_lcd_maps[] = {
    { (1U << 0), (1U << 1), (1U << 2), (1U << 3), 4U },
    { (1U << 7), (1U << 6), (1U << 5), (1U << 4), 0U },
    { (1U << 6), (1U << 5), (1U << 4), (1U << 7), 0U },
    { (1U << 4), (1U << 5), (1U << 6), (1U << 7), 0U },
    { (1U << 0), (1U << 1), (1U << 4), (1U << 3), 4U },
    { (1U << 2), (1U << 1), (1U << 0), (1U << 3), 4U },
};

static const uint8_t s_lcd_addrs[] = { 0x27U, 0x3FU };
static uint8_t s_lcd_addr;
static const lcd_map_t *s_lcd_map;
static uint32_t s_lcd_map_idx;

static void (*s_delay_cb)(uint32_t);
static void (*s_log_cb)(char);

static void default_delay_ms(uint32_t ms)
{
    volatile uint32_t outer;
    volatile uint32_t inner;
    for (outer = 0U; outer < ms; outer++) {
        for (inner = 0U; inner < 4000U; inner++) {
        }
    }
}

static void delay_ms_local(uint32_t ms)
{
    if (s_delay_cb != 0) {
        s_delay_cb(ms);
        return;
    }
    default_delay_ms(ms);
}

static void log_putc(char c)
{
    if (s_log_cb != 0) {
        s_log_cb(c);
    }
}

static void log_puts(const char *s)
{
    while (*s != '\0') {
        log_putc(*s++);
    }
}

static void log_hex8(uint8_t val)
{
    static const char hex[] = "0123456789ABCDEF";
    log_putc(hex[(val >> 4) & 0x0FU]);
    log_putc(hex[val & 0x0FU]);
}

static void log_u32(uint32_t val)
{
    char buf[11];
    int idx = 10;
    buf[idx] = '\0';

    if (val == 0U) {
        log_putc('0');
        return;
    }

    while ((val != 0U) && (idx > 0)) {
        idx--;
        buf[idx] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    log_puts(&buf[idx]);
}

static int i2c1_wait_sr1(uint32_t mask)
{
    uint32_t timeout = 50000U;
    while ((I2C1_SR1 & mask) == 0U) {
        if ((I2C1_SR1 & I2C_SR1_AF) != 0U) {
            I2C1_SR1 &= ~I2C_SR1_AF;
            return 0;
        }
        if (timeout-- == 0U) {
            return 0;
        }
    }
    return 1;
}

static int i2c1_start_write(uint8_t addr7)
{
    uint32_t timeout = 50000U;
    while (((I2C1_SR2 & I2C_SR2_BUSY) != 0U) && (timeout > 0U)) {
        timeout--;
    }
    if (timeout == 0U) {
        return 0;
    }

    I2C1_CR1 |= I2C_CR1_START;
    if (!i2c1_wait_sr1(I2C_SR1_SB)) {
        return 0;
    }
    I2C1_DR = (uint32_t)((addr7 << 1) | 0U);
    if (!i2c1_wait_sr1(I2C_SR1_ADDR)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    (void)I2C1_SR1;
    (void)I2C1_SR2;
    return 1;
}

static int i2c1_write_byte(uint8_t addr7, uint8_t data)
{
    if (!i2c1_start_write(addr7)) {
        return 0;
    }
    if (!i2c1_wait_sr1(I2C_SR1_TXE)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_DR = data;
    if (!i2c1_wait_sr1(I2C_SR1_BTF)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_CR1 |= I2C_CR1_STOP;
    return 1;
}

static int i2c1_probe_addr(uint8_t addr7)
{
    if (!i2c1_start_write(addr7)) {
        return 0;
    }
    I2C1_CR1 |= I2C_CR1_STOP;
    return 1;
}

static int i2c1_write_reg_u8(uint8_t addr7, uint8_t reg, uint8_t val)
{
    if (!i2c1_start_write(addr7)) {
        return 0;
    }
    if (!i2c1_wait_sr1(I2C_SR1_TXE)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_DR = reg;
    if (!i2c1_wait_sr1(I2C_SR1_TXE)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_DR = val;
    if (!i2c1_wait_sr1(I2C_SR1_BTF)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_CR1 |= I2C_CR1_STOP;
    return 1;
}

/*
 * Read one register byte: (S, addr+W, reg) Sr (addr+R) data (NACK, P).
 * For N=1 master receive, ADDR must be cleared (read SR1/SR2) before
 * programming NACK + STOP; otherwise RXNE never comes (MPU-6050 WHO_AM_I etc.).
 */
static int i2c1_read_byte_reg(uint8_t addr7, uint8_t reg, uint8_t *out)
{
    I2C1_CR1 |= I2C_CR1_ACK;

    if (!i2c1_start_write(addr7)) {
        return 0;
    }
    if (!i2c1_wait_sr1(I2C_SR1_TXE)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_DR = reg;
    if (!i2c1_wait_sr1(I2C_SR1_BTF)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }

    I2C1_CR1 |= I2C_CR1_START;
    if (!i2c1_wait_sr1(I2C_SR1_SB)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }
    I2C1_DR = (uint32_t)((addr7 << 1U) | 1U);
    if (!i2c1_wait_sr1(I2C_SR1_ADDR)) {
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }

    (void)I2C1_SR1;
    (void)I2C1_SR2;

    I2C1_CR1 &= ~I2C_CR1_ACK;
    I2C1_CR1 |= I2C_CR1_STOP;

    if (!i2c1_wait_sr1(I2C_SR1_RXNE)) {
        I2C1_CR1 |= I2C_CR1_ACK;
        return 0;
    }

    *out = (uint8_t)(I2C1_DR & 0xFFU);
    I2C1_CR1 |= I2C_CR1_ACK;
    return 1;
}

static uint8_t lcd_pack_nibble(uint8_t nibble, uint8_t rs)
{
    uint8_t data_nibble = (s_lcd_map->data_shift == 4U) ?
        (uint8_t)(nibble & 0xF0U) : (uint8_t)((nibble >> 4) & 0x0FU);
    return (uint8_t)(data_nibble | s_lcd_map->bl_mask | (rs ? s_lcd_map->rs_mask : 0U));
}

static int lcd_write4(uint8_t nibble, uint8_t rs)
{
    uint8_t out = lcd_pack_nibble(nibble, rs);
    if (!i2c1_write_byte(s_lcd_addr, out)) {
        return 0;
    }
    if (!i2c1_write_byte(s_lcd_addr, (uint8_t)(out | s_lcd_map->en_mask))) {
        return 0;
    }
    if (!i2c1_write_byte(s_lcd_addr, (uint8_t)(out & (uint8_t)~s_lcd_map->en_mask))) {
        return 0;
    }
    return 1;
}

static int lcd_write8(uint8_t value, uint8_t rs)
{
    if (!lcd_write4(value & 0xF0U, rs)) {
        return 0;
    }
    if (!lcd_write4((uint8_t)((value << 4) & 0xF0U), rs)) {
        return 0;
    }
    delay_ms_local(2U);
    return 1;
}

static int lcd_cmd(uint8_t cmd)
{
    return lcd_write8(cmd, 0U);
}

static int lcd_data(uint8_t data)
{
    return lcd_write8(data, 1U);
}

static int lcd_init_try(uint8_t addr, const lcd_map_t *map)
{
    s_lcd_addr = addr;
    s_lcd_map = map;

    if (!i2c1_write_byte(s_lcd_addr, s_lcd_map->bl_mask)) {
        return 0;
    }

    delay_ms_local(50U);
    if (!lcd_write4(0x30U, 0U)) { return 0; }
    delay_ms_local(5U);
    if (!lcd_write4(0x30U, 0U)) { return 0; }
    delay_ms_local(5U);
    if (!lcd_write4(0x30U, 0U)) { return 0; }
    delay_ms_local(2U);
    if (!lcd_write4(0x20U, 0U)) { return 0; }
    delay_ms_local(2U);

    if (!lcd_cmd(0x28U)) { return 0; }
    if (!lcd_cmd(0x0CU)) { return 0; }
    if (!lcd_cmd(0x01U)) { return 0; }
    delay_ms_local(2U);
    if (!lcd_cmd(0x06U)) { return 0; }
    if (!lcd_cmd(0x80U)) { return 0; }
    return 1;
}

void lcd1602_i2c_set_delay_cb(void (*delay_cb)(uint32_t))
{
    s_delay_cb = delay_cb;
}

void lcd1602_i2c_set_log_cb(void (*log_cb)(char))
{
    s_log_cb = log_cb;
}

void lcd1602_i2c_bus_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC_APB1ENR |= RCC_APB1ENR_I2C1EN;

    GPIOB_MODER &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB_MODER |= (2UL << (6U * 2U)) | (2UL << (7U * 2U));
    GPIOB_OTYPER |= (1UL << 6) | (1UL << 7);
    GPIOB_OSPEEDR |= (3UL << (6U * 2U)) | (3UL << (7U * 2U));
    GPIOB_PUPDR &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB_PUPDR |= (1UL << (6U * 2U)) | (1UL << (7U * 2U));
    GPIOB_AFRL &= ~((0xFUL << (6U * 4U)) | (0xFUL << (7U * 4U)));
    GPIOB_AFRL |= (4UL << (6U * 4U)) | (4UL << (7U * 4U));

    I2C1_CR1 = I2C_CR1_SWRST;
    I2C1_CR1 = 0U;
    I2C1_CR2 = 16U;
    I2C1_CCR = 80U;
    I2C1_TRISE = 17U;
    I2C1_CR1 = I2C_CR1_PE | I2C_CR1_ACK;
}

void lcd1602_i2c_scan_bus(void)
{
    uint8_t addr;
    uint32_t found = 0U;

    log_puts("I2C scan: ");
    for (addr = 0x03U; addr <= 0x77U; addr++) {
        if (i2c1_probe_addr(addr)) {
            log_puts("0x");
            log_hex8(addr);
            log_putc(' ');
            found++;
        }
    }
    if (found == 0U) {
        log_puts("no devices");
    }
    log_puts("\r\n");
}

int lcd1602_i2c_autodetect_init(void)
{
    uint32_t ai;
    uint32_t mi;
    uint32_t candidates = 0U;

    log_puts("LCD candidates: ");
    for (ai = 0U; ai < (sizeof(s_lcd_addrs) / sizeof(s_lcd_addrs[0])); ai++) {
        if (i2c1_probe_addr(s_lcd_addrs[ai])) {
            log_puts("0x");
            log_hex8(s_lcd_addrs[ai]);
            log_putc(' ');
            candidates++;
        }
    }
    if (candidates == 0U) {
        log_puts("none");
    }
    log_puts("\r\n");

    for (ai = 0U; ai < (sizeof(s_lcd_addrs) / sizeof(s_lcd_addrs[0])); ai++) {
        for (mi = 0U; mi < (sizeof(s_lcd_maps) / sizeof(s_lcd_maps[0])); mi++) {
            s_lcd_map_idx = mi;
            if (lcd_init_try(s_lcd_addrs[ai], &s_lcd_maps[mi])) {
                log_puts("LCD detected at 0x");
                log_hex8(s_lcd_addr);
                log_puts(", map=");
                log_u32(s_lcd_map_idx);
                log_puts("\r\n");
                return 1;
            }
        }
    }

    log_puts("LCD not detected on I2C\r\n");
    return 0;
}

int lcd1602_i2c_set_cursor(uint8_t col, uint8_t row)
{
    static const uint8_t row_offsets[2] = { 0x00U, 0x40U };
    if (row > 1U || col > 15U) {
        return 0;
    }
    return lcd_cmd((uint8_t)(0x80U | (row_offsets[row] + col)));
}

int lcd1602_i2c_print(const char *s)
{
    while (*s != '\0') {
        if (!lcd_data((uint8_t)*s++)) {
            return 0;
        }
    }
    return 1;
}

int lcd1602_i2c_print_window(const char *src, uint32_t start, uint32_t width, uint32_t src_len)
{
    uint32_t i;
    if ((src == 0) || (src_len == 0U)) {
        return 0;
    }

    for (i = 0U; i < width; i++) {
        uint32_t pos = (start + i) % src_len;
        if (!lcd_data((uint8_t)src[pos])) {
            return 0;
        }
    }
    return 1;
}

uint8_t lcd1602_i2c_get_addr(void)
{
    return s_lcd_addr;
}

uint32_t lcd1602_i2c_get_map_index(void)
{
    return s_lcd_map_idx;
}

int lcd1602_i2c_bus_write_reg(uint8_t addr7, uint8_t reg, uint8_t val)
{
    return (int)i2c1_write_reg_u8(addr7, reg, val);
}

int lcd1602_i2c_bus_read_reg(uint8_t addr7, uint8_t reg, uint8_t *out)
{
    if (out == 0) {
        return 0;
    }
    return (int)i2c1_read_byte_reg(addr7, reg, out);
}
