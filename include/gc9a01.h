/*

MIT License

Copyright (c) 2026 Mika Tuupola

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

#ifndef _GC9A01_H
#define _GC9A01_H

#ifdef __cplusplus
extern "C" {
#endif

#include "mipi_dcs.h"
#include "mipi_display.h"

/* clang-format off */
#define GC9A01_VCORE_VOLTAGE_CONTROL        0xA7
#define GC9A01_RGB_INTERFACE_SIGNAL_CONTROL 0xB0
#define GC9A01_BLANKING_PORCH_CONTROL       0xB5
#define GC9A01_DISPLAY_FUNCTION_CONTROL     0xB6
#define GC9A01_TE_CONTROL                   0xBA
#define GC9A01_POWER_CRITERION_CONTROL      0xC1
#define GC9A01_VREG1A_VOLTAGE_CONTROL       0xC3
#define GC9A01_VREG1B_VOLTAGE_CONTROL       0xC4
#define GC9A01_VREG2A_VOLTAGE_CONTROL       0xC9
#define GC9A01_READ_ID1                     0xDA
#define GC9A01_READ_ID2                     0xDB
#define GC9A01_READ_ID3                     0xDC
#define GC9A01_FRAME_RATE                   0xE8
#define GC9A01_SPI_2DATA_CONTROL            0xE9
#define GC9A01_CHARGE_PUMP_FREQUENT_CONTROL 0xEC
#define GC9A01_INNER_REGISTER_ENABLE2       0xEF
#define GC9A01_SET_GAMMA1                   0xF0
#define GC9A01_SET_GAMMA2                   0xF1
#define GC9A01_SET_GAMMA3                   0xF2
#define GC9A01_SET_GAMMA4                   0xF3
#define GC9A01_INTERFACE_CONTROL            0xF6
#define GC9A01_INNER_REGISTER_ENABLE1       0xFE

static const mipi_display_command_t init_commands[] = {
    {GC9A01_INNER_REGISTER_ENABLE1, 0, {0}, 0},
    {GC9A01_INNER_REGISTER_ENABLE2, 0, {0}, 0},
    {MIPI_DCS_SET_ADDRESS_MODE, 1, {MIPI_DISPLAY_ADDRESS_MODE}, 0},
    {MIPI_DCS_SET_PIXEL_FORMAT, 1, {MIPI_DCS_PIXEL_FORMAT_16BIT}, 0},
    {GC9A01_VREG1A_VOLTAGE_CONTROL, 1, {0x13}, 0},
    {GC9A01_VREG1B_VOLTAGE_CONTROL, 1, {0x13}, 0},
    {GC9A01_VREG2A_VOLTAGE_CONTROL, 1, {0x22}, 0},
    /* Undocumented but seem to be mandatory. */
    {0x66, 10, {0x3C, 0x00, 0xCD, 0x67, 0x45, 0x45, 0x10, 0x00, 0x00, 0x00}, 0},
    {0x67, 10, {0x00, 0x3C, 0x00, 0x00, 0x00, 0x01, 0x54, 0x10, 0x32, 0x98}, 0},
    {MIPI_DCS_SET_TEAR_ON, 0, {0}, 0},
#if MIPI_DISPLAY_INVERT
    {MIPI_DCS_ENTER_INVERT_MODE, 0, {0}, 0},
#else
    {MIPI_DCS_EXIT_INVERT_MODE, 0, {0}, 0},
#endif
    {MIPI_DCS_EXIT_SLEEP_MODE, 0, {0}, 120},
    {MIPI_DCS_SET_DISPLAY_ON, 0, {0}, 20},
};
/* clang-format on */

#ifdef __cplusplus
}
#endif
#endif /* _GC9A01_H */
