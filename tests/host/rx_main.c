/* rx_main.c - runs zmodem_receive_file() on the host's stdin/stdout. */
#include "pico/stdlib.h"
#include "pico_zmodem_file_rx.h"

int main(void) {
    zmodem_receive_file();
    stdio_flush();
    return 0;
}
