#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "trackpad_scroll.h"

int main(void) {
    bbq20_scroll_state_t state = {0};
    bbq20_scroll_result_t out  = {0};

    /* Pointer mode: deltas pass through, no wheel output, no accumulator. */
    bbq20_scroll_convert(9, -4, false, &state, &out);
    assert(out.x == 9);
    assert(out.y == -4);
    assert(out.h == 0);
    assert(out.v == 0);
    assert(state.h_remainder == 0);
    assert(state.v_remainder == 0);

    /* Scroll mode: sub-step motion is accumulated, not discarded. Natural
     * scrolling inverts the wheel axes relative to pointer deltas. */
    bbq20_scroll_convert(8, 8, true, &state, &out);
    assert(out.x == 0);
    assert(out.y == 0);
    assert(out.h == 0);
    assert(out.v == 0);
    assert(state.h_remainder == 8);
    assert(state.v_remainder == 8);

    bbq20_scroll_convert(8, 8, true, &state, &out);
    assert(out.x == 0);
    assert(out.y == 0);
    assert(out.h == -1);
    assert(out.v == -1);
    assert(state.h_remainder == 0);
    assert(state.v_remainder == 0);

    /* Negative deltas produce positive wheel steps. */
    bbq20_scroll_convert(-8, -8, true, &state, &out);
    assert(out.h == 0);
    assert(out.v == 0);
    bbq20_scroll_convert(-8, -8, true, &state, &out);
    assert(out.h == 1);
    assert(out.v == 1);

    /* Large deltas clamp to the signed 8-bit wheel range, then invert. */
    bbq20_scroll_convert(4000, -4000, true, &state, &out);
    assert(out.h == -127);
    assert(out.v == 127);

    puts("PASS test_trackpad_scroll");
    return 0;
}
