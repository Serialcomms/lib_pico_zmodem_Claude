#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_crc_tables.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

extern zmodem_file_t receive_file;

// A binary header is   * ZDLE A  type P0 P1 P2 P3 crc16-hi crc16-lo
//                  or  * ZDLE C  type P0 P1 P2 P3 crc32 (low byte first)
// with every byte after the encoding letter ZDLE-escaped.

static bool receive_escaped_bytes(uint8_t *bytes, int count) {

  for (int i = 0; i < count; i++) {

    int value = zmodem_receive_zdle_escaped_value();

    if (value < 0 || value > 0xff) {

      dma_printf("BIN header, bad byte %04x at %i\r\n", value & 0xffff, i);

      return false;
    }

    bytes[i] = (uint8_t)value;
  }

  return true;
}

static bool bin_header_crc16_valid(const uint8_t bytes[7]) {

  uint16_t crc = 0;

  for (int i = 0; i < 7; i++) {

    crc = update_crc_16(crc, bytes[i]);
  }

  return crc == 0;
}

static bool bin_header_crc32_valid(const uint8_t bytes[9]) {

  uint32_t crc = 0xffffffff;

  for (int i = 0; i < 9; i++) {

    crc = update_crc_32(crc, bytes[i]);
  }

  return crc == ZMODEM_CRC32_RESIDUE;
}

static void store_checksum(const uint8_t *bytes, int count) {

  for (int i = 0; i < 4; i++) {

    receive_frame.frame_checksum_bytes[i] = (i < count) ? bytes[i] : 0;
  }
}

void zmodem_receive_frame_header_binary(int encoding_char) {

  bool crc32 = (encoding_char == Z_BIN32);

  int length = crc32 ? 9 : 7;

  uint8_t bytes[9];

  receive_frame.frame_encoding = (uint8_t)encoding_char;

  if (!receive_escaped_bytes(bytes, length)) {

    return;
  }

  store_checksum(&bytes[5], length - 5);

  bool valid = crc32 ? bin_header_crc32_valid(bytes) : bin_header_crc16_valid(bytes);

  if (!valid) {

    dma_printf("BIN header, CRC error\r\n");

    return;
  }

  zmodem_store_frame_header(bytes);

  receive_file.host_file_position = receive_frame.frame_position;

  receive_frame.frame_valid = true;
}
