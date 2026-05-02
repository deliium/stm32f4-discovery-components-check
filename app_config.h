/**
 * @file app_config.h
 * @brief Параметры сборки и времени выполнения: тактирование, дисплей Nokia 5110.
 *
 * Переопределять макросы можно через -D при сборке или правкой этого файла.
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* -------------------------------------------------------------------------- *
 * Частота ядра                                                                *
 * -------------------------------------------------------------------------- */

/**
 * Целевая частота HCLK системы в герцах. На сбросе без PLL совпадает с HSI 16 МГц.
 * Если включите HSE/PLL в startup, обязательно обновите значение здесь —
 * иначе SysTick (`timebase_`) и миллисекундные задержки станут некорректными.
 */
#define APP_SYSCLK_HZ           16000000UL

/* -------------------------------------------------------------------------- *
 * Nokia 5110 / PCD8544                                                           *
 * -------------------------------------------------------------------------- */

/**
 * Контраст SETVOP: на шину уходит байт `(0x80 | (APP_NOKIA5110_CONTRAST & 0x7F))`.
 * На 5 V часто нужно значение ниже, чем на 3.3 V — подстраивайте «на глаз».
 */
#ifndef APP_NOKIA5110_CONTRAST
#define APP_NOKIA5110_CONTRAST  48U
#endif

#ifndef APP_NOKIA5110_BIAS
#define APP_NOKIA5110_BIAS      4U
#endif

#ifndef APP_NOKIA5110_TEMP
/** Младшие 2 бита к команде температурного коэффициента: 0x04…0x07. */
#define APP_NOKIA5110_TEMP      0U
#endif

/**
 * Последний байт базовой инициализации (режим отображения). Почти всегда 0x0C;
 * при полной инверсии картинки попробуйте 0x0D.
 */
#ifndef APP_NOKIA5110_DISPCTRL
#define APP_NOKIA5110_DISPCTRL  0x0CU
#endif

/**
 * Обмен по шине DIN/CLK:
 *   1 — программный SPI на PA5/PA7 (GPIO), SPI1 не используется;
 *   0 — аппаратный SPI1 (тогда имеет смысл APP_SPI_MODE).
 */
#ifndef APP_NOKIA5110_SOFT_SPI
#define APP_NOKIA5110_SOFT_SPI  1U
#endif

/**
 * Режим Motorola SPI при APP_NOKIA5110_SOFT_SPI == 0.
 * 0 = CPOL=0, CPHA=0; 3 = CPOL=1, CPHA=1 (часть модулей ведёт себя стабильнее так).
 */
#ifndef APP_SPI_MODE
#define APP_SPI_MODE            0U
#endif

/**
 * Выгрузка буфера 504 байт:
 *   0 — для каждого банка Y отдельно: курсор (0, bank) + 84 столбца (надёжнее на клонах);
 *   1 — один старт (0,0) и сплошной поток 504 B (как в части Arduino-примеров).
 */
#ifndef APP_NOKIA5110_FLUSH_STREAM504
#define APP_NOKIA5110_FLUSH_STREAM504  0U
#endif

/**
 * При 1 перед отправкой каждого байта столбца выполняется битовый reverse внутри байта
 * (если глифы «ломаются» по вертикали в полосе 8 px — переключите вручную).
 */
#ifndef APP_NOKIA5110_BITREV_COLUMNS
#define APP_NOKIA5110_BITREV_COLUMNS  0U
#endif

#endif /* APP_CONFIG_H */
