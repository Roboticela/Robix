#ifndef ROBIX_POSIX_RUNTIME_H
#define ROBIX_POSIX_RUNTIME_H

#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include <stdint.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static int rx_platform_binary_input(void) { return 1; }
static int rx_platform_stream_available(FILE *stream) { return fcntl(fileno(stream), F_GETFD) != -1; }

static void *rx_platform_pin(size_t bytes) {
    void *address = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (address == MAP_FAILED) return NULL;
    if (mlock(address, bytes)) {
        munmap(address, bytes);
        return NULL;
    }
    return address;
}

static void rx_platform_unpin(void *address, size_t bytes) {
    munlock(address, bytes);
    munmap(address, bytes);
}

static uint64_t rx_platform_milliseconds(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

static int rx_platform_has_console(void) { return isatty(STDOUT_FILENO) && isatty(STDERR_FILENO); }
static void rx_platform_enable_error_color(void) {}

#endif
