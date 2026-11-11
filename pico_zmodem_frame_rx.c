#include "pico/stdlib.h"
#include "pico/time.h"

#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

zmodem_frame_t receive_frame;

// Frames start   * * ZDLE B   (hex header)   or   * ZDLE A / C   (binary header).
// Anything else on the line between frames is skipped.

int wait_for_frame_start_zpad(int timeout_ms) {

  absolute_time_t frame_header_timeout = make_timeout_time_ms(timeout_ms);

  int start_char;

  do {

    start_char = zmodem_rx_char(10 * 1000);

    if (zmodem_rx_cancel_received()) {

      return ZDLE_CANCELLED;
    }

  } while (start_char != Z_PAD && !time_reached(frame_header_timeout));

  return (start_char == Z_PAD) ? Z_PAD : PICO_ERROR_TIMEOUT;
}

// The header's four info bytes are flags (ZF3..ZF0) or a file position
// (ZP0..ZP3, low byte first), depending on the frame type: keep both.

void zmodem_store_frame_header(const uint8_t header[5]) {

  receive_frame.frame_type_number = header[0];

  for (int i = 0; i < 4; i++) {

    receive_frame.frame_header_flags[i] = header[i + 1];
    receive_frame.frame_file_position[i] = header[i + 1];
  }

  receive_frame.frame_position = (uint32_t)header[1] | (uint32_t)header[2] << 8 |
                                 (uint32_t)header[3] << 16 | (uint32_t)header[4] << 24;
}

static void reset_receive_frame(void) {

  receive_frame.frame_valid = false;
  receive_frame.frame_timeout = false;
  receive_frame.frame_type_number = Z_INVALID;
  receive_frame.frame_position = 0;
}

static int rx_char_after_zpads(void) {

  int c;

  do {

    c = zmodem_rx_char(ZMODEM_RX_CHAR_TIMEOUT_US);

  } while (c == Z_PAD);

  return c;
}

static bool is_frame_encoding(int c) {

  return c == Z_HEX || c == Z_BIN || c == Z_BIN32;
}

static int milliseconds_until(absolute_time_t t) {

  int64_t us = absolute_time_diff_us(get_absolute_time(), t);

  return (us > 0) ? (int)(us / 1000) + 1 : 0;
}

// After a ZPAD: returns the encoding letter, ZDLE_CANCELLED, or 0 if this
// was not the start of a header.

static int frame_start_after_zpad(void) {

  if (rx_char_after_zpads() != Z_DLE) {

    return zmodem_rx_cancel_received() ? ZDLE_CANCELLED : 0;
  }

  int c = zmodem_rx_char(ZMODEM_RX_CHAR_TIMEOUT_US);

  if (zmodem_rx_cancel_received()) {

    return ZDLE_CANCELLED;
  }

  return is_frame_encoding(c) ? c : 0;
}

// Waits for   ZPAD [ZPAD] ZDLE encoding-letter   and returns the letter.
// A '*' in the middle of data is not a header start: such noise is skipped,
// not counted as an error, as lrzsz does.

static int wait_for_frame_start(int timeout_ms) {

  absolute_time_t frame_header_timeout = make_timeout_time_ms(timeout_ms);

  do {

    int c = wait_for_frame_start_zpad(milliseconds_until(frame_header_timeout));

    if (c != Z_PAD) {

      return c;       // timeout or cancelled
    }

    c = frame_start_after_zpad();

    if (c != 0) {

      return c;
    }

  } while (!time_reached(frame_header_timeout));

  return PICO_ERROR_TIMEOUT;
}

static void receive_header(int encoding_char) {

  if (encoding_char == Z_HEX) {

    zmodem_receive_frame_header_hex();

  } else {

    zmodem_receive_frame_header_binary(encoding_char);
  }
}

static void receive_frame_from_start(int start_char);

void zmodem_rx_frame_header(int timeout_ms) {

  reset_receive_frame();

  receive_frame_from_start(wait_for_frame_start(timeout_ms));
}

// For a caller that has already read the first ZPAD, such as a sender
// checking for a ZRPOS between subpackets.

void zmodem_rx_frame_header_after_zpad(void) {

  reset_receive_frame();

  int start_char = frame_start_after_zpad();

  receive_frame_from_start(start_char == 0 ? PICO_ERROR_TIMEOUT : start_char);

  if (receive_frame.frame_type_number == Z_TIMEOUT) {

    receive_frame.frame_type_number = Z_INVALID;
  }
}

static void receive_frame_from_start(int start_char) {

  if (start_char == ZDLE_CANCELLED) {

    receive_frame.frame_type_number = Z_CAN;

  } else if (start_char == PICO_ERROR_TIMEOUT) {

    receive_frame.frame_timeout = true;
    receive_frame.frame_type_number = Z_TIMEOUT;

  } else {

    receive_header(start_char);
  }

  if (zmodem_rx_cancel_received()) {

    receive_frame.frame_type_number = Z_CAN;

  } else if (!receive_frame.frame_valid && !receive_frame.frame_timeout) {

    receive_frame.frame_type_number = Z_INVALID;
  }
}
