#include "mic_input.h"

#include "app_config.h"

#define RCC_BASE                 0x40023800UL
#define RCC_AHB1ENR              (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB2ENR              (*(volatile uint32_t *)(RCC_BASE + 0x44UL))
#define RCC_AHB1ENR_GPIOCEN      (1UL << 2U)
#define RCC_APB2ENR_ADC1EN       (1UL << 8U)

#define GPIOC_BASE               0x40020800UL
#define GPIOC_MODER              (*(volatile uint32_t *)(GPIOC_BASE + 0x00UL))
#define GPIOC_PUPDR              (*(volatile uint32_t *)(GPIOC_BASE + 0x0CUL))

#define ADC1_BASE                0x40012000UL
#define ADC1_SR                  (*(volatile uint32_t *)(ADC1_BASE + 0x00UL))
#define ADC1_CR1                 (*(volatile uint32_t *)(ADC1_BASE + 0x04UL))
#define ADC1_CR2                 (*(volatile uint32_t *)(ADC1_BASE + 0x08UL))
#define ADC1_SMPR1               (*(volatile uint32_t *)(ADC1_BASE + 0x0CUL))
#define ADC1_SQR3                (*(volatile uint32_t *)(ADC1_BASE + 0x34UL))
#define ADC1_DR                  (*(volatile uint32_t *)(ADC1_BASE + 0x4CUL))

#define ADC_SR_EOC               (1UL << 1U)
#define ADC_CR2_ADON             (1UL << 0U)
#define ADC_CR2_SWSTART          (1UL << 30U)

#define DWT_CTRL                 (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT               (*(volatile uint32_t *)0xE0001004UL)
#define DEMCR                    (*(volatile uint32_t *)0xE000EDFCUL)
#define DEMCR_TRCENA             (1UL << 24U)

#define MIC_ADC_CHANNEL          11U  /* PC1 -> ADC1_IN11 */
#define MIC_PIN_PC1              1U

static uint16_t mic_adc_read_u12(void)
{
    ADC1_SR = 0U;
    ADC1_CR2 |= ADC_CR2_SWSTART;
    while ((ADC1_SR & ADC_SR_EOC) == 0U) {}
    return (uint16_t)(ADC1_DR & 0x0FFFU);
}

void mic_input_init(void)
{
    DEMCR |= DEMCR_TRCENA;
    DWT_CYCCNT = 0U;
    DWT_CTRL |= 1UL;

    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    RCC_APB2ENR |= RCC_APB2ENR_ADC1EN;

    GPIOC_MODER &= ~(3UL << (2U * MIC_PIN_PC1));
    GPIOC_MODER |= (3UL << (2U * MIC_PIN_PC1)); /* analog mode */
    GPIOC_PUPDR &= ~(3UL << (2U * MIC_PIN_PC1));

    ADC1_CR1 = 0U;
    ADC1_CR2 = 0U;
    ADC1_SMPR1 &= ~(7UL << (3U * (MIC_ADC_CHANNEL - 10U)));
    ADC1_SMPR1 |= (7UL << (3U * (MIC_ADC_CHANNEL - 10U))); /* longest sample time */
    ADC1_SQR3 = MIC_ADC_CHANNEL;
    ADC1_CR2 |= ADC_CR2_ADON;
}

void mic_input_capture_u8(uint8_t *dst, uint32_t samples_count, uint32_t sample_rate_hz)
{
    uint32_t i;
    uint32_t next_tick = DWT_CYCCNT;
    uint32_t step_cycles = (uint32_t)(APP_SYSCLK_HZ / sample_rate_hz);

    for (i = 0U; i < samples_count; i++) {
        uint16_t s12 = mic_adc_read_u12();
        dst[i] = (uint8_t)(s12 >> 4U);

        next_tick += step_cycles;
        while ((int32_t)(DWT_CYCCNT - next_tick) < 0) {}
    }
}
