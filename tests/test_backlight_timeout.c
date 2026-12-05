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

    puts("PASS test_backlight_timeout");
    return 0;
}
