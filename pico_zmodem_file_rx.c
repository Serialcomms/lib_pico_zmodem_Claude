#include "pico/stdlib.h"
#include "pico/printf.h"
#include "string.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_file_info.h"
#include "pico_zmodem_rx_file_data.h"
#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_rx_zdle_values.h"
#include "pico_zmodem_tx_hex_frame.h"

// VERY IMPORTANT FOR USE ON RASPBERRY PICO SDK OR OTHER NON-OPERATING-SYSTEM DEVICE
// =================================================================================
//
// The Pico cannot receive while it writes to flash: a flash write blocks
// for milliseconds, longer than the UART FIFO lasts. So ZRINIT does not set
// ZF0_CANOVIO, and gives a receive buffer of ZM_MAX_DATA_LEN bytes in ZP0/ZP1.
// The sender must then stop after each ZM_MAX_DATA_LEN bytes and wait for a
// ZACK, which the Pico sends after the data is in flash. ZF0_CANFDX also lets
// a sender use Z_CRCQ windowing (sz -w 1024).
//
// Plain  sz file  should then work; if a sender ignores the buffer size,
// use  sz -w 1024 file  as before.

#define ZM_MAX_DATA_LEN 1024

const uint8_t ZF0_FLAGS = ZF0_CANFDX | ZF0_CANFC32;
const uint8_t ZF1_FLAGS = 0;
const uint8_t ZF2_FLAGS = (ZM_MAX_DATA_LEN >> 8) & 0xff;    // ZP1: buffer size, high byte
const uint8_t ZF3_FLAGS = (ZM_MAX_DATA_LEN & 0xff);         // ZP0: buffer size, low byte

const uint start_timeout_seconds = 30;      // for the sender to start
const uint idle_timeout_seconds = 10;       // silence once the session has started
const uint error_limit = 50;                // errors in a row before giving up
const uint frame_header_wait_milliseconds = 1000;

typedef enum {
  SESSION_RUNNING,
  SESSION_FINISHED,         // ZFIN received
  SESSION_CANCELLED,        // sender sent CAN CAN CAN CAN CAN
  SESSION_ABORTED,          // the Pico gave up (errors, or flash write failed)
  SESSION_TIMED_OUT,
} zmodem_session_state_t;

static zmodem_session_state_t session_state;
static bool session_started;
static bool file_failed;
static uint timeouts_remaining;
static uint errors_remaining;

uint zmodem_files_received;
uint zmodem_files_remaining;

extern char get_printing_ascii_char(char test_char);

zmodem_file_t receive_file;

// --- Shared with the ZFILE and ZDATA handlers ---------------------------------

void zmodem_receive_progress(void) {

  errors_remaining = error_limit;
}

void zmodem_close_and_remove_partial_file(void) {

  if (receive_file.pico_file != NULL) {

    fclose(receive_file.pico_file);

    receive_file.pico_file = NULL;

    remove(receive_file.host_file_name);

    dma_printf("zmodem receive, removed partial file %s\r\n", receive_file.host_file_name);
  }
}

void zmodem_receive_abort(const char *reason) {

  dma_printf("zmodem receive aborted: %s\r\n", reason);

  transmit_cancel_sequence();

  zmodem_close_and_remove_partial_file();

  session_state = SESSION_ABORTED;
}

void zmodem_receive_error(void) {

  if (errors_remaining > 0) {

    errors_remaining -= 1;
  }

  if (errors_remaining == 0) {

    zmodem_receive_abort("too many errors");
  }
}

void zmodem_receive_cancelled(void) {

  dma_printf("zmodem receive, sender cancelled the session\r\n");

  zmodem_close_and_remove_partial_file();

  session_state = SESSION_CANCELLED;
}

// --- Frame handlers -----------------------------------------------------------

static bool file_in_progress(void) {

  return receive_file.pico_file != NULL;
}

static void send_zrinit(void) {

  transmit_zrinit_header(ZF0_FLAGS, ZF1_FLAGS, ZF2_FLAGS, ZF3_FLAGS);
}

// Silence: if a file is open the sender may be waiting for a lost ZACK, so
// ask for the data again from where the Pico is; otherwise offer ZRINIT again.

static void frame_z_timeout(void) {

  if (timeouts_remaining > 0) {

    timeouts_remaining -= 1;
  }

  if (timeouts_remaining == 0) {

    dma_printf("zmodem receive, timed out\r\n");

    zmodem_close_and_remove_partial_file();

    session_state = SESSION_TIMED_OUT;

  } else if (file_in_progress()) {

    transmit_position_header(receive_file.pico_file_position);

  } else {

    send_zrinit();
  }
}

static void frame_z_request_init(void) {

  send_zrinit();
}

// ZSINIT carries the sender's attention string in a subpacket; it is not
// needed here, but must be read and acknowledged.

static void frame_z_send_init(void) {

  zmodem_receive_sub_packet();

  if (zmodem_sub_packet_good()) {

    transmit_ack_position_header(1);

  } else {

    zmodem_receive_error();

    transmit_nak_header(0);
  }
}

// ZEOF gives the file's length. If the Pico has less, data was lost: ask for
// it again. A ZEOF for a file already closed means our ZRINIT was lost.

static void frame_z_file_end(void) {

  if (!file_in_progress()) {

    send_zrinit();

  } else if (receive_frame.frame_position != receive_file.pico_file_position) {

    dma_printf("zmodem ZEOF at %u, but the Pico has %u bytes\r\n",
      receive_frame.frame_position, receive_file.pico_file_position);

    zmodem_receive_error();

    transmit_position_header(receive_file.pico_file_position);

  } else {

    zmodem_close_received_file();
  }
}

static void frame_z_finish(void) {

  transmit_fin_position_header(0);

  session_state = SESSION_FINISHED;
}

// The sender could not read our last header: send it again.

static void frame_z_nak(void) {

  zmodem_receive_error();

  transmit_last_header_again();
}

static void frame_z_invalid(void) {

  zmodem_receive_error();

  if (!file_in_progress()) {

    send_zrinit();
  }

  // During a file, the timeout asks for the data again: answering every
  // garbled header with ZRPOS would make the sender restart over and over.
}

static void frame_z_unknown(void) {

  char *frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

  dma_printf("zmodem receive, ignoring frame type %s (%u)\r\n", frame_type, receive_frame.frame_type_number);
}

static void handle_frame(void) {

  switch (receive_frame.frame_type_number) {

    case Z_TIMEOUT:   frame_z_timeout();          break;
    case Z_RQINIT:    frame_z_request_init();     break;
    case Z_SINIT:     frame_z_send_init();        break;
    case Z_FILE:      frame_z_file_info();        break;
    case Z_DATA:      frame_z_file_data();        break;
    case Z_EOF:       frame_z_file_end();         break;
    case Z_FIN:       frame_z_finish();           break;
    case Z_NAK:       frame_z_nak();              break;
    case Z_CAN:       zmodem_receive_cancelled(); break;
    case Z_INVALID:   frame_z_invalid();          break;

    default:          frame_z_unknown();          break;
  }
}

// --- Session ------------------------------------------------------------------

static void start_receive_session(void) {

  session_state = SESSION_RUNNING;
  session_started = false;
  file_failed = false;
  timeouts_remaining = start_timeout_seconds;
  errors_remaining = error_limit;
  zmodem_files_received = 0;
  zmodem_files_remaining = 0;
  receive_file.pico_file = NULL;

  zmodem_rx_cancel_reset();

  send_zrinit();      // a sender already waiting starts at once
}

static void note_frame_received(void) {

  if (receive_frame.frame_type_number == Z_TIMEOUT || receive_frame.frame_type_number == Z_INVALID) {

    return;
  }

  session_started = true;

  timeouts_remaining = idle_timeout_seconds;
}

// After ZFIN the sender sends "OO" (over and out). Not every sender does,
// so wait only briefly.

static void receive_over_and_out(void) {

  for (int i = 0; i < 2; i++) {

    int c = zmodem_rx_char(500 * 1000);

    if (c != 'O') {

      break;
    }
  }
}

static void zmodem_receive_complete(void) {

  char *last_frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

  dma_printf("zmodem complete, state %i, last frame %s, files received %u\r\n",
    session_state, last_frame_type, zmodem_files_received);
}

bool zmodem_receive_file(void) {

  start_receive_session();

  dma_printf("Zmodem receive starting, waiting %u s for the sender\r\n", start_timeout_seconds);

  do {

    zmodem_rx_frame_header(frame_header_wait_milliseconds);

    note_frame_received();

    handle_frame();

  } while (session_state == SESSION_RUNNING);

  if (session_state == SESSION_FINISHED) {

    receive_over_and_out();
  }

  zmodem_close_and_remove_partial_file();     // ZFIN in the middle of a file

  zmodem_receive_complete();

  return session_state == SESSION_FINISHED && !file_failed;
}

// --- File completion, used by the ZEOF handler -------------------------------

void zmodem_close_received_file(void) {

  bool closed = (fclose(receive_file.pico_file) == 0);

  receive_file.pico_file = NULL;

  if (!closed) {

    remove(receive_file.host_file_name);

    file_failed = true;

    zmodem_receive_abort("closing the file failed (volume full?)");

    return;
  }

  zmodem_files_received += 1;

  zmodem_receive_progress();

  dma_printf("zmodem received %s, %u bytes\r\n", receive_file.host_file_name, receive_file.pico_file_position);

  send_zrinit();
}

void zmodem_note_file_failed(void) {

  file_failed = true;
}

// --- Debug display ------------------------------------------------------------

void zmodem_show_bin_frame_file_data(void) {

  dma_printf("zmodem receive, sender file name = %s, %u bytes\r\n",
    receive_file.host_file_name, receive_file.host_file_size);

  show_rx_bin_payload_buffer(48);
}

void show_rx_bin_payload_buffer(uint buffer_bytes) {

  char *payload = &receive_subpacket.payload_bytes[0];

  for (uint i = 0; i + 8 <= buffer_bytes && i + 8 <= Z_MAXSPLEN; i += 8) {

    dma_printf("zmodem payload bytes = %02x %02x %02x %02x %02x %02x %02x %02x  %c%c%c%c%c%c%c%c\r\n",
      payload[i + 0] & 0xff, payload[i + 1] & 0xff, payload[i + 2] & 0xff, payload[i + 3] & 0xff,
      payload[i + 4] & 0xff, payload[i + 5] & 0xff, payload[i + 6] & 0xff, payload[i + 7] & 0xff,
      get_printing_ascii_char(payload[i + 0]), get_printing_ascii_char(payload[i + 1]),
      get_printing_ascii_char(payload[i + 2]), get_printing_ascii_char(payload[i + 3]),
      get_printing_ascii_char(payload[i + 4]), get_printing_ascii_char(payload[i + 5]),
      get_printing_ascii_char(payload[i + 6]), get_printing_ascii_char(payload[i + 7]));
  }
}
