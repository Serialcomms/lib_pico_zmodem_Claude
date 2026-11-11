/* tx_main.c - runs zmodem_send_file() on the host's stdin/stdout:
 *   zmodem_tx file1 file2 ...                                         */
#include "pico/stdlib.h"
#include "pico_zmodem_file_tx.h"

int main(int argc, char *argv[]) {
    bool sent = zmodem_send_file(argc - 1, (void **)&argv[1]);
    stdio_flush();
    return sent ? 0 : 1;
}
