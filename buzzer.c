#include "buzzer.h"

#include "timebase.h"

#define RCC_BASE               0x40023800UL
#define RCC_CR                 (*(volatile uint32_t *)(RCC_BASE + 0x00UL))
#define RCC_AHB1ENR            (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB1ENR            (*(volatile uint32_t *)(RCC_BASE + 0x40UL))
#define RCC_PLLI2SCFGR         (*(volatile uint32_t *)(RCC_BASE + 0x84UL))

#define RCC_AHB1ENR_GPIOAEN    (1UL << 0U)
#define RCC_AHB1ENR_GPIOBEN    (1UL << 1U)
#define RCC_AHB1ENR_GPIOCEN    (1UL << 2U)
#define RCC_AHB1ENR_GPIODEN    (1UL << 3U)
#define RCC_AHB1ENR_DMA1EN     (1UL << 21U)
#define RCC_APB1ENR_SPI3EN     (1UL << 15U)
#define RCC_APB1ENR_I2C1EN     (1UL << 21U)

#define RCC_CR_PLLI2SON        (1UL << 26U)
#define RCC_CR_PLLI2SRDY       (1UL << 27U)

#define GPIOA_BASE             0x40020000UL
#define GPIOB_BASE             0x40020400UL
#define GPIOC_BASE             0x40020800UL
#define GPIOD_BASE             0x40020C00UL

#define GPIO_MODER_OFF         0x00UL
#define GPIO_OTYPER_OFF        0x04UL
#define GPIO_OSPEEDR_OFF       0x08UL
#define GPIO_PUPDR_OFF         0x0CUL
#define GPIO_AFRL_OFF          0x20UL
#define GPIO_AFRH_OFF          0x24UL
#define GPIO_ODR_OFF           0x14UL

#define SPI3_BASE              0x40003C00UL
#define SPI3_I2SCFGR           (*(volatile uint32_t *)(SPI3_BASE + 0x1CUL))
#define SPI3_I2SPR             (*(volatile uint32_t *)(SPI3_BASE + 0x20UL))
#define SPI3_SR                (*(volatile uint32_t *)(SPI3_BASE + 0x08UL))
#define SPI3_DR16              (*(volatile uint16_t *)(SPI3_BASE + 0x0CUL))
#define SPI3_CR2               (*(volatile uint32_t *)(SPI3_BASE + 0x04UL))

#define SPI_SR_TXE             (1UL << 1U)
#define SPI_CR2_TXDMAEN        (1UL << 1U)

#define DMA1_BASE              0x40026000UL
#define DMA1_HISR              (*(volatile uint32_t *)(DMA1_BASE + 0x04UL))
#define DMA1_HIFCR             (*(volatile uint32_t *)(DMA1_BASE + 0x0CUL))
#define DMA1_S5CR              (*(volatile uint32_t *)(DMA1_BASE + 0x88UL))
#define DMA1_S5NDTR            (*(volatile uint32_t *)(DMA1_BASE + 0x8CUL))
#define DMA1_S5PAR             (*(volatile uint32_t *)(DMA1_BASE + 0x90UL))
#define DMA1_S5M0AR            (*(volatile uint32_t *)(DMA1_BASE + 0x94UL))
#define DMA1_S5FCR             (*(volatile uint32_t *)(DMA1_BASE + 0x9CUL))

#define DMA_SxCR_EN            (1UL << 0U)
#define DMA_SxCR_HTIE          (1UL << 3U)
#define DMA_SxCR_TCIE          (1UL << 4U)
#define DMA_SxCR_DIR_M2P       (1UL << 6U)
#define DMA_SxCR_CIRC          (1UL << 8U)
#define DMA_SxCR_MINC          (1UL << 10U)
#define DMA_SxCR_PSIZE_16      (1UL << 11U)
#define DMA_SxCR_MSIZE_16      (1UL << 13U)
#define DMA_HISR_HTIF5         (1UL << 10U)
#define DMA_HISR_TCIF5         (1UL << 11U)
#define DMA_HIFCR_CHTIF5       (1UL << 10U)
#define DMA_HIFCR_CTCIF5       (1UL << 11U)
#define DMA_HIFCR_CLEAR_S5_ALL ((1UL << 6U) | (1UL << 8U) | (1UL << 9U) | (1UL << 10U) | (1UL << 11U))

#define NVIC_ISER0             (*(volatile uint32_t *)0xE000E100UL)
#define NVIC_DMA1_STREAM5_BIT  (1UL << 16U)

#define I2C1_BASE              0x40005400UL
#define I2C1_CR1               (*(volatile uint32_t *)(I2C1_BASE + 0x00UL))
#define I2C1_CR2               (*(volatile uint32_t *)(I2C1_BASE + 0x04UL))
#define I2C1_OAR1              (*(volatile uint32_t *)(I2C1_BASE + 0x08UL))
#define I2C1_DR                (*(volatile uint32_t *)(I2C1_BASE + 0x10UL))
#define I2C1_SR1               (*(volatile uint32_t *)(I2C1_BASE + 0x14UL))
#define I2C1_SR2               (*(volatile uint32_t *)(I2C1_BASE + 0x18UL))
#define I2C1_CCR               (*(volatile uint32_t *)(I2C1_BASE + 0x1CUL))
#define I2C1_TRISE             (*(volatile uint32_t *)(I2C1_BASE + 0x20UL))

#define I2C_CR1_PE             (1UL << 0U)
#define I2C_CR1_START          (1UL << 8U)
#define I2C_CR1_STOP           (1UL << 9U)
#define I2C_CR1_ACK            (1UL << 10U)

#define I2C_SR1_SB             (1UL << 0U)
#define I2C_SR1_ADDR           (1UL << 1U)
#define I2C_SR1_BTF            (1UL << 2U)
#define I2C_SR1_RXNE           (1UL << 6U)
#define I2C_SR1_TXE            (1UL << 7U)

#define I2C_SR2_BUSY           (1UL << 1U)

#define CS43_I2C_ADDR7         0x4AU
#define CS43_ADDR_W            ((CS43_I2C_ADDR7 << 1U) | 0U)
#define CS43_ADDR_R            ((CS43_I2C_ADDR7 << 1U) | 1U)

#define AUDIO_FS_HZ            48000U
#define AUDIO_AMPLITUDE        100
#define AUDIO_DMA_FRAMES       1024U

static uint32_t s_phase;
static volatile uint32_t s_phase_step;
static int16_t s_dma_buf[AUDIO_DMA_FRAMES * 2U];

static int16_t next_sample(void)
{
    int16_t out = ((s_phase & 0x800000U) != 0U) ? (int16_t)AUDIO_AMPLITUDE : (int16_t)(-AUDIO_AMPLITUDE);
    s_phase += s_phase_step;
    return out;
}

static void fill_frames(uint32_t frame_offset, uint32_t frame_count)
{
    uint32_t i;
    uint32_t pos = frame_offset * 2U;

    for (i = 0U; i < frame_count; i++) {
        int16_t s = (s_phase_step == 0U) ? 0 : next_sample();
        s_dma_buf[pos++] = s;
        s_dma_buf[pos++] = s;
    }
}

static void gpio_set_output(uint32_t gpio_base, uint8_t pin)
{
    volatile uint32_t *moder = (volatile uint32_t *)(gpio_base + GPIO_MODER_OFF);
    volatile uint32_t *otyper = (volatile uint32_t *)(gpio_base + GPIO_OTYPER_OFF);
    volatile uint32_t *ospeedr = (volatile uint32_t *)(gpio_base + GPIO_OSPEEDR_OFF);
    volatile uint32_t *pupdr = (volatile uint32_t *)(gpio_base + GPIO_PUPDR_OFF);

    *moder &= ~(3UL << (2U * pin));
    *moder |= (1UL << (2U * pin));
    *otyper &= ~(1UL << pin);
    *ospeedr |= (2UL << (2U * pin));
    *pupdr &= ~(3UL << (2U * pin));
}

static void gpio_set_af(uint32_t gpio_base, uint8_t pin, uint8_t af, uint8_t open_drain)
{
    volatile uint32_t *moder = (volatile uint32_t *)(gpio_base + GPIO_MODER_OFF);
    volatile uint32_t *otyper = (volatile uint32_t *)(gpio_base + GPIO_OTYPER_OFF);
    volatile uint32_t *ospeedr = (volatile uint32_t *)(gpio_base + GPIO_OSPEEDR_OFF);
    volatile uint32_t *pupdr = (volatile uint32_t *)(gpio_base + GPIO_PUPDR_OFF);
    volatile uint32_t *afr = (volatile uint32_t *)(gpio_base + ((pin < 8U) ? GPIO_AFRL_OFF : GPIO_AFRH_OFF));
    uint32_t shift = (uint32_t)(4U * (pin & 7U));

    *moder &= ~(3UL << (2U * pin));
    *moder |= (2UL << (2U * pin));
    if (open_drain != 0U) {
        *otyper |= (1UL << pin);
        *pupdr &= ~(3UL << (2U * pin));
        *pupdr |= (1UL << (2U * pin));
    } else {
        *otyper &= ~(1UL << pin);
        *pupdr &= ~(3UL << (2U * pin));
    }
    *ospeedr |= (3UL << (2U * pin));
    *afr &= ~(0xFUL << shift);
    *afr |= ((uint32_t)af << shift);
}

static void i2c_wait_while_busy(void)
{
    while ((I2C1_SR2 & I2C_SR2_BUSY) != 0U) {
    }
}

static void i2c_write_reg(uint8_t reg, uint8_t val)
{
    volatile uint32_t tmp;

    i2c_wait_while_busy();
    I2C1_CR1 |= I2C_CR1_START;
    while ((I2C1_SR1 & I2C_SR1_SB) == 0U) {
    }
    I2C1_DR = CS43_ADDR_W;
    while ((I2C1_SR1 & I2C_SR1_ADDR) == 0U) {
    }
    tmp = I2C1_SR1;
    tmp = I2C1_SR2;
    (void)tmp;

    while ((I2C1_SR1 & I2C_SR1_TXE) == 0U) {
    }
    I2C1_DR = reg;
    while ((I2C1_SR1 & I2C_SR1_TXE) == 0U) {
    }
    I2C1_DR = val;
    while ((I2C1_SR1 & I2C_SR1_BTF) == 0U) {
    }
    I2C1_CR1 |= I2C_CR1_STOP;
}

static uint8_t i2c_read_reg(uint8_t reg)
{
    volatile uint32_t tmp;

    i2c_wait_while_busy();
    I2C1_CR1 |= I2C_CR1_START;
    while ((I2C1_SR1 & I2C_SR1_SB) == 0U) {
    }
    I2C1_DR = CS43_ADDR_W;
    while ((I2C1_SR1 & I2C_SR1_ADDR) == 0U) {
    }
    tmp = I2C1_SR1;
    tmp = I2C1_SR2;
    (void)tmp;

    while ((I2C1_SR1 & I2C_SR1_TXE) == 0U) {
    }
    I2C1_DR = reg;
    while ((I2C1_SR1 & I2C_SR1_BTF) == 0U) {
    }

    I2C1_CR1 |= I2C_CR1_START;
    while ((I2C1_SR1 & I2C_SR1_SB) == 0U) {
    }
    I2C1_DR = CS43_ADDR_R;
    while ((I2C1_SR1 & I2C_SR1_ADDR) == 0U) {
    }

    I2C1_CR1 &= ~I2C_CR1_ACK;
    tmp = I2C1_SR1;
    tmp = I2C1_SR2;
    (void)tmp;
    I2C1_CR1 |= I2C_CR1_STOP;

    while ((I2C1_SR1 & I2C_SR1_RXNE) == 0U) {
    }
    I2C1_CR1 |= I2C_CR1_ACK;
    return (uint8_t)I2C1_DR;
}

static void codec_reset_pin(uint8_t high)
{
    volatile uint32_t *odr = (volatile uint32_t *)(GPIOD_BASE + GPIO_ODR_OFF);

    if (high != 0U) {
        *odr |= (1UL << 4U);
    } else {
        *odr &= ~(1UL << 4U);
    }
}

static void codec_init(void)
{
    uint8_t tmp;

    codec_reset_pin(0U);
    timebase_delay_ms(5U);
    codec_reset_pin(1U);
    timebase_delay_ms(5U);

    i2c_write_reg(0x02U, 0x01U);
    i2c_write_reg(0x00U, 0x99U);
    i2c_write_reg(0x47U, 0x80U);
    tmp = i2c_read_reg(0x32U);
    i2c_write_reg(0x32U, (uint8_t)(tmp | 0x80U));
    tmp = i2c_read_reg(0x32U);
    i2c_write_reg(0x32U, (uint8_t)(tmp & (uint8_t)~0x80U));
    i2c_write_reg(0x00U, 0x00U);

    i2c_write_reg(0x04U, 0xAFU);
    i2c_write_reg(0x05U, 0x81U);
    i2c_write_reg(0x06U, 0x07U);
    i2c_write_reg(0x0DU, 0x70U);
    i2c_write_reg(0x20U, 0x00U);
    i2c_write_reg(0x21U, 0x00U);
    i2c_write_reg(0x22U, 0x00U);
    i2c_write_reg(0x23U, 0x00U);
    i2c_write_reg(0x02U, 0x9EU);
}

static void audio_clocks_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIODEN | RCC_AHB1ENR_DMA1EN;
    RCC_APB1ENR |= RCC_APB1ENR_SPI3EN | RCC_APB1ENR_I2C1EN;

    RCC_CR &= ~RCC_CR_PLLI2SON;
    while ((RCC_CR & RCC_CR_PLLI2SRDY) != 0U) {
    }
    RCC_PLLI2SCFGR = (258UL << 6U) | (3UL << 28U);
    RCC_CR |= RCC_CR_PLLI2SON;
    while ((RCC_CR & RCC_CR_PLLI2SRDY) == 0U) {
    }
}

static void audio_pins_init(void)
{
    gpio_set_output(GPIOD_BASE, 4U);      /* CS43L22 reset */
    gpio_set_af(GPIOB_BASE, 6U, 4U, 1U);  /* I2C1 SCL */
    gpio_set_af(GPIOB_BASE, 9U, 4U, 1U);  /* I2C1 SDA */
    gpio_set_af(GPIOA_BASE, 4U, 6U, 0U);  /* I2S3_WS */
    gpio_set_af(GPIOC_BASE, 7U, 6U, 0U);  /* I2S3_MCLK */
    gpio_set_af(GPIOC_BASE, 10U, 6U, 0U); /* I2S3_CK */
    gpio_set_af(GPIOC_BASE, 12U, 6U, 0U); /* I2S3_SD */
}

static void i2c1_init(void)
{
    I2C1_CR1 = 0U;
    I2C1_CR2 = 16U;
    I2C1_OAR1 = (1UL << 14U);
    I2C1_CCR = 80U;
    I2C1_TRISE = 17U;
    I2C1_CR1 = I2C_CR1_PE | I2C_CR1_ACK;
}

static void i2s3_init(void)
{
    SPI3_I2SCFGR = 0U;
    SPI3_I2SPR = 0U;
    SPI3_I2SCFGR = (1UL << 11U) | (2UL << 8U);
    SPI3_I2SPR = (1UL << 9U) | (1UL << 8U) | 3UL;
}

static void audio_dma_init(void)
{
    DMA1_S5CR &= ~DMA_SxCR_EN;
    while ((DMA1_S5CR & DMA_SxCR_EN) != 0U) {
    }

    DMA1_HIFCR = DMA_HIFCR_CLEAR_S5_ALL;
    DMA1_S5PAR = (uint32_t)&SPI3_DR16;
    DMA1_S5M0AR = (uint32_t)&s_dma_buf[0];
    DMA1_S5NDTR = AUDIO_DMA_FRAMES * 2U;
    DMA1_S5FCR = 0U;
    DMA1_S5CR = DMA_SxCR_DIR_M2P | DMA_SxCR_CIRC | DMA_SxCR_MINC |
                DMA_SxCR_PSIZE_16 | DMA_SxCR_MSIZE_16 |
                DMA_SxCR_HTIE | DMA_SxCR_TCIE;
    NVIC_ISER0 = NVIC_DMA1_STREAM5_BIT;
    DMA1_S5CR |= DMA_SxCR_EN;
    SPI3_CR2 |= SPI_CR2_TXDMAEN;
    SPI3_I2SCFGR |= (1UL << 10U);
}

const char *buzzer_wiring_banner(void)
{
    return "JACK audio: CS43L22 via I2S3 stereo (L=R), 3.5mm output";
}

void buzzer_init(void)
{
    s_phase = 0U;
    s_phase_step = 0U;
    audio_clocks_init();
    audio_pins_init();
    i2c1_init();
    codec_init();
    i2s3_init();
    fill_frames(0U, AUDIO_DMA_FRAMES);
    audio_dma_init();
}

void buzzer_off(void)
{
    s_phase_step = 0U;
}

void buzzer_tone_hz(uint16_t hz)
{
    if (hz == 0U) {
        s_phase_step = 0U;
        return;
    }
    s_phase_step = (uint32_t)((((uint64_t)hz) << 24U) / AUDIO_FS_HZ);
}

void buzzer_poll(void)
{
    /* Audio stream is maintained by DMA ISR. */
}

void DMA1_Stream5_IRQHandler(void)
{
    uint32_t hisr = DMA1_HISR;

    if ((hisr & DMA_HISR_HTIF5) != 0U) {
        DMA1_HIFCR = DMA_HIFCR_CHTIF5;
        fill_frames(0U, AUDIO_DMA_FRAMES / 2U);
    }
    if ((hisr & DMA_HISR_TCIF5) != 0U) {
        DMA1_HIFCR = DMA_HIFCR_CTCIF5;
        fill_frames(AUDIO_DMA_FRAMES / 2U, AUDIO_DMA_FRAMES / 2U);
    }
}
