#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "backlight_timeout.h"

int main(void) {
    /* 0 disables the timeout. */
    assert(!bbq20_bkl_timeout_due(500000, 0, 0));

    /* Strictly greater-than: exactly 5 s is not due. */
    assert(!bbq20_bkl_timeout_due(4999, 0, 5));
    assert(!bbq20_bkl_timeout_due(5000, 0, 5));
    assert(bbq20_bkl_timeout_due(5001, 0, 5));

    /* Unsigned subtraction survives a 32-bit timer wrap. */
    assert(!bbq20_bkl_timeout_due(4000, 0xFFFFFFFFu, 5)); // 4001 ms elapsed
    assert(bbq20_bkl_timeout_due(6000, 0xFFFFFFFFu, 5));  // 6001 ms elapsed

    /* Post-timeout dim level: lowest non-zero level, never brighter. */
    assert(bbq20_bkl_dim_level(1, 8) == 1);
    assert(bbq20_bkl_dim_level(3, 8) == 3);
    assert(bbq20_bkl_dim_level(8, 2) == 2); // never brighten on timeout
    assert(bbq20_bkl_dim_level(0, 8) == 0); // 0 means "turn it off"
    assert(bbq20_bkl_dim_level(1, 0) == 0); // defensive: nothing to restore

    /* Pin the uint8_t contract: values above INT8_MAX must not go signed. */
    assert(bbq20_bkl_dim_level(200, 255) == 200);
    assert(bbq20_bkl_dim_level(255, 200) == 200);

    puts("PASS test_backlight_timeout");
    return 0;
}
