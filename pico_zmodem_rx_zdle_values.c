#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_rx_zdle_values.h"

// The sender cancels with five or more CAN (= ZDLE) bytes in a row; lrzsz
// sends ten. They are counted on the raw line, wherever they arrive.

static uint cancel_count;

int zmodem_rx_char(uint32_t timeout_us) {

    int c = stdio_getchar_timeout_us(timeout_us);

    cancel_count = (c == CAN) ? cancel_count + 1 : 0;

    return c;
}

bool zmodem_rx_cancel_received(void) {

    return cancel_count >= 5;
}

void zmodem_rx_cancel_reset(void) {

    cancel_count = 0;
}

static bool is_flow_control(int c) {

    return c == XON || c == XOFF || c == (XON | 0x80) || c == (XOFF | 0x80);
}

// XON and XOFF are always sent escaped inside ZMODEM data, so an unescaped
// one is flow control from the line and is skipped, as lrzsz does.

static int rx_char_skipping_flow_control(void) {

    int c;

    do {

        c = zmodem_rx_char(ZMODEM_RX_CHAR_TIMEOUT_US);

    } while (is_flow_control(c));

    return c;
}

static int zdle_escape_value(int c) {

    switch (c) {

        case Z_CRCE:
        case Z_CRCG:
        case Z_CRCQ:
        case Z_CRCW:    return 0x1000 + c;

        case Z_RUB0:    return 0x7f;
        case Z_RUB1:    return 0xff;

        default:        break;
    }

    // ZDLE escapes a byte by sending it with bit 6 set: 0x18 -> 'X', 0x90 -> 0xd0

    return ((c & 0x60) == 0x40) ? (c ^ 0x40) : ZDLE_BAD_ESCAPE;
}

int zmodem_convert_zdle_escaped_byte(void) {

    int c = rx_char_skipping_flow_control();

    while (c == CAN && !zmodem_rx_cancel_received()) {

        c = rx_char_skipping_flow_control();
    }

    if (zmodem_rx_cancel_received()) {

        return ZDLE_CANCELLED;
    }

    if (c == PICO_ERROR_TIMEOUT) {

        return ZDLE_TIMEOUT;
    }

    return zdle_escape_value(c);
}

int zmodem_receive_zdle_escaped_value(void) {

    int c = rx_char_skipping_flow_control();

    return (c == Z_DLE) ? zmodem_convert_zdle_escaped_byte() : c;
}
