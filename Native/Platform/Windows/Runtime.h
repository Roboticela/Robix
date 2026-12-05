#ifndef ROBIX_WINDOWS_RUNTIME_H
#define ROBIX_WINDOWS_RUNTIME_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <stdint.h>
#include <stdio.h>

static int rx_platform_binary_input(void) { return _setmode(_fileno(stdin), _O_BINARY) != -1; }
static int rx_platform_stream_available(FILE *stream) {
    const int descriptor = _fileno(stream);
    return descriptor >= 0 && _get_osfhandle(descriptor) != -1;
}

static void *rx_platform_pin(size_t bytes) {
    void *address = VirtualAlloc(NULL, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (address && !VirtualLock(address, bytes)) {
        VirtualFree(address, 0, MEM_RELEASE);
        return NULL;
    }
    return address;
}

static void rx_platform_unpin(void *address, size_t bytes) {
    VirtualUnlock(address, bytes);
    VirtualFree(address, 0, MEM_RELEASE);
}

static uint64_t rx_platform_milliseconds(void) {
    LARGE_INTEGER ticks, frequency;
    if (!QueryPerformanceCounter(&ticks) || !QueryPerformanceFrequency(&frequency)) return 0;
    return (uint64_t)(ticks.QuadPart / frequency.QuadPart) * 1000u +
           (uint64_t)(ticks.QuadPart % frequency.QuadPart) * 1000u / (uint64_t)frequency.QuadPart;
}

static int rx_platform_has_console(void) {
    DWORD mode;
    return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) &&
           GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode);
}

static void rx_platform_enable_error_color(void) {
    DWORD mode;
    const HANDLE stream = GetStdHandle(STD_ERROR_HANDLE);
    if (GetConsoleMode(stream, &mode))
        SetConsoleMode(stream, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

#endif
