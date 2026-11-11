#include "pico/stdlib.h"

#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_crc_tables.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

extern char get_printing_ascii_char(char test_char);

#define HEX_HEADER_DIGITS 14    // type, 4 info bytes, 2 CRC bytes; then CR LF [XON]

static bool is_hex_digit(int c) {

  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static bool receive_hex_digits(void) {

  receive_frame.frame_header_length = 0;

  for (int i = 0; i < HEX_HEADER_DIGITS; i++) {

    int c = zmodem_rx_char(ZMODEM_RX_CHAR_TIMEOUT_US);

    if (!is_hex_digit(c)) {

      dma_printf("HEX header, invalid character %02x at %i\r\n", c & 0xff, i);

      return false;
    }

    receive_frame.frame_info_bytes[i] = (uint8_t)c;
    receive_frame.frame_header_length = i + 1;
  }

  return true;
}

static void convert_hex_digits(uint8_t bytes[7]) {

  for (int i = 0; i < 7; i++) {

    bytes[i] = convert_ascii_char_pair_to_byte(receive_frame.frame_info_bytes[2 * i],
                                               receive_frame.frame_info_bytes[2 * i + 1]);
  }
}

static bool hex_header_crc_valid(const uint8_t bytes[7]) {

  uint16_t crc = 0;

  for (int i = 0; i < 7; i++) {

    crc = update_crc_16(crc, bytes[i]);
  }

  return crc == 0;
}

// A hex header ends with CR LF (the LF often with bit 7 set), then XON for
// most frame types. CR and LF must be read here: a subpacket may follow at
// once, as after ZFILE. The XON is skipped as flow control.

static void receive_hex_header_end(void) {

  for (int i = 0; i < 2; i++) {

    int c = zmodem_rx_char(ZMODEM_RX_CHAR_TIMEOUT_US);

    if ((c & 0x7f) == LF || c == PICO_ERROR_TIMEOUT) {

      return;
    }
  }
}

void zmodem_receive_frame_header_hex(void) {

  uint8_t bytes[7];

  receive_frame.frame_encoding = Z_HEX;

  if (!receive_hex_digits()) {

    return;
  }

  receive_hex_header_end();

  convert_hex_digits(bytes);

  receive_frame.frame_checksum_bytes[0] = bytes[5];
  receive_frame.frame_checksum_bytes[1] = bytes[6];
  receive_frame.frame_checksum_bytes[2] = 0;
  receive_frame.frame_checksum_bytes[3] = 0;

  if (!hex_header_crc_valid(bytes)) {

    dma_printf("HEX header, CRC error\r\n");

    return;
  }

  zmodem_store_frame_header(bytes);

  receive_frame.frame_valid = true;
}

void show_rx_hex_header_buffer(uint buffer_bytes) {

  uint8_t *payload = &receive_frame.frame_info_bytes[0];

  for (uint i = 0; i + 8 <= buffer_bytes && i + 8 <= sizeof(receive_frame.frame_info_bytes); i += 8) {

    dma_printf("zmodem hex header bytes received = %c%c%c%c%c%c%c%c\r\n",
      get_printing_ascii_char(payload[i + 0]), get_printing_ascii_char(payload[i + 1]),
      get_printing_ascii_char(payload[i + 2]), get_printing_ascii_char(payload[i + 3]),
      get_printing_ascii_char(payload[i + 4]), get_printing_ascii_char(payload[i + 5]),
      get_printing_ascii_char(payload[i + 6]), get_printing_ascii_char(payload[i + 7]));
  }
}
