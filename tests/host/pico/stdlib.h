/* Host stand-in for the Pico SDK: just what lib_pico_zmodem uses. */
#ifndef HOST_PICO_STDLIB_H
#define HOST_PICO_STDLIB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef unsigned int uint;
typedef uint64_t absolute_time_t;

#define PICO_ERROR_TIMEOUT (-1)

int stdio_getchar(void);
int stdio_getchar_timeout_us(uint32_t timeout_us);
int stdio_putchar_raw(int c);
void stdio_flush(void);

absolute_time_t get_absolute_time(void);
absolute_time_t make_timeout_time_ms(uint32_t ms);
bool time_reached(absolute_time_t t);
int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to);
void busy_wait_ms(uint32_t ms);
void sleep_ms(uint32_t ms);

#endif
