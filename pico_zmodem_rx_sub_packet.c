#include "pico/stdlib.h"
#include "string.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_crc_tables.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_rx_zdle_values.h"

// A subpacket is up to Z_MAXSPLEN data bytes, then ZDLE and a frame-end
// letter (h i j k), then a CRC-16 (high byte first) or a CRC-32 (low byte
// first), all ZDLE-escaped. The CRC covers the data and the frame-end letter.
// CRC-32 is used when the frame header was a 'C' binary header.

zmodem_subpacket_t receive_subpacket;

static bool subpacket_uses_crc32(void) {

  return receive_frame.frame_encoding == Z_BIN32;
}

static void reset_receive_subpacket(void) {

  receive_subpacket.type_number = 0;
  receive_subpacket.payload_size = 0;
  receive_subpacket.payload_offset = 0;
  receive_subpacket.payload_full = false;
  receive_subpacket.nak_rejected = false;
  receive_subpacket.subpacket_end = false;
  receive_subpacket.data_frame_end = false;
  receive_subpacket.ack_expected = false;
  receive_subpacket.frame_continues = false;
  receive_subpacket.timeout = false;
  receive_subpacket.crc_valid = false;
  receive_subpacket.cancelled = false;
  receive_subpacket.CRC16 = 0;
  receive_subpacket.CRC32 = 0xffffffff;
}

static void update_receive_crc(uint8_t byte) {

  if (subpacket_uses_crc32()) {

    receive_subpacket.CRC32 = update_crc_32(receive_subpacket.CRC32, byte);

  } else {

    receive_subpacket.CRC16 = update_crc_16(receive_subpacket.CRC16, byte);
  }
}

static void store_payload_byte(uint8_t byte) {

  if (receive_subpacket.payload_size < Z_MAXSPLEN) {

    receive_subpacket.payload_bytes[receive_subpacket.payload_size] = (char)byte;
    receive_subpacket.payload_size += 1;
    receive_subpacket.payload_offset += 1;
    update_receive_crc(byte);

  } else {

    receive_subpacket.payload_full = true;   // longer than ZMODEM allows: an error

    dma_printf("zmodem subpacket, more than %i data bytes\r\n", Z_MAXSPLEN);
  }
}

static void set_frame_end(uint8_t frame_end) {

  receive_subpacket.type_number = frame_end;
  receive_subpacket.subpacket_end = true;
  receive_subpacket.ack_expected = (frame_end == Z_CRCQ || frame_end == Z_CRCW);
  receive_subpacket.data_frame_end = (frame_end == Z_CRCE || frame_end == Z_CRCW);
  receive_subpacket.frame_continues = !receive_subpacket.data_frame_end;
  update_receive_crc(frame_end);
}

static bool receive_checksum_byte(int index) {

  int value = zmodem_receive_zdle_escaped_value();

  if (value < 0 || value > 0xff) {

    receive_subpacket.timeout = (value == ZDLE_TIMEOUT);
    receive_subpacket.cancelled = (value == ZDLE_CANCELLED);

    return false;
  }

  receive_subpacket.checksum_bytes[index] = (char)value;

  update_receive_crc((uint8_t)value);

  return true;
}

static void receive_subpacket_checksum(void) {

  int length = subpacket_uses_crc32() ? 4 : 2;

  for (int i = 0; i < length; i++) {

    if (!receive_checksum_byte(i)) {

      return;
    }
  }

  receive_subpacket.crc_valid = subpacket_uses_crc32()
                              ? (receive_subpacket.CRC32 == ZMODEM_CRC32_RESIDUE)
                              : (receive_subpacket.CRC16 == 0);

  if (!receive_subpacket.crc_valid) {

    dma_printf("zmodem subpacket, CRC error, %i bytes\r\n", receive_subpacket.payload_size);
  }
}

// Returns false once the subpacket has ended, well or badly.

static bool handle_subpacket_value(int value) {

  switch (value) {

    case ZDLE_FRAME_END_CRCE:   set_frame_end(Z_CRCE);  receive_subpacket_checksum();  return false;
    case ZDLE_FRAME_END_CRCG:   set_frame_end(Z_CRCG);  receive_subpacket_checksum();  return false;
    case ZDLE_FRAME_END_CRCQ:   set_frame_end(Z_CRCQ);  receive_subpacket_checksum();  return false;
    case ZDLE_FRAME_END_CRCW:   set_frame_end(Z_CRCW);  receive_subpacket_checksum();  return false;

    case ZDLE_TIMEOUT:

      receive_subpacket.timeout = true;
      dma_printf("zmodem subpacket, timeout after %i bytes\r\n", receive_subpacket.payload_size);
      return false;

    case ZDLE_CANCELLED:

      receive_subpacket.cancelled = true;
      dma_printf("zmodem subpacket, sender cancelled\r\n");
      return false;

    case ZDLE_BAD_ESCAPE:

      dma_printf("zmodem subpacket, bad ZDLE escape\r\n");
      return false;

    default:

      store_payload_byte((uint8_t)value);
      return !receive_subpacket.payload_full;
  }
}

void zmodem_receive_sub_packet(void) {

  reset_receive_subpacket();

  while (handle_subpacket_value(zmodem_receive_zdle_escaped_value())) {

  }

  receive_subpacket.payload_bytes[receive_subpacket.payload_size] = 0;   // so text can be parsed
}

bool zmodem_sub_packet_good(void) {

  return receive_subpacket.subpacket_end && receive_subpacket.crc_valid &&
         !receive_subpacket.payload_full && !receive_subpacket.timeout &&
         !receive_subpacket.cancelled;
}
