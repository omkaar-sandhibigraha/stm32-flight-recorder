#ifndef RING_BUF_H
#define RING_BUF_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t *buf;
    size_t size;
    volatile size_t head;
    volatile size_t tail;
} ring_buf_t;

void ring_buf_init(ring_buf_t *rb, uint8_t *storage, size_t size);
bool ring_buf_is_empty(const ring_buf_t *rb);
bool ring_buf_is_full(const ring_buf_t *rb);
bool ring_buf_push(ring_buf_t *rb, uint8_t byte);
bool ring_buf_pop(ring_buf_t *rb, uint8_t *out);

#endif /* RING_BUF_H */
