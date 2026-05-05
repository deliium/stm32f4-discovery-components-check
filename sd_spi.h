/**
 * @file sd_spi.h
 * @brief SD-карта по SPI1 (CS=PB10), перечисление дерева FAT16/32.
 */

#ifndef SD_SPI_H
#define SD_SPI_H

#include <stdbool.h>
#include <stdint.h>

#define SD_SPI_TREE_LINE_LEN  32U

/**
 * @brief Инициализирует SD-карту в SPI-режиме и монтирует FAT16/FAT32.
 *
 * @return true  Карта готова к работе, ФС распознана.
 * @return false Ошибка инициализации карты или разбора FAT.
 */
bool sd_spi_init(void);

/**
 * @brief Печатает дерево корня SD в ITM (ограниченный вывод для отладки).
 */
void sd_spi_print_root_dir_itm(void);

/**
 * @brief Возвращает тип карты из OCR (SDSC vs SDHC/SDXC).
 *
 * @return true  SDHC/SDXC (блочная адресация).
 * @return false SDSC (байтовая адресация).
 */
bool sd_spi_is_high_capacity(void);

/**
 * @brief Строит плоский список строк с деревом каталогов.
 *
 * Каждая строка формируется в 8.3 стиле, вложенность показывается отступом.
 * Функция не использует динамическую память.
 *
 * @param[out] lines      Буфер строк.
 * @param[in]  max_lines  Максимум строк в буфере.
 * @param[in]  max_depth  Глубина рекурсии для подкаталогов.
 *
 * @return Количество реально заполненных строк.
 */
uint32_t sd_spi_list_tree(char (*lines)[SD_SPI_TREE_LINE_LEN], uint32_t max_lines, uint8_t max_depth);

/**
 * @brief Записывает файл в корень ФС с именем 8.3 (ASCII).
 *
 * Функция ищет свободные кластеры, формирует цепочку FAT и создает dirent
 * в корневом каталоге (FAT16/FAT32).
 *
 * @param[in] name83     Имя вида "REC00001.WAV".
 * @param[in] data       Данные файла.
 * @param[in] size_bytes Размер файла в байтах.
 *
 * @return true  Файл успешно записан.
 * @return false Ошибка на любом этапе (FAT/данные/dirent).
 */
bool sd_spi_write_file_root_83(const char *name83, const uint8_t *data, uint32_t size_bytes);

/**
 * @brief Проверяет существование файла в корне по имени 8.3.
 *
 * @param[in] name83 Имя вида "REC00001.WAV".
 *
 * @return true  Файл найден.
 * @return false Файл не найден или SD не инициализирована.
 */
bool sd_spi_root_file_exists_83(const char *name83);

#endif /* SD_SPI_H */
