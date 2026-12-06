/*

MIT License

Copyright (c) 2019-2023 Mika Tuupola

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

-cut-

This file is part of the Raspberry Pi Pico MIPI DCS backend for the HAGL
graphics library: https://github.com/tuupola/hagl_pico_mipi

SPDX-License-Identifier: MIT

*/

#include <stdio.h>
#include <stdlib.h>
// #include <string.h>
// #include <stdatomic.h>

#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/gpio.h>
#include <hardware/spi.h>
#include <pico/time.h>

#include "mipi_dcs.h"
#include "mipi_display.h"

static int dma_channel;

#ifdef MIPI_DISPLAY_INIT_HEADER
#include MIPI_DISPLAY_INIT_HEADER
#else
static const mipi_display_command_t init_commands[] = {
    {MIPI_DCS_SOFT_RESET, 0, {0}, 200},
    {MIPI_DCS_SET_ADDRESS_MODE, 1, {MIPI_DISPLAY_ADDRESS_MODE}, 0},
    {MIPI_DCS_SET_PIXEL_FORMAT, 1, {MIPI_DISPLAY_PIXEL_FORMAT}, 0},
#if MIPI_DISPLAY_PIN_TE > 0
    {MIPI_DCS_SET_TEAR_ON, 1, {MIPI_DCS_SET_TEAR_ON_VSYNC}, 0},
#endif
#if MIPI_DISPLAY_INVERT
    {MIPI_DCS_ENTER_INVERT_MODE, 0, {0}, 0},
#else
    {MIPI_DCS_EXIT_INVERT_MODE, 0, {0}, 0},
#endif
    {MIPI_DCS_EXIT_SLEEP_MODE, 0, {0}, 200},
    {MIPI_DCS_SET_DISPLAY_ON, 0, {0}, 200},
};
#endif

static inline uint16_t htons(uint16_t i) {
    __asm("rev16 %0, %0" : "+l"(i) : :);
    return i;
}

static inline void mipi_display_spi_wait_idle(void) {
    while (spi_get_hw(MIPI_DISPLAY_SPI_PORT)->sr & SPI_SSPSR_BSY_BITS) {
    }
    spi_get_hw(MIPI_DISPLAY_SPI_PORT)->icr = SPI_SSPICR_RORIC_BITS;
}

static void mipi_display_write_command(const uint8_t command) {
    /* Set DC low to denote incoming command. */
    gpio_put(MIPI_DISPLAY_PIN_DC, 0);

    /* Set CS low to reserve the SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 0);

    spi_write_blocking(MIPI_DISPLAY_SPI_PORT, &command, 1);

    /* Set CS high to ignore any traffic on SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 1);
}

static void mipi_display_write_data(const uint8_t *data, size_t length) {
    size_t sent = 0;

    if (0 == length) {
        return;
    };

    /* Set DC high to denote incoming data. */
    gpio_put(MIPI_DISPLAY_PIN_DC, 1);

    /* Set CS low to reserve the SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 0);

    for (size_t i = 0; i < length; ++i) {
        while (!spi_is_writable(MIPI_DISPLAY_SPI_PORT)) {
        };
        spi_get_hw(MIPI_DISPLAY_SPI_PORT)->dr = (uint32_t)data[i];
    }

    /* Wait for shifting to finish. */
    mipi_display_spi_wait_idle();

    /* Set CS high to ignore any traffic on SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 1);
}

static void mipi_display_dma_init() {
    hagl_hal_debug("%s\n", "initialising DMA.");

    dma_channel = dma_claim_unused_channel(true);
    dma_channel_config channel_config = dma_channel_get_default_config(dma_channel);
    channel_config_set_transfer_data_size(&channel_config, DMA_SIZE_8);
    if (spi0 == MIPI_DISPLAY_SPI_PORT) {
        channel_config_set_dreq(&channel_config, DREQ_SPI0_TX);
    } else {
        channel_config_set_dreq(&channel_config, DREQ_SPI1_TX);
    }
    dma_channel_set_config(dma_channel, &channel_config, false);
    dma_channel_set_write_addr(
        dma_channel, &spi_get_hw(MIPI_DISPLAY_SPI_PORT)->dr, false
    );
}

static void mipi_display_read_data(uint8_t *data, size_t length) {
    if (0 == length) {
        return;
    };
}

static void
mipi_display_set_address_xyxy(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2) {
    uint8_t command;
    uint8_t data[4];
    static uint16_t prev_x1, prev_x2, prev_y1, prev_y2;

    x1 = x1 + MIPI_DISPLAY_OFFSET_X;
    y1 = y1 + MIPI_DISPLAY_OFFSET_Y;
    x2 = x2 + MIPI_DISPLAY_OFFSET_X;
    y2 = y2 + MIPI_DISPLAY_OFFSET_Y;

    /* Change column address only if it has changed. */
    if ((prev_x1 != x1 || prev_x2 != x2)) {
        mipi_display_write_command(MIPI_DCS_SET_COLUMN_ADDRESS);
        data[0] = x1 >> 8;
        data[1] = x1 & 0xff;
        data[2] = x2 >> 8;
        data[3] = x2 & 0xff;
        mipi_display_write_data(data, 4);

        prev_x1 = x1;
        prev_x2 = x2;
    }

    /* Change page address only if it has changed. */
    if ((prev_y1 != y1 || prev_y2 != y2)) {
        mipi_display_write_command(MIPI_DCS_SET_PAGE_ADDRESS);
        data[0] = y1 >> 8;
        data[1] = y1 & 0xff;
        data[2] = y2 >> 8;
        data[3] = y2 & 0xff;
        mipi_display_write_data(data, 4);

        prev_y1 = y1;
        prev_y2 = y2;
    }

    mipi_display_write_command(MIPI_DCS_WRITE_MEMORY_START);
}

static void mipi_display_set_address_xy(uint16_t x1, uint16_t y1) {
    uint8_t command;
    uint8_t data[2];

    x1 = x1 + MIPI_DISPLAY_OFFSET_X;
    y1 = y1 + MIPI_DISPLAY_OFFSET_Y;

    mipi_display_write_command(MIPI_DCS_SET_COLUMN_ADDRESS);
    data[0] = x1 >> 8;
    data[1] = x1 & 0xff;
    mipi_display_write_data(data, 2);

    mipi_display_write_command(MIPI_DCS_SET_PAGE_ADDRESS);
    data[0] = y1 >> 8;
    data[1] = y1 & 0xff;
    mipi_display_write_data(data, 2);

    mipi_display_write_command(MIPI_DCS_WRITE_MEMORY_START);
}

static void mipi_display_spi_master_init() {
    hagl_hal_debug("%s\n", "Initialising SPI.");

    gpio_set_function(MIPI_DISPLAY_PIN_DC, GPIO_FUNC_SIO);
    gpio_set_dir(MIPI_DISPLAY_PIN_DC, GPIO_OUT);

    gpio_set_function(MIPI_DISPLAY_PIN_CS, GPIO_FUNC_SIO);
    gpio_set_dir(MIPI_DISPLAY_PIN_CS, GPIO_OUT);

    gpio_set_function(MIPI_DISPLAY_PIN_CLK, GPIO_FUNC_SPI);
    gpio_set_function(MIPI_DISPLAY_PIN_MOSI, GPIO_FUNC_SPI);

    if (MIPI_DISPLAY_PIN_MISO > 0) {
        gpio_set_function(MIPI_DISPLAY_PIN_MISO, GPIO_FUNC_SPI);
    }

    /* Set CS high to ignore any traffic on SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 1);

    spi_init(MIPI_DISPLAY_SPI_PORT, MIPI_DISPLAY_SPI_CLOCK_SPEED_HZ);
    spi_set_format(MIPI_DISPLAY_SPI_PORT, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    uint32_t baud =
        spi_set_baudrate(MIPI_DISPLAY_SPI_PORT, MIPI_DISPLAY_SPI_CLOCK_SPEED_HZ);
    uint32_t peri = clock_get_hz(clk_peri);
    uint32_t sys = clock_get_hz(clk_sys);
    hagl_hal_debug("Baudrate is set to %d.\n", baud);
    hagl_hal_debug("clk_peri %d.\n", peri);
    hagl_hal_debug("clk_sys %d.\n", sys);
}

void mipi_display_init() {
#ifdef HAGL_HAL_USE_SINGLE_BUFFER
    hagl_hal_debug("%s\n", "Initialising single buffered display.");
#endif /* HAGL_HAL_USE_SINGLE_BUFFER */

#ifdef HAGL_HAL_USE_DOUBLE_BUFFER
    hagl_hal_debug("%s\n", "Initialising double buffered display.");
#endif /* HAGL_HAL_USE_DOUBLE_BUFFER */

#ifdef HAGL_HAL_USE_TRIPLE_BUFFER
    hagl_hal_debug("%s\n", "Initialising triple buffered display.");
#endif /* HAGL_HAL_USE_DOUBLE_BUFFER */

    /* Init the spi driver. */
    mipi_display_spi_master_init();
    sleep_ms(100);

    /* Reset the display. */
    if (MIPI_DISPLAY_PIN_RST > 0) {
        gpio_set_function(MIPI_DISPLAY_PIN_RST, GPIO_FUNC_SIO);
        gpio_set_dir(MIPI_DISPLAY_PIN_RST, GPIO_OUT);

        gpio_put(MIPI_DISPLAY_PIN_RST, 0);
        sleep_ms(100);
        gpio_put(MIPI_DISPLAY_PIN_RST, 1);
        sleep_ms(100);
    }

    /* Send minimal init commands. */
    for (size_t i = 0; i < sizeof(init_commands) / sizeof(init_commands[0]); ++i) {
        mipi_display_write_command(init_commands[i].command);
        mipi_display_write_data(init_commands[i].data, init_commands[i].length);
        if (init_commands[i].delay_ms) {
            sleep_ms(init_commands[i].delay_ms);
        }
    }

#if MIPI_DISPLAY_PIN_TE > 0
    hagl_hal_debug("Enabled vsync notification on pin %d\n", MIPI_DISPLAY_PIN_TE);
#endif /* MIPI_DISPLAY_PIN_TE > 0 */

    /* Enable backlight */
    if (MIPI_DISPLAY_PIN_BL > 0) {
        gpio_set_function(MIPI_DISPLAY_PIN_BL, GPIO_FUNC_SIO);
        gpio_set_dir(MIPI_DISPLAY_PIN_BL, GPIO_OUT);
        gpio_put(MIPI_DISPLAY_PIN_BL, 1);
    }

    /* Enable power */
    if (MIPI_DISPLAY_PIN_POWER > 0) {
        gpio_set_function(MIPI_DISPLAY_PIN_POWER, GPIO_FUNC_SIO);
        gpio_set_dir(MIPI_DISPLAY_PIN_POWER, GPIO_OUT);
        gpio_put(MIPI_DISPLAY_PIN_POWER, 1);
    }

    /* Initialise vsync pin */
#if MIPI_DISPLAY_PIN_TE > 0
    gpio_set_function(MIPI_DISPLAY_PIN_TE, GPIO_FUNC_SIO);
    gpio_set_dir(MIPI_DISPLAY_PIN_TE, GPIO_IN);
    gpio_pull_up(MIPI_DISPLAY_PIN_TE);
#endif /* MIPI_DISPLAY_PIN_TE > 0 */

    /* Set the default viewport to full screen. */
    mipi_display_set_address_xyxy(0, 0, MIPI_DISPLAY_WIDTH - 1, MIPI_DISPLAY_HEIGHT - 1);

#ifdef HAGL_HAS_HAL_BACK_BUFFER
#ifdef HAGL_HAL_USE_DMA
    mipi_display_dma_init();
#endif /* HAGL_HAL_USE_DMA */
#endif /* HAGL_HAS_HAL_BACK_BUFFER */
}

size_t
mipi_display_fill_xywh(uint16_t x1, uint16_t y1, uint16_t w, uint16_t h, void *_color) {
    if (0 == w || 0 == h) {
        return 0;
    }

    int32_t x2 = x1 + w - 1;
    int32_t y2 = y1 + h - 1;
    size_t size = w * h;
    uint16_t *color = _color;

    mipi_display_set_address_xyxy(x1, y1, x2, y2);

    /* Set DC high to denote incoming data. */
    gpio_put(MIPI_DISPLAY_PIN_DC, 1);

    /* Set CS low to reserve the SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 0);

    /* TODO: This assumes 16 bit colors. */
    spi_set_format(MIPI_DISPLAY_SPI_PORT, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    while (size--) {
        while (!spi_is_writable(MIPI_DISPLAY_SPI_PORT)) {
        };
        spi_get_hw(MIPI_DISPLAY_SPI_PORT)->dr = (uint32_t)htons(*color);
    }

    /* Wait for shifting to finish. */
    mipi_display_spi_wait_idle();

    spi_set_format(MIPI_DISPLAY_SPI_PORT, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    /* Set CS high to ignore any traffic on SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 1);

    return size;
}

void mipi_display_write_start_xywh(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    int32_t x2, y2;

    if (0 == w || 0 == h) {
        return;
    }

#if defined(HAGL_HAS_HAL_BACK_BUFFER) && defined(HAGL_HAL_USE_DMA)
    dma_channel_wait_for_finish_blocking(dma_channel);
#endif
    x2 = x + w - 1;
    y2 = y + h - 1;

    mipi_display_spi_wait_idle();
    mipi_display_set_address_xyxy(x, y, x2, y2);
}

size_t mipi_display_write_continue(uint8_t *buffer, size_t length) {
    if (0 == length) {
        return 0;
    }

    /* Set DC high to denote incoming data. */
    gpio_put(MIPI_DISPLAY_PIN_DC, 1);
    /* Set CS low to reserve the SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 0);

#if defined(HAGL_HAS_HAL_BACK_BUFFER) && defined(HAGL_HAL_USE_DMA)
    /* Wait for previous DMA write to finish and make a new write. */
    dma_channel_wait_for_finish_blocking(dma_channel);
    dma_channel_set_trans_count(dma_channel, length, false);
    dma_channel_set_read_addr(dma_channel, buffer, true);
#else
    for (size_t i = 0; i < length; ++i) {
        while (!spi_is_writable(MIPI_DISPLAY_SPI_PORT)) {
        };
        spi_get_hw(MIPI_DISPLAY_SPI_PORT)->dr = (uint32_t)buffer[i];
    }
#endif
    return length;
}

void mipi_display_write_end(void) {
#if defined(HAGL_HAS_HAL_BACK_BUFFER) && defined(HAGL_HAL_USE_DMA)
    dma_channel_wait_for_finish_blocking(dma_channel);
#endif
    mipi_display_spi_wait_idle();
    /* Set CS high to ignore any traffic on SPI bus. */
    gpio_put(MIPI_DISPLAY_PIN_CS, 1);
}

size_t mipi_display_write_xywh(
    uint16_t x1, uint16_t y1, uint16_t w, uint16_t h, uint8_t *buffer
) {
    size_t length;

    if (0 == w || 0 == h) {
        return 0;
    }

    length = w * h * MIPI_DISPLAY_DEPTH / 8;

    mipi_display_write_start_xywh(x1, y1, w, h);
    mipi_display_write_continue(buffer, length);
#if !defined(HAGL_HAS_HAL_BACK_BUFFER) || !defined(HAGL_HAL_USE_DMA)
    mipi_display_write_end();
#endif

    return length;
}

size_t mipi_display_write_xy(uint16_t x1, uint16_t y1, uint8_t *buffer) {
    mipi_display_set_address_xy(x1, y1);
    mipi_display_write_data(buffer, MIPI_DISPLAY_DEPTH / 8);

    /* This should also include the bytes for writing the commands. */
    return MIPI_DISPLAY_DEPTH / 8;
}

/* TODO: This most likely does not work with dma atm. */
void mipi_display_ioctl(const uint8_t command, uint8_t *data, size_t size) {
    switch (command) {
        case MIPI_DCS_GET_COMPRESSION_MODE:
        case MIPI_DCS_GET_DISPLAY_ID:
        case MIPI_DCS_GET_RED_CHANNEL:
        case MIPI_DCS_GET_GREEN_CHANNEL:
        case MIPI_DCS_GET_BLUE_CHANNEL:
        case MIPI_DCS_GET_DISPLAY_STATUS:
        case MIPI_DCS_GET_POWER_MODE:
        case MIPI_DCS_GET_ADDRESS_MODE:
        case MIPI_DCS_GET_PIXEL_FORMAT:
        case MIPI_DCS_GET_DISPLAY_MODE:
        case MIPI_DCS_GET_SIGNAL_MODE:
        case MIPI_DCS_GET_DIAGNOSTIC_RESULT:
        case MIPI_DCS_GET_SCANLINE:
        case MIPI_DCS_GET_DISPLAY_BRIGHTNESS:
        case MIPI_DCS_GET_CONTROL_DISPLAY:
        case MIPI_DCS_GET_POWER_SAVE:
        case MIPI_DCS_READ_DDB_START:
        case MIPI_DCS_READ_DDB_CONTINUE:
            mipi_display_write_command(command);
            mipi_display_read_data(data, size);
            break;
        default:
            mipi_display_write_command(command);
            mipi_display_write_data(data, size);
    }
}

void mipi_display_close() {
    spi_deinit(MIPI_DISPLAY_SPI_PORT);
}
