#ifndef C_PARSER_RING_BUFFER_H
#define C_PARSER_RING_BUFFER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RING_BUFFER_CAPACITY 512u

typedef struct {
    uint8_t data[RING_BUFFER_CAPACITY];
    size_t head;
    size_t tail;
    size_t count;
} ring_buffer_t;

void ring_buffer_init(ring_buffer_t* rb);
int ring_buffer_push(ring_buffer_t* rb, uint8_t byte);
size_t ring_buffer_write(ring_buffer_t* rb, const uint8_t* data, size_t len);
int ring_buffer_pop(ring_buffer_t* rb, uint8_t* byte);
int ring_buffer_peek(const ring_buffer_t* rb, size_t index, uint8_t* byte);
int ring_buffer_copy(const ring_buffer_t* rb, size_t index, uint8_t* out, size_t n);
size_t ring_buffer_count(const ring_buffer_t* rb);
size_t ring_buffer_space(const ring_buffer_t* rb);
void ring_buffer_drop(ring_buffer_t* rb, size_t n);

#ifdef __cplusplus
}
#endif

#endif
