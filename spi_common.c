#include "spi_common.h"

#define RCC_BASE               0x40023800UL
#define RCC_AHB1ENR            (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB2ENR            (*(volatile uint32_t *)(RCC_BASE + 0x44UL))
#define RCC_AHB1ENR_GPIOAEN    (1UL << 0U)
#define RCC_AHB1ENR_GPIOBEN    (1UL << 1U)
#define RCC_APB2ENR_SPI1EN     (1UL << 12U)

#define GPIOA_BASE             0x40020000UL
#define GPIOB_BASE             0x40020400UL
#define GPIOA_MODER            (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_OSPEEDR          (*(volatile uint32_t *)(GPIOA_BASE + 0x08UL))
#define GPIOA_PUPDR            (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIOA_AFRL             (*(volatile uint32_t *)(GPIOA_BASE + 0x20UL))
#define GPIOA_BSRR             (*(volatile uint32_t *)(GPIOA_BASE + 0x18UL))
#define GPIOB_MODER            (*(volatile uint32_t *)(GPIOB_BASE + 0x00UL))
#define GPIOB_OSPEEDR          (*(volatile uint32_t *)(GPIOB_BASE + 0x08UL))
#define GPIOB_PUPDR            (*(volatile uint32_t *)(GPIOB_BASE + 0x0CUL))
#define GPIOB_BSRR             (*(volatile uint32_t *)(GPIOB_BASE + 0x18UL))

#define SPI1_BASE              0x40013000UL
#define SPI1_CR1               (*(volatile uint32_t *)(SPI1_BASE + 0x00UL))
#define SPI1_SR                (*(volatile uint32_t *)(SPI1_BASE + 0x08UL))
#define SPI1_DR8               (*(volatile uint8_t  *)(SPI1_BASE + 0x0CUL))

#define SPI_CR1_CPHA           (1UL << 0U)
#define SPI_CR1_CPOL           (1UL << 1U)
#define SPI_CR1_MSTR           (1UL << 2U)
#define SPI_CR1_BR_SHIFT       3U
#define SPI_CR1_BR_MASK        (7UL << SPI_CR1_BR_SHIFT)
#define SPI_CR1_SPE            (1UL << 6U)
#define SPI_CR1_SSI            (1UL << 8U)
#define SPI_CR1_SSM            (1UL << 9U)

#define SPI_SR_RXNE            (1UL << 0U)
#define SPI_SR_TXE             (1UL << 1U)
#define SPI_SR_BSY             (1UL << 7U)

#define PIN_TFT_CS             4U   /* PA4 */
#define PIN_SCK                5U   /* PA5 */
#define PIN_MISO               6U   /* PA6 */
#define PIN_MOSI               7U   /* PA7 */
#define PIN_SD_CS              10U  /* PB10 */

static bool spi1_wait_txe(uint32_t timeout)
{
    while ((SPI1_SR & SPI_SR_TXE) == 0U) {
        if (timeout-- == 0U) {
            return false;
        }
    }
    return true;
}

static bool spi1_wait_not_busy(uint32_t timeout)
{
    while ((SPI1_SR & SPI_SR_BSY) != 0U) {
        if (timeout-- == 0U) {
            return false;
        }
    }
    return true;
}

static void spi1_drain_rx(void)
{
    while ((SPI1_SR & SPI_SR_RXNE) != 0U) {
        (void)SPI1_DR8;
    }
}

void spi_common_init_bus_pins(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
    RCC_APB2ENR |= RCC_APB2ENR_SPI1EN;

    GPIOA_MODER &= ~((3UL << (2U * PIN_SCK)) | (3UL << (2U * PIN_MISO)) | (3UL << (2U * PIN_MOSI)));
    GPIOA_MODER |= (2UL << (2U * PIN_SCK)) | (2UL << (2U * PIN_MISO)) | (2UL << (2U * PIN_MOSI));

    GPIOA_OSPEEDR |= (3UL << (2U * PIN_SCK)) | (3UL << (2U * PIN_MISO)) | (3UL << (2U * PIN_MOSI));
    GPIOA_PUPDR &= ~((3UL << (2U * PIN_SCK)) | (3UL << (2U * PIN_MISO)) | (3UL << (2U * PIN_MOSI)));

    GPIOA_AFRL &= ~((0xFUL << (4U * PIN_SCK)) | (0xFUL << (4U * PIN_MISO)) | (0xFUL << (4U * PIN_MOSI)));
    GPIOA_AFRL |= (5UL << (4U * PIN_SCK)) | (5UL << (4U * PIN_MISO)) | (5UL << (4U * PIN_MOSI));
}

void spi_common_enable_spi1_master_mode0(void)
{
    SPI1_CR1 = 0U;
    SPI1_CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1_CR1 &= ~(SPI_CR1_CPOL | SPI_CR1_CPHA);
    SPI1_CR1 |= SPI_CR1_SPE;
    spi1_drain_rx();
}

void spi_common_set_baud_bits(uint32_t br_bits)
{
    uint32_t cr1 = SPI1_CR1;
    bool enabled = ((cr1 & SPI_CR1_SPE) != 0U);

    if (enabled) {
        SPI1_CR1 &= ~SPI_CR1_SPE;
    }
    cr1 = SPI1_CR1;
    cr1 &= ~SPI_CR1_BR_MASK;
    cr1 |= ((br_bits & 0x7U) << SPI_CR1_BR_SHIFT);
    SPI1_CR1 = cr1;
    if (enabled) {
        SPI1_CR1 |= SPI_CR1_SPE;
    }
}

void spi_common_init_tft_cs_pin(void)
{
    GPIOA_MODER &= ~(3UL << (2U * PIN_TFT_CS));
    GPIOA_MODER |= (1UL << (2U * PIN_TFT_CS));
    GPIOA_OSPEEDR |= (3UL << (2U * PIN_TFT_CS));
    GPIOA_PUPDR &= ~(3UL << (2U * PIN_TFT_CS));
    spi_common_set_tft_cs(true);
}

void spi_common_init_sd_cs_pin(void)
{
    GPIOB_MODER &= ~(3UL << (2U * PIN_SD_CS));
    GPIOB_MODER |= (1UL << (2U * PIN_SD_CS));
    GPIOB_OSPEEDR |= (3UL << (2U * PIN_SD_CS));
    GPIOB_PUPDR &= ~(3UL << (2U * PIN_SD_CS));
    spi_common_set_sd_cs(true);
}

void spi_common_set_tft_cs(bool high)
{
    GPIOA_BSRR = high ? (1UL << PIN_TFT_CS) : (1UL << (PIN_TFT_CS + 16U));
}

void spi_common_set_sd_cs(bool high)
{
    GPIOB_BSRR = high ? (1UL << PIN_SD_CS) : (1UL << (PIN_SD_CS + 16U));
}

bool spi_common_xfer_u8(uint8_t tx, uint32_t timeout_loops, uint8_t *rx)
{
    if (!spi1_wait_txe(timeout_loops)) {
        return false;
    }
    SPI1_DR8 = tx;
    if (!spi1_wait_not_busy(timeout_loops)) {
        return false;
    }
    while ((SPI1_SR & SPI_SR_RXNE) == 0U) {}
    if (rx != 0) {
        *rx = SPI1_DR8;
    } else {
        (void)SPI1_DR8;
    }
    return true;
}
