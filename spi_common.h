#ifndef SPI_COMMON_H
#define SPI_COMMON_H

#include <stdbool.h>
#include <stdint.h>

/* Общая SPI1 шина: PA5=SCK, PA6=MISO, PA7=MOSI */
void spi_common_init_bus_pins(void);
void spi_common_enable_spi1_master_mode0(void);
void spi_common_set_baud_bits(uint32_t br_bits);

/* CS драйвера MAX7219 (LOAD) на SPI1. */
void spi_common_init_max7219_cs_pin(void); /* PB0 */
void spi_common_set_max7219_cs(bool high);

/* Полудуплексный байтовый обмен с таймаутом. */
bool spi_common_xfer_u8(uint8_t tx, uint32_t timeout_loops, uint8_t *rx);

#endif /* SPI_COMMON_H */
