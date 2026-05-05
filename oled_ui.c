#include "oled_ui.h"

#include "sd_spi.h"
#include "tft_spi.h"

void oled_ui_show_recording_screen(void)
{
    tft_spi_fill_screen(0x0000U);
    tft_spi_draw_text(0U, 0U, "REC 10s...", 0xFFE0U, 0x0000U);
}

void oled_ui_show_record_name(const char *file_name)
{
    tft_spi_draw_text(0U, 12U, "Saving:", 0x07E0U, 0x0000U);
    tft_spi_draw_text(48U, 12U, file_name, 0x07E0U, 0x0000U);
}

void oled_ui_show_record_result(bool ok)
{
    if (ok) {
        tft_spi_draw_text(0U, 24U, "Save OK", 0x07E0U, 0x0000U);
    } else {
        tft_spi_draw_text(0U, 24U, "Save FAILED", 0xF800U, 0x0000U);
    }
}

void oled_ui_draw_sd_tree(uint32_t max_lines, uint8_t max_depth)
{
    uint32_t n;
    uint32_t i;
    uint16_t y = 0U;
    static char tree_lines[48U][SD_SPI_TREE_LINE_LEN];

    if (max_lines > 48U) {
        max_lines = 48U;
    }

    tft_spi_fill_screen(0x0000U);
    tft_spi_draw_text(0U, y, "SD TREE:", 0xFFFFU, 0x0000U);
    y = (uint16_t)(y + 8U);

    n = sd_spi_list_tree(tree_lines, max_lines, max_depth);
    if (n == 0U) {
        tft_spi_draw_text(0U, y, "<NO ENTRIES>", 0xF800U, 0x0000U);
        return;
    }

    for (i = 0U; i < n; i++) {
        tft_spi_draw_text(0U, y, tree_lines[i], 0x07E0U, 0x0000U);
        y = (uint16_t)(y + 8U);
        if ((y + 7U) >= TFT_HEIGHT) {
            break;
        }
    }
}
