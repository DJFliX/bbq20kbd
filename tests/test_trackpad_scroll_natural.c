#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "trackpad_scroll.h"

int main(void) {
    bbq20_scroll_state_t state = {0};
    bbq20_scroll_result_t out  = {0};

    /* config.h enables natural scrolling: wheel steps oppose pointer deltas. */
    bbq20_scroll_convert(8, 8, true, &state, &out);
    assert(out.x == 0);
    assert(out.y == 0);
    assert(out.h == 0);
    assert(out.v == 0);
    assert(state.h_remainder == 8);
    assert(state.v_remainder == 8);

    bbq20_scroll_convert(8, 8, true, &state, &out);
    assert(out.h == -1);
    assert(out.v == -1);

    bbq20_scroll_convert(-8, -8, true, &state, &out);
    assert(out.h == 0);
    assert(out.v == 0);

    bbq20_scroll_convert(-8, -8, true, &state, &out);
    assert(out.h == 1);
    assert(out.v == 1);

    puts("PASS test_trackpad_scroll_natural");
    return 0;
}
