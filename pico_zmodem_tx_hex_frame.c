#include "pico/stdlib.h"

#include "pico_zmodem_base.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_tx_zdle_values.h"

uint8_t tx_header_buffer[5];

/* CRC16 polynomial 0x1021, initial value 0x0000 */
static uint16_t tx_zmodem_calculate_crc16(uint16_t crc, uint8_t b) {
   
    crc ^= (uint16_t)b << 8;

    for (int i = 0; i < 8; i++) {

        crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : (crc << 1);
    }
       
    return crc;
}

static uint16_t tx_zmodem_crc16(const uint8_t *data, size_t len) {
    
    uint16_t crc = 0;

    for (size_t i = 0; i < len; ++i) {

        crc = tx_zmodem_calculate_crc16(crc, data[i]);
    }
    
    return crc;
}

static void tx_header_hex(uint8_t hex_byte) {

    char *tx_hex_digits = "0123456789abcdef";

    stdio_putchar_raw(tx_hex_digits[hex_byte >> 4]);
    stdio_putchar_raw(tx_hex_digits[hex_byte & 0x0f]);
}

void transmit_header_type_hex(uint8_t *header_data, size_t header_size) {

    uint header_data_index = 0;

    uint16_t CRC_CHECKSUM = 0;

    stdio_putchar_raw(Z_PAD);   // first  star character
    stdio_putchar_raw(Z_PAD);   // second star character
    stdio_putchar_raw(Z_DLE);   // data link escape
    stdio_putchar_raw(Z_HEX);   // hex frame, character B

    do {

        uint8_t header_byte = header_data[header_data_index];

        tx_header_hex(header_byte);

    } while (++header_data_index < header_size);

    CRC_CHECKSUM = tx_zmodem_crc16(header_data, header_size);

    tx_header_hex(CRC_CHECKSUM >> 8);
    
    tx_header_hex(CRC_CHECKSUM);

    stdio_putchar_raw(0x0d);    // Carriage Return
    stdio_putchar_raw(0x8a);    // Line Feed (ZDLE-escaped)

}

void update_tx_header_buffer(uint32_t file_position) {

    tx_header_buffer[ZP0] = (uint8_t)(file_position >> 0) & 0xff;
    tx_header_buffer[ZP1] = (uint8_t)(file_position >> 8) & 0xff;
    tx_header_buffer[ZP2] = (uint8_t)(file_position >> 16)  & 0xff;
    tx_header_buffer[ZP3] = (uint8_t)(file_position >> 24)  & 0xff;

}

void transmit_file_skip_header() {

    tx_header_buffer[0] = Z_SKIP;

    update_tx_header_buffer(0);

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_position_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_RPOS;
    
    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_ack_position_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_ACK;

    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    // stdio_putchar_raw(XON);     // not for Z_FIN or Z_ACK

}

void transmit_zrqinit_header() {

    tx_header_buffer[0] = Z_RQINIT;
    tx_header_buffer[1] = 0;
    tx_header_buffer[2] = 0;
    tx_header_buffer[3] = 0;
    tx_header_buffer[4] = 0;

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_zrinit_header(uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3) {

    tx_header_buffer[0] = Z_RINIT;
    tx_header_buffer[1] = F3;
    tx_header_buffer[2] = F2;
    tx_header_buffer[3] = F1;
    tx_header_buffer[4] = F0;

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 
    
}

void transmit_zfile_header(uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3) {

    tx_header_buffer[0] = Z_FILE;
    tx_header_buffer[1] = F3;
    tx_header_buffer[2] = F2;
    tx_header_buffer[3] = F1;
    tx_header_buffer[4] = F0;

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_zdata_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_DATA;
    
    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_fin_position_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_FIN;

    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    // stdio_putchar_raw(XON);     // not for Z_FIN or Z_ACK

}

void transmit_nak_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_NAK;

    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 

}

void transmit_zeof_header(uint32_t file_position) {

    tx_header_buffer[0] = Z_EOF;
    
    update_tx_header_buffer(file_position);

    transmit_header_type_hex(tx_header_buffer, 5);

    stdio_putchar_raw(XON);     // Transmission ON 


}

// Repeats the last header sent, for a ZNAK from the other end.

void transmit_last_header_again(void) {

    uint8_t frame_type = tx_header_buffer[0];

    transmit_header_type_hex(tx_header_buffer, 5);

    if (frame_type != Z_ACK && frame_type != Z_FIN) {

        stdio_putchar_raw(XON);
    }
}

// Aborts the session: five or more CAN, then backspaces to erase them from
// a terminal, as lrzsz does.

void transmit_cancel_sequence(void) {

    for (int i = 0; i < 8; i++) {

        stdio_putchar_raw(CAN);
    }

    for (int i = 0; i < 8; i++) {

        stdio_putchar_raw('\b');
    }
}
