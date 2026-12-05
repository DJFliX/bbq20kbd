// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

/* Custom matrix for the BBQ20KBD (BlackBerry Q20 / Classic keyboard
 * module on the Solder Party RP2040 breakout).
 *
 * The Q20 module is a 7-row x 6-column membrane matrix without diodes.
 * Scanning mirrors the stock i2c_puppet firmware: one column is driven
 * low at a time and the seven rows (pulled up) are read back. The
 * standalone "end" button on GP10 is not part of the membrane - it is
 * read directly and folded into the otherwise unused matrix cell [6][0],
 * which keeps the matrix a plain 7x6 for QMK and VIA.
 *
 * Debouncing is handled by QMK core (CUSTOM_MATRIX = lite).
 */

#include "bbq20kbd.h"
#include "gpio.h"
#include "matrix.h"
#include "wait.h"

#include <stdbool.h>
#include <stdint.h>

/* Settle time after asserting a column, for the membrane traces. */
#define COL_SETTLE_US 5

/* The button occupies the unused [6][0] cell of the membrane matrix. */
#define BTN_ROW 6
#define BTN_COL 0

static const pin_t col_pins[MATRIX_COLS] = MATRIX_COL_PINS;
static const pin_t row_pins[MATRIX_ROWS] = MATRIX_ROW_PINS;

void matrix_init_custom(void) {
    /* Rows are inputs with pull-ups (a pressed key pulls the row low
     * through the driven column). */
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        gpio_set_pin_input_high(row_pins[row]);
    }

    /* Columns idle as plain inputs, like the stock firmware. */
    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
        gpio_set_pin_input(col_pins[col]);
    }

    /* Standalone button, active low with pull-up. */
    gpio_set_pin_input_high(BBQ20_BTN_PIN);
}

bool matrix_scan_custom(matrix_row_t current_matrix[]) {
    bool changed = false;

    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
        /* Drive the column low. Set the output latch low *before* enabling
         * the output driver so the column never briefly drives high. */
        gpio_write_pin_low(col_pins[col]);
        gpio_set_pin_output(col_pins[col]);
        wait_us(COL_SETTLE_US);

        /* Read all rows: bit r set = key at (r, col) pressed. */
        matrix_row_t pressed_rows = 0;
        for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
            if (!gpio_read_pin(row_pins[row])) {
                pressed_rows |= (matrix_row_t)1 << row;
            }
        }

        /* Release the column the way the stock firmware does: drive it
         * high *before* letting it float. Switching an RP2040 pin straight
         * from output-low to input leaves the output latch low, so the
         * next column scan sees a phantom key in the same row. */
        gpio_write_pin_high(col_pins[col]);
        gpio_set_pin_input(col_pins[col]);

        /* Fold the column into the row-major matrix state. */
        const matrix_row_t mask = (matrix_row_t)1 << col;
        for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
            const bool pressed = (pressed_rows >> row) & 1;
            if (((current_matrix[row] & mask) != 0) != pressed) {
                current_matrix[row] ^= mask;
                changed = true;
            }
        }
    }

    /* Standalone button -> matrix cell [BTN_ROW][BTN_COL]. */
    const bool    btn_pressed = !gpio_read_pin(BBQ20_BTN_PIN);
    const matrix_row_t btn_mask = (matrix_row_t)1 << BTN_COL;
    if (((current_matrix[BTN_ROW] & btn_mask) != 0) != btn_pressed) {
        current_matrix[BTN_ROW] ^= btn_mask;
        changed = true;
    }

    return changed;
}
