#include "board.h"
#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

extern char _ebss[];
extern char _estack[];

static uint8_t* heap_ptr;

void* _sbrk(int incr) {
    uint8_t* prev;
    uint8_t* next;
    if (heap_ptr == 0) {
        heap_ptr = (uint8_t*)_ebss;
    }
    prev = heap_ptr;
    next = heap_ptr + incr;
    if ((uintptr_t)next >= ((uintptr_t)_estack - 2048u)) {
        errno = ENOMEM;
        return (void*)-1;
    }
    heap_ptr = next;
    return prev;
}

void _exit(int status) {
    (void)status;
    for (;;) {
    }
}

int _close(int fd) {
    (void)fd;
    return -1;
}

int _fstat(int fd, struct stat* st) {
    (void)fd;
    if (st != 0) {
        st->st_mode = S_IFCHR;
    }
    return 0;
}

int _isatty(int fd) {
    (void)fd;
    return 1;
}

int _lseek(int fd, int ptr, int dir) {
    (void)fd;
    (void)ptr;
    (void)dir;
    return 0;
}

int _read(int fd, char* buf, int len) {
    (void)fd;
    (void)buf;
    (void)len;
    return 0;
}

int _write(int fd, const char* buf, int len) {
    (void)fd;
    if (buf != 0 && len > 0) {
        uart_write((const uint8_t*)buf, (uint32_t)len);
    }
    return len;
}

int _kill(int pid, int sig) {
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}

int _getpid(void) {
    return 1;
}
