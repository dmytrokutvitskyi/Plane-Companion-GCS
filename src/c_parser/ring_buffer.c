#include "ring_buffer.h"
#include <stddef.h>
#include <string.h>

void ring_buffer_init(ring_buffer_t* rb) {
    if (rb == NULL) {
        return;
    }
    rb->head = 0;
    rb->tail = 0;
    rb->count = 0;
}

int ring_buffer_push(ring_buffer_t* rb, uint8_t byte) {
    if (rb == NULL || rb->count >= RING_BUFFER_CAPACITY) {
        return -1;
    }
    rb->data[rb->head] = byte;
    rb->head = (rb->head + 1u) % RING_BUFFER_CAPACITY;
    rb->count += 1u;
    return 0;
}

size_t ring_buffer_write(ring_buffer_t* rb, const uint8_t* data, size_t len) {
    size_t space = 0;
    size_t n = 0;
    size_t first = 0;

    if (rb == NULL || (data == NULL && len != 0u)) {
        return 0;
    }
    space = RING_BUFFER_CAPACITY - rb->count;
    n = len < space ? len : space;
    if (n == 0u) {
        return 0;
    }
    first = RING_BUFFER_CAPACITY - rb->head;
    if (first > n) {
        first = n;
    }
    memcpy(&rb->data[rb->head], data, first);
    if (first < n) {
        memcpy(rb->data, data + first, n - first);
    }
    rb->head = (rb->head + n) % RING_BUFFER_CAPACITY;
    rb->count += n;
    return n;
}

int ring_buffer_pop(ring_buffer_t* rb, uint8_t* byte) {
    if (rb == NULL || byte == NULL || rb->count == 0u) {
        return -1;
    }
    *byte = rb->data[rb->tail];
    rb->tail = (rb->tail + 1u) % RING_BUFFER_CAPACITY;
    rb->count -= 1u;
    return 0;
}

int ring_buffer_peek(const ring_buffer_t* rb, size_t index, uint8_t* byte) {
    if (rb == NULL || byte == NULL || index >= rb->count) {
        return -1;
    }
    *byte = rb->data[(rb->tail + index) % RING_BUFFER_CAPACITY];
    return 0;
}

int ring_buffer_copy(const ring_buffer_t* rb, size_t index, uint8_t* out, size_t n) {
    size_t start = 0;
    size_t first = 0;

    if (rb == NULL || (out == NULL && n != 0u) || index > rb->count || n > rb->count - index) {
        return -1;
    }
    if (n == 0u) {
        return 0;
    }
    start = (rb->tail + index) % RING_BUFFER_CAPACITY;
    first = RING_BUFFER_CAPACITY - start;
    if (first > n) {
        first = n;
    }
    memcpy(out, &rb->data[start], first);
    if (first < n) {
        memcpy(out + first, rb->data, n - first);
    }
    return 0;
}

size_t ring_buffer_count(const ring_buffer_t* rb) {
    return rb == NULL ? 0u : rb->count;
}

size_t ring_buffer_space(const ring_buffer_t* rb) {
    return rb == NULL ? 0u : RING_BUFFER_CAPACITY - rb->count;
}

void ring_buffer_drop(ring_buffer_t* rb, size_t n) {
    if (rb == NULL || n == 0u || rb->count == 0u) {
        return;
    }
    if (n >= rb->count) {
        rb->tail = rb->head;
        rb->count = 0;
        return;
    }
    rb->tail = (rb->tail + n) % RING_BUFFER_CAPACITY;
    rb->count -= n;
}
