/* Host PC unit tests for the SPSC ring buffer (firmware/Core/Src/ring_buf.c).
 *
 * Build & run from repo root:
 *   gcc -Wall -Wextra -Wshadow -Wconversion -fsanitize=address,undefined \
 *       -Ifirmware/Core/Inc firmware/Core/Src/ring_buf.c tests/test_ring_buf.c \
 *       -o tests/test_ring_buf && ./tests/test_ring_buf
 */
#include <assert.h>
#include <stdio.h>
#include "../firmware/Core/Inc/ring_buf.h"

int main(void)
{
    uint8_t storage[4];  /* 4-byte backing array -> 3 usable slots (1 kept empty) */
    ring_buf_t rb;
    uint8_t val = 0;

    /* 1. Initial empty state & pop guard */
    ring_buf_init(&rb, storage, sizeof(storage));
    assert(ring_buf_is_empty(&rb));
    assert(!ring_buf_is_full(&rb));
    assert(!ring_buf_pop(&rb, &val));

    /* 2. Fill to capacity (3 items) & reject overflow */
    assert(ring_buf_push(&rb, 10));
    assert(ring_buf_push(&rb, 20));
    assert(ring_buf_push(&rb, 30));
    assert(ring_buf_is_full(&rb));
    assert(!ring_buf_push(&rb, 40));

    /* 3. Pop 2 items, then push 2 more to exercise modulo wrap-around */
    assert(ring_buf_pop(&rb, &val) && val == 10);
    assert(ring_buf_pop(&rb, &val) && val == 20);

    assert(ring_buf_push(&rb, 40));
    assert(ring_buf_push(&rb, 50));
    assert(ring_buf_is_full(&rb));

    /* 4. Drain remaining items and verify strict FIFO ordering */
    assert(ring_buf_pop(&rb, &val) && val == 30);
    assert(ring_buf_pop(&rb, &val) && val == 40);
    assert(ring_buf_pop(&rb, &val) && val == 50);
    assert(ring_buf_is_empty(&rb));

    printf("All ring_buf tests PASSED!\n");
    return 0;
}
