/**
 * @file melt_mt10t7.h
 * @brief ЖКИ МЭЛТ серии МТ-10Т7: 4-битная шина, A0, WR1, ^WR2 (STM32F407, GPIO).
 */

#ifndef MELT_MT10T7_H
#define MELT_MT10T7_H

#include <stdbool.h>
#include <stdint.h>

/** Число знакомест по документации (адреса 0…9). */
#define MELT_MT10T7_NUM_POSITIONS  10U

bool melt_mt10t7_init(void);

/** Строка для ITM: тип модуля и разводка. */
const char *melt_mt10t7_banner_line(void);

/** Очистка всех знакомест (все сегменты погашены). */
void melt_mt10t7_clear_all(void);

/**
 * Вывод цифры 0…9 в знакоместо 0…9.
 * @return false при недопустимых аргументах.
 */
bool melt_mt10t7_put_digit(unsigned int position, unsigned int digit);

/** В знакоместах 0…9 подряд вывести цифры 0,1,…,9. */
void melt_mt10t7_show_digits_0_through_9(void);

#endif /* MELT_MT10T7_H */
