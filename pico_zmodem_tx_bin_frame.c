#include "pico/stdlib.h"

#include "pico_zmodem_base.h"
#include "pico_zmodem_crc_tables.h"
#include "pico_zmodem_tx_bin_frame.h"
#include "pico_zmodem_tx_zdle_values.h"

// A binary header is   * ZDLE A  type P0 P1 P2 P3 crc16-hi crc16-lo
//                  or  * ZDLE C  type P0 P1 P2 P3 crc32 (low byte first)
// with every byte after the letter ZDLE-escaped. Senders use them for
// ZFILE, ZDATA and ZEOF; the CRC chosen also applies to the subpackets after.

static void send_header_crc16(const uint8_t header[5]) {

    uint16_t crc = 0;

    for (int i = 0; i < 5; i++) {

        crc = update_crc_16(crc, header[i]);
    }

    crc = update_crc_16(crc, 0);
    crc = update_crc_16(crc, 0);

    send_zdle_escaped_char(crc >> 8);
    send_zdle_escaped_char(crc & 0xff);
}

static void send_header_crc32(const uint8_t header[5]) {

    uint32_t crc = 0xffffffff;

    for (int i = 0; i < 5; i++) {

        crc = update_crc_32(crc, header[i]);
    }

    crc = ~crc;

    for (int i = 0; i < 4; i++) {

        send_zdle_escaped_char((crc >> (8 * i)) & 0xff);
    }
}

void transmit_header_type_binary(const uint8_t header[5], bool crc32) {

    stdio_putchar_raw(Z_PAD);
    stdio_putchar_raw(Z_DLE);
    stdio_putchar_raw(crc32 ? Z_BIN32 : Z_BIN);

    for (int i = 0; i < 5; i++) {

        send_zdle_escaped_char(header[i]);
    }

    if (crc32) {

        send_header_crc32(header);

    } else {

        send_header_crc16(header);
    }
}

void transmit_binary_position_header(uint8_t frame_type, uint32_t file_position, bool crc32) {

    uint8_t header[5] = {
        frame_type,
        file_position & 0xff, (file_position >> 8) & 0xff,
        (file_position >> 16) & 0xff, (file_position >> 24) & 0xff
    };

    transmit_header_type_binary(header, crc32);
}

void transmit_binary_flags_header(uint8_t frame_type, uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3, bool crc32) {

    uint8_t header[5] = { frame_type, F3, F2, F1, F0 };

    transmit_header_type_binary(header, crc32);
}
