/*
 * host_sdk.c - the Pico SDK calls lib_pico_zmodem makes, on Linux. The
 * serial line is stdin/stdout, so a test sender can drive the library
 * through pipes. dma_printf() logs to stderr when ZMODEM_LOG is set.
 */
#include <poll.h>
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "pico/stdlib.h"
#include "pico_dma_printf.h"

static unsigned char out_buffer[4096];
static size_t out_count;

void stdio_flush(void) {
    size_t done = 0;
    while (done < out_count) {
        ssize_t n = write(STDOUT_FILENO, out_buffer + done, out_count - done);
        if (n <= 0)
            exit(3);
        done += (size_t)n;
    }
    out_count = 0;
}

int stdio_putchar_raw(int c) {
    if (out_count == sizeof(out_buffer))
        stdio_flush();
    out_buffer[out_count++] = (unsigned char)c;
    return c;
}

/* Once the sender has gone the line is silent, as a real UART would be: a
 * blocking read then never returns, and the test sees the hang. */
static int read_byte(int timeout_ms) {
    static bool line_closed;
    struct pollfd p = { .fd = STDIN_FILENO, .events = POLLIN };
    unsigned char c;
    stdio_flush();
    if (line_closed) {
        if (timeout_ms < 0)
            for (;;)
                pause();
        usleep((useconds_t)timeout_ms * 1000u);
        return PICO_ERROR_TIMEOUT;
    }
    if (poll(&p, 1, timeout_ms) <= 0)
        return PICO_ERROR_TIMEOUT;
    if (read(STDIN_FILENO, &c, 1) != 1) {
        line_closed = true;
        return read_byte(timeout_ms);
    }
    return c;
}

int stdio_getchar(void) {
    return read_byte(-1);
}

int stdio_getchar_timeout_us(uint32_t timeout_us) {
    return read_byte((int)((timeout_us + 999) / 1000));
}

absolute_time_t get_absolute_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (absolute_time_t)ts.tv_sec * 1000000u + (absolute_time_t)ts.tv_nsec / 1000u;
}

absolute_time_t make_timeout_time_ms(uint32_t ms) {
    return get_absolute_time() + (absolute_time_t)ms * 1000u;
}

int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to) {
    return (int64_t)(to - from);
}

bool time_reached(absolute_time_t t) {
    return get_absolute_time() >= t;
}

void busy_wait_ms(uint32_t ms) {
    stdio_flush();
    usleep(ms * 1000u);
}

void sleep_ms(uint32_t ms) {
    busy_wait_ms(ms);
}

void status_led_set_state(bool on) {
    (void)on;
}

char get_printing_ascii_char(char c) {
    return (c >= 0x20 && c < 0x7f) ? c : '.';
}

void dma_printf(const char *format, ...) {
    static int enabled = -1;
    if (enabled < 0)
        enabled = getenv("ZMODEM_LOG") != NULL;
    if (!enabled)
        return;
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
}
