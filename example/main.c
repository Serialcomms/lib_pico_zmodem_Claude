// ZMODEM file transfer example: files on a SPIFFS volume in onboard flash,
// transfers over USB, debug output (dma_printf) on UART0, GPIO 0 and 1.
//
// Connect a terminal to the Pico's USB serial port (Minicom: /dev/ttyACM0)
// and type a command:
//
//   rz              receive files: then send from the terminal (Minicom: Ctrl-A S)
//   sz file ...     send files to the terminal
//   ls              list the files on the volume
//   rm file ...     remove files
//   df              volume size and space used

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"

#include "pico_dma_printf.h"
#include "pico_spiffs.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_file_tx.h"

#define DEBUG_UART      uart0
#define DEBUG_BAUD      115200
#define DEBUG_TX_PIN    0
#define DEBUG_RX_PIN    1

#define COMMAND_LENGTH  128
#define COMMAND_WORDS   9

// --- Start-up -------------------------------------------------------------------

static void start_debug_uart(void) {

    uart_init(DEBUG_UART, DEBUG_BAUD);

    gpio_set_function(DEBUG_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(DEBUG_RX_PIN, GPIO_FUNC_UART);

    dma_printf_init(DEBUG_UART);

    dma_printf("\r\nZMODEM example: debug output on UART0\r\n");
}

static void wait_for_usb_terminal(void) {

    while (!stdio_usb_connected()) {

        sleep_ms(100);
    }

    sleep_ms(250);      // let the terminal settle before the banner
}

static bool mount_volume(void) {

    int result = pico_spiffs_mount(PICO_SPIFFS_FORMAT_IF_BLANK);

    if (result != 0) {

        printf("Cannot mount the SPIFFS volume: %s\n", pico_spiffs_error_text(result));
    }

    return result == 0;
}

// --- Reading a command ------------------------------------------------------------

static bool is_backspace(int c) {

    return c == '\b' || c == 0x7f;
}

static size_t read_line(char *line, size_t size) {

    size_t length = 0;

    for (;;) {

        int c = getchar();

        if (c == '\r' || c == '\n') {

            putchar('\n');

            break;
        }

        if (is_backspace(c) && length > 0) {

            length -= 1;

            printf("\b \b");

        } else if (c >= ' ' && c < 0x7f && length < size - 1) {

            line[length++] = (char)c;

            putchar(c);
        }
    }

    line[length] = 0;

    return length;
}

static int split_words(char *line, char *words[], int max_words) {

    int count = 0;

    for (char *word = strtok(line, " \t"); word != NULL && count < max_words; word = strtok(NULL, " \t")) {

        words[count++] = word;
    }

    return count;
}

// --- Commands -------------------------------------------------------------------------

static void command_receive(void) {

    printf("Ready to receive: send from your terminal (Minicom: Ctrl-A S, zmodem)\n");

    bool received = zmodem_receive_file();

    printf("\n%s\n", received ? "All files received" : "Receive ended with errors (see debug output)");
}

static void command_send(int count, char *names[]) {

    if (count == 0) {

        printf("usage: sz file ...\n");

        return;
    }

    zmodem_send_file(count, (void **)names);   // prints its own summary
}

static void command_free_space(void) {

    uint32_t total = 0, used = 0;

    if (pico_spiffs_info(&total, &used) == 0) {

        printf("%lu KB used of %lu KB, %lu KB free\n", (unsigned long)(used / 1024),
            (unsigned long)(total / 1024), (unsigned long)((total - used) / 1024));
    }
}

static void command_list(void) {

    pico_spiffs_list();

    command_free_space();
}

static void command_remove(int count, char *names[]) {

    for (int i = 0; i < count; i++) {

        if (remove(names[i]) != 0) {

            printf("%s: %s\n", names[i], strerror(errno));
        }
    }
}

static void command_help(void) {

    printf("rz            receive files (then send from the terminal)\n");
    printf("sz file ...   send files to the terminal\n");
    printf("ls            list files\n");
    printf("rm file ...   remove files\n");
    printf("df            space used and free\n");
}

static void run_command(int count, char *words[]) {

    const char *command = words[0];

    if (strcmp(command, "rz") == 0) {

        command_receive();

    } else if (strcmp(command, "sz") == 0) {

        command_send(count - 1, &words[1]);

    } else if (strcmp(command, "ls") == 0) {

        command_list();

    } else if (strcmp(command, "rm") == 0) {

        command_remove(count - 1, &words[1]);

    } else if (strcmp(command, "df") == 0) {

        command_free_space();

    } else {

        command_help();
    }
}

int main(void) {

    stdio_init_all();

    start_debug_uart();

    wait_for_usb_terminal();

    printf("\nPico ZMODEM example. Type help for commands.\n");

    if (!mount_volume()) {

        return 1;
    }

    char line[COMMAND_LENGTH];
    char *words[COMMAND_WORDS];

    for (;;) {

        printf("> ");

        read_line(line, sizeof(line));

        int count = split_words(line, words, COMMAND_WORDS);

        if (count > 0) {

            run_command(count, words);
        }
    }
}
