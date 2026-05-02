# STM32F407 + ITM + OLED SPI (128×64)

Прошивка для **STM32F407VG** (плата **STM32F4-Discovery**): графический **OLED по SPI**, отладочный вывод через **ITM/SWO**.

---

## Какую панель выбрать в прошивке

В **`app_config.h`** задаётся **`APP_OLED_PANEL`**:

| Константа | Типичный модуль |
|-----------|----------------|
| **`OLED_PANEL_SSD1306_096`** | 0.96" SPI 128×64, контроллер **SSD1306** |
| **`OLED_PANEL_SH1107_130`** | 1.30" SPI 128×64, многие платы с **SH1107** (RAM 132 столбца) |

По умолчанию активен режим **`OLED_PANEL_SSD1306_096`**. Перед прошивкой под **1.3"** поставьте:

```c
#define APP_OLED_PANEL  OLED_PANEL_SH1107_130
```

При сдвинутой вертикальной/горизонтальной картинке на SH1107 перебирайте **`APP_OLED_SH1107_COL_OFFSET`** (`0`, `2`, `4`).

Подстройку «волн» или яркости можно менять там же через **`APP_OLED_REG_D5`**, **`D9`**, **`DB`**, **`APP_OLED_REG_CONTRAST`**.

---

## Подключение OLED (общее)

| Сигнал | STM32F407 |
|--------|-----------|
| **SCK** | **PA5** (SPI1_SCK) |
| **MOSI** | **PA7** (SPI1_MOSI) |
| **CS** | **PA4** (GPIO) |
| **DC** | **PB0** (GPIO) |
| **RES** | **PC0** (GPIO) |
| **VCC** | **3,3 V** |
| **GND** | **GND** |

Не подавайте **5 V** на линии GPIO без согласования уровней.

---

## Текст на дисплее

Модуль **`oled_text`** (шрифт 5×7 + пробел) пишет в буфер кадра; после отрисовки вызовите **`ssd1306_spi_flush()`**.

---

## Сборка и прошивка

```
make
```

```
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program blink.elf verify reset exit"
```

или `make flash`, если настроено в Makefile.

---

## ITM / SWO

Захват вывода (см. скрипты в `tools/`):

```
./tools/itm_capture.sh blink.elf
```

---

## Структура проекта

| Файл | Назначение |
|------|------------|
| `main.c` | Точка входа, демо текста |
| `app_config.h` | HCLK, выбор панели OLED, регистры дисплея |
| `ssd1306_spi.c/h` | SPI1, буфер, init/flush под SSD1306 или SH1107 |
| `oled_text.c/h` | Текст в буфере |
| `oled_font5x7_data.inc` | Таблица глифов |
| `timebase.c/h` | SysTick, задержки |
| `itm_trace.c/h` | Вывод в ITM |
| `startup_stm32f407vgtx.c`, `STM32F407VGTx.ld` | Старт и линковка |

---

## Target

- MCU: STM32F407VGTx  
- Board: STM32F4-Discovery  
- Debugger: ST-Link V2  
