#include "ring_buf.h"

void ring_buf_init(ring_buf_t *rb, uint8_t *storage, size_t size)
{
    rb->buf = storage;
    rb->size = size;
    rb->head = 0U;
    rb->tail = 0U;
}

bool ring_buf_is_empty(const ring_buf_t *rb)
{
    return (rb->head == rb->tail);
}

bool ring_buf_is_full(const ring_buf_t *rb)
{
    return (((rb->head + 1U) % rb->size) == rb->tail);
}

bool ring_buf_push(ring_buf_t *rb, uint8_t byte)
{
    size_t next = (rb->head + 1U) % rb->size;
    if (next == rb->tail) {
        return false;
    }
    rb->buf[rb->head] = byte;
    rb->head = next;
    return true;
}

bool ring_buf_pop(ring_buf_t *rb, uint8_t *out)
{
    if (rb->head == rb->tail) {
        return false;
    }
    *out = rb->buf[rb->tail];
    rb->tail = (rb->tail + 1U) % rb->size;
    return true;
}
