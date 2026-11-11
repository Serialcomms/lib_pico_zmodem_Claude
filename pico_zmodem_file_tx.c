#include "stdio.h"
#include "errno.h"
#include "string.h"
#include "pico/stdlib.h"
#include "pico/printf.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_tx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_zdle_values.h"
#include "pico_zmodem_tx_bin_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_tx_sub_packet.h"

// Sending files
// =============
//
// 1. ZRQINIT until the receiver answers ZRINIT, which gives its capabilities.
// 2. For each file: ZFILE + file information, until the receiver answers
//    ZRPOS (start here) or ZSKIP.
// 3. ZDATA and subpackets of up to 1 KB. Subpacket ends follow the receiver:
//    ZCRCW (wait for ZACK) when it has a buffer size or cannot receive while
//    writing (no CANOVIO), else ZCRCG streaming. A ZRPOS from the receiver,
//    at any point, means: seek there and send again from that position.
// 4. ZEOF, until the receiver answers ZRINIT (file stored) or ZRPOS.
// 5. ZFIN, the receiver's ZFIN, then "OO".

#define TX_BLOCK_LENGTH 1024

extern zmodem_subpacket_t send_subpacket;

zmodem_file_t send_file;
zmodem_transfer_peer_t zmodem_sender;
zmodem_transfer_peer_t zmodem_receiver;

const uint receiver_start_seconds = 20;     // for the receiver to answer ZRQINIT
const uint reply_wait_milliseconds = 5000;  // for ZRPOS after ZFILE, ZRINIT after ZEOF
const uint ack_wait_milliseconds = 10000;   // for ZACK; a Pico receiver may be writing flash
const uint header_retries = 10;             // ZFILE, ZEOF
const uint tx_error_limit = 30;             // resends in a row before giving up

typedef enum {
  TX_OK,            // done, or acknowledged
  TX_RESEND,        // receiver asked for data from tx_resend_position
  TX_SKIPPED,       // receiver refused the file
  TX_FAILED,        // cancelled, timed out, or too many errors
} zmodem_tx_result_t;

static uint32_t tx_resend_position;
static uint tx_errors_remaining;
static bool tx_session_cancelled;

// --- Errors and cancellation ------------------------------------------------

static void tx_progress(void) {

  tx_errors_remaining = tx_error_limit;
}

static bool tx_error(void) {

  if (tx_errors_remaining > 0) {

    tx_errors_remaining -= 1;
  }

  if (tx_errors_remaining == 0) {

    dma_printf("zmodem send, too many errors, cancelling\r\n");

    transmit_cancel_sequence();

    tx_session_cancelled = true;
  }

  return !tx_session_cancelled;
}

static bool frame_is(uint8_t frame_type) {

  return receive_frame.frame_type_number == frame_type;
}

static bool receiver_cancelled(void) {

  if (frame_is(Z_CAN)) {

    dma_printf("zmodem send, receiver cancelled\r\n");

    tx_session_cancelled = true;
  }

  return tx_session_cancelled;
}

static bool use_crc32(void) {

  return zmodem_receiver.crc_32_requested;
}

// --- Starting the session -----------------------------------------------------

// ZRINIT flags are ZF0 (capabilities) and ZP0/ZP1 (receiver buffer size,
// 0 = no limit). The header bytes arrive as ZP0 ZP1 ZP2 ZP3 = F3 F2 F1 F0.

static void zmodem_get_receiver_capabilities(void) {

  uint8_t zf0 = receive_frame.frame_header_flags[3];

  zmodem_receiver.can_full_duplex = zf0 & ZF0_CANFDX;
  zmodem_receiver.can_overlap_io = zf0 & ZF0_CANOVIO;
  zmodem_receiver.can_send_break = zf0 & ZF0_CANBRK;
  zmodem_receiver.crc_32_requested = zf0 & ZF0_CANFC32;
  zmodem_receiver.expects_zdle_control = zf0 & ZF0_ESCCTL;
  zmodem_receiver.expects_zdle_bit_8 = zf0 & ZF0_ESC8;
  zmodem_receiver.window_size = receive_frame.frame_header_flags[0] |
                                receive_frame.frame_header_flags[1] << 8;

  dma_printf("zmodem receiver: buffer %u, CRC-32 %c, overlapped I/O %c, full duplex %c\r\n",
    zmodem_receiver.window_size, use_crc32() ? 'Y' : 'N',
    zmodem_receiver.can_overlap_io ? 'Y' : 'N', zmodem_receiver.can_full_duplex ? 'Y' : 'N');
}

static bool zmodem_initiate_receiver(void) {

  absolute_time_t receiver_timeout = make_timeout_time_ms(receiver_start_seconds * 1000);

  zmodem_rx_cancel_reset();

  stdio_putchar_raw('r');     // starts rz on a host waiting at a shell
  stdio_putchar_raw('z');
  stdio_putchar_raw('\r');

  do {

    transmit_zrqinit_header();

    zmodem_rx_frame_header(1000);

    if (frame_is(Z_RINIT)) {

      zmodem_get_receiver_capabilities();

      return true;
    }

  } while (!receiver_cancelled() && !time_reached(receiver_timeout));

  printf("zmodem send, no ZRINIT from the receiver\r\n");

  return false;
}

// --- File information ---------------------------------------------------------

static long file_size_by_name(const char *name) {

  FILE *f = fopen(name, "r");

  if (f == NULL) {

    return -1;
  }

  fseek(f, 0L, SEEK_END);

  long size = ftell(f);

  fclose(f);

  return size;
}

static uint32_t bytes_in_files(int count, void *names[]) {

  uint32_t total = 0;

  for (int i = 0; i < count; i++) {

    long size = file_size_by_name(names[i]);

    total += (size > 0) ? (uint32_t)size : 0;
  }

  return total;
}

// name NUL "size mtime mode serial files-left bytes-left" NUL

static void zmodem_prepare_file_info_subpacket(uint files_left, uint32_t bytes_left) {

  char *payload = send_subpacket.payload_bytes;

  size_t payload_room = Z_MAXSPLEN;

  memset(payload, 0, payload_room);

  size_t name_size = strnlen(send_file.pico_file_name, sizeof(send_file.pico_file_name) - 1);

  memcpy(payload, send_file.pico_file_name, name_size);

  unsigned long MODTIME = 1767225600;     // 1st January 2026 00:00:00
  unsigned int FILEMODE = 0100644;        // -rw-r--r--

  int info_size = snprintf(&payload[name_size + 1], payload_room - name_size - 1, "%lu %lo %o 0 %u %lu",
    (unsigned long)send_file.pico_file_size, MODTIME, FILEMODE, files_left, (unsigned long)bytes_left);

  send_subpacket.payload_size = name_size + 1 + (size_t)info_size + 1;
}

// --- Waiting for the receiver -----------------------------------------------------

// A ZRINIT followed at once by another header was a repeat: lrzsz looks for
// the next header within half a second before treating ZRINIT as meaning
// "your ZFILE was lost".

static void skip_repeated_zrinit(void) {

  while (frame_is(Z_RINIT)) {

    zmodem_rx_frame_header(500);

    if (frame_is(Z_TIMEOUT)) {

      receive_frame.frame_type_number = Z_RINIT;

      return;
    }
  }
}

static zmodem_tx_result_t wait_for_file_reply(void) {

  zmodem_rx_frame_header(reply_wait_milliseconds);

  skip_repeated_zrinit();

  if (receiver_cancelled()) {

    return TX_FAILED;
  }

  if (frame_is(Z_RPOS)) {

    tx_resend_position = receive_frame.frame_position;

    return TX_RESEND;
  }

  return frame_is(Z_SKIP) ? TX_SKIPPED : TX_OK;    // TX_OK: no answer yet, send again
}

static zmodem_tx_result_t zmodem_offer_file(void) {

  for (uint i = 0; i < header_retries; i++) {

    transmit_binary_flags_header(Z_FILE, ZF0_ZCBIN, ZF1_ZMCLOB, ZF2_ZTNOR, 0, use_crc32());

    send_subpacket.type_number = Z_CRCW;

    zmodem_send_subpacket(use_crc32());

    zmodem_tx_result_t reply = wait_for_file_reply();

    if (reply != TX_OK) {

      return reply;
    }
  }

  return TX_FAILED;
}

// --- Sending data ------------------------------------------------------------------

static uint8_t choose_frame_end(bool last, uint32_t unacknowledged) {

  if (last) {

    return Z_CRCE;
  }

  uint32_t buffer = zmodem_receiver.window_size;

  bool buffer_full = buffer && (unacknowledged + TX_BLOCK_LENGTH > buffer);

  if (buffer_full || !zmodem_receiver.can_overlap_io) {

    return Z_CRCW;
  }

  return Z_CRCG;
}

// After ZCRCW: ZACK lets the sender go on; ZRPOS asks for data again.
// Silence means the subpacket or the ZACK was lost: send from the last
// acknowledged position.

static zmodem_tx_result_t wait_for_ack(uint32_t acknowledged_position) {

  absolute_time_t timeout = make_timeout_time_ms(ack_wait_milliseconds);

  do {

    zmodem_rx_frame_header(1000);

    if (receiver_cancelled()) {

      return TX_FAILED;
    }

    if (frame_is(Z_ACK)) {

      return TX_OK;
    }

    if (frame_is(Z_RPOS)) {

      tx_resend_position = receive_frame.frame_position;

      return TX_RESEND;
    }

  } while (!time_reached(timeout));

  tx_resend_position = acknowledged_position;

  return TX_RESEND;
}

// While streaming, look for a ZRPOS between subpackets without waiting.

static zmodem_tx_result_t check_back_channel(void) {

  int c;

  while ((c = zmodem_rx_char(0)) != PICO_ERROR_TIMEOUT) {

    if (zmodem_rx_cancel_received()) {

      receive_frame.frame_type_number = Z_CAN;

      receiver_cancelled();

      return TX_FAILED;
    }

    if (c == Z_PAD) {

      zmodem_rx_frame_header_after_zpad();

      if (receiver_cancelled()) {

        return TX_FAILED;
      }

      if (frame_is(Z_RPOS)) {

        tx_resend_position = receive_frame.frame_position;

        return TX_RESEND;
      }
    }
  }

  return TX_OK;
}

static size_t read_block(uint32_t position) {

  size_t bytes_read = fread(send_subpacket.payload_bytes, 1, TX_BLOCK_LENGTH, send_file.pico_file);

  send_subpacket.payload_size = bytes_read;

  if (bytes_read < TX_BLOCK_LENGTH && position + bytes_read < send_file.pico_file_size) {

    dma_printf("zmodem send, read error at %u\r\n", position);
  }

  return bytes_read;
}

// One ZDATA frame and its subpackets, from position to the end of the file.

static zmodem_tx_result_t send_data_from(uint32_t position) {

  uint32_t acknowledged = position;

  fseek(send_file.pico_file, (long)position, SEEK_SET);

  transmit_binary_position_header(Z_DATA, position, use_crc32());

  for (;;) {

    size_t bytes_read = read_block(position);

    bool last = (bytes_read < TX_BLOCK_LENGTH) || (position + bytes_read >= send_file.pico_file_size);

    send_subpacket.type_number = choose_frame_end(last, position + bytes_read - acknowledged);

    zmodem_send_subpacket(use_crc32());

    position += bytes_read;

    send_file.pico_file_position = position;

    if (last) {

      return check_back_channel();
    }

    zmodem_tx_result_t result = (send_subpacket.type_number == Z_CRCW)
                              ? wait_for_ack(acknowledged)
                              : check_back_channel();

    if (result != TX_OK) {

      return result;
    }

    if (send_subpacket.type_number == Z_CRCW) {

      acknowledged = position;

      tx_progress();

      transmit_binary_position_header(Z_DATA, position, use_crc32());   // ZCRCW ended the frame
    }
  }
}

// ZEOF: the receiver answers ZRINIT once the file is stored, or ZRPOS if
// it is missing data. A Pico receiver may take a while to close the file.

static zmodem_tx_result_t wait_for_eof_reply(void) {

  absolute_time_t timeout = make_timeout_time_ms(reply_wait_milliseconds);

  do {

    zmodem_rx_frame_header(1000);

    if (receiver_cancelled()) {

      return TX_FAILED;
    }

    if (frame_is(Z_RINIT) || frame_is(Z_SKIP)) {

      return TX_OK;
    }

    if (frame_is(Z_RPOS)) {

      tx_resend_position = receive_frame.frame_position;

      return TX_RESEND;
    }

  } while (!time_reached(timeout));

  return TX_SKIPPED;      // here: no answer, send ZEOF again
}

static zmodem_tx_result_t zmodem_send_end_of_file(void) {

  for (uint i = 0; i < header_retries; i++) {

    transmit_binary_position_header(Z_EOF, send_file.pico_file_size, use_crc32());

    zmodem_tx_result_t reply = wait_for_eof_reply();

    if (reply != TX_SKIPPED) {

      return reply;
    }
  }

  return TX_FAILED;
}

// While streaming, the receiver's ZRPOS arrives after more data has gone,
// and each restart can draw another. Act only on the latest: read whatever
// is waiting before restarting, as lrzsz does.

static bool drain_resend_requests(void) {

  do {

    zmodem_rx_frame_header(100);

    if (receiver_cancelled()) {

      return false;
    }

    if (frame_is(Z_RPOS)) {

      tx_resend_position = receive_frame.frame_position;
    }

  } while (!frame_is(Z_TIMEOUT));

  return true;
}

// Sends the file from start, then again from wherever the receiver asks,
// until it acknowledges ZEOF.

static bool zmodem_send_file_data(uint32_t start) {

  uint32_t position = start;

  for (;;) {

    zmodem_tx_result_t result = send_data_from(position);

    if (result == TX_OK) {

      result = zmodem_send_end_of_file();
    }

    if (result == TX_OK) {

      return true;
    }

    if (result == TX_FAILED || !drain_resend_requests()) {

      return false;
    }

    if (tx_resend_position > position) {

      tx_progress();      // streaming gets no ZACKs: a later ZRPOS is progress too
    }

    if (!tx_error()) {

      return false;
    }

    dma_printf("zmodem send, receiver asked for data from %u\r\n", tx_resend_position);

    position = tx_resend_position;
  }
}

// --- Files and the session -----------------------------------------------------------

static bool open_send_file(const char *name) {

  strncpy(send_file.pico_file_name, name, sizeof(send_file.pico_file_name) - 1);

  send_file.pico_file_name[sizeof(send_file.pico_file_name) - 1] = 0;

  send_file.pico_file = fopen(name, "r");

  if (send_file.pico_file == NULL) {

    dma_printf("zmodem send, cannot open %s (error %d)\r\n", name, errno);   // printf would go down the line mid-session

    return false;
  }

  fseek(send_file.pico_file, 0L, SEEK_END);

  send_file.pico_file_size = ftell(send_file.pico_file);

  send_file.pico_file_position = 0;

  fseek(send_file.pico_file, 0L, SEEK_SET);

  return true;
}

static bool zmodem_send_one_file(int index, int count, void *names[]) {

  if (!open_send_file(names[index])) {

    return false;
  }

  zmodem_prepare_file_info_subpacket(count - index, bytes_in_files(count - index, &names[index]));

  tx_progress();

  zmodem_tx_result_t offer = zmodem_offer_file();

  bool sent = (offer == TX_SKIPPED);

  if (offer == TX_RESEND) {

    sent = zmodem_send_file_data(tx_resend_position);
  }

  fclose(send_file.pico_file);

  send_file.pico_file = NULL;

  dma_printf("zmodem send %s: %s\r\n", send_file.pico_file_name,
    offer == TX_SKIPPED ? "skipped by receiver" : sent ? "sent" : "FAILED");

  return sent && offer != TX_SKIPPED;
}

static void zmodem_send_finish_session(void) {

  for (int i = 0; i < 3; i++) {

    transmit_fin_position_header(0);

    zmodem_rx_frame_header(2000);

    if (frame_is(Z_FIN) || frame_is(Z_CAN)) {

      break;
    }
  }

  stdio_putchar_raw('O');
  stdio_putchar_raw('O');
}

bool zmodem_send_file(int argc, void *argv[]) {

  if (argc == 0) {

    printf("\r\nusage: sz file1.txt file2.txt file3.txt\r\n");

    return false;
  }

  tx_session_cancelled = false;

  if (!zmodem_initiate_receiver()) {

    return false;
  }

  bool all_sent = true;

  for (int i = 0; i < argc && !tx_session_cancelled; i++) {

    all_sent &= zmodem_send_one_file(i, argc, argv);
  }

  if (!tx_session_cancelled) {

    zmodem_send_finish_session();
  }

  busy_wait_ms(125);    // let the last characters go before printing

  printf("zmodem session complete, %s\r\n", all_sent && !tx_session_cancelled ? "all files sent" : "with errors");

  return all_sent && !tx_session_cancelled;
}
