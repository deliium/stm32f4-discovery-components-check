#ifndef OLED_UI_H
#define OLED_UI_H

#include <stdbool.h>
#include <stdint.h>

void oled_ui_show_recording_screen(void);
void oled_ui_show_record_name(const char *file_name);
void oled_ui_show_record_result(bool ok);
void oled_ui_draw_sd_tree(uint32_t max_lines, uint8_t max_depth);

#endif /* OLED_UI_H */
