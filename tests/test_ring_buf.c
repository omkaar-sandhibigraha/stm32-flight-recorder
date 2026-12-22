#include <assert.h>
#include <stdio.h>
#include "../firmware/Core/Inc/ring_buf.h"

int main(void)
{
    uint8_t storage[4];
    ring_buf_t rb;
    uint8_t val = 0;

    ring_buf_init(&rb, storage, sizeof(storage));
    assert(ring_buf_is_empty(&rb));
    assert(!ring_buf_is_full(&rb));
    assert(!ring_buf_pop(&rb, &val));

    assert(ring_buf_push(&rb, 10));
    assert(ring_buf_push(&rb, 20));
    assert(ring_buf_push(&rb, 30));
    assert(ring_buf_is_full(&rb));
    assert(!ring_buf_push(&rb, 40));

    assert(ring_buf_pop(&rb, &val) && val == 10);
    assert(ring_buf_pop(&rb, &val) && val == 20);

    assert(ring_buf_push(&rb, 40));
    assert(ring_buf_push(&rb, 50));
    assert(ring_buf_is_full(&rb));

    assert(ring_buf_pop(&rb, &val) && val == 30);
    assert(ring_buf_pop(&rb, &val) && val == 40);
    assert(ring_buf_pop(&rb, &val) && val == 50);
    assert(ring_buf_is_empty(&rb));

    printf("All ring_buf tests PASSED!\n");
    return 0;
}
