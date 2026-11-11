#include "string.h"
#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_file_data.h"
#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_tx_hex_frame.h"

extern zmodem_file_t receive_file;

// Each subpacket is written and flushed to flash before the ZACK that lets
// the sender continue, so nothing arrives while the flash is busy.

bool zmodem_write_payload_to_pico_flash(void) {

  size_t size = receive_subpacket.payload_size;

  if (size == 0) {

    return true;
  }

  size_t written = fwrite(receive_subpacket.payload_bytes, 1, size, receive_file.pico_file);

  if (written != size || fflush(receive_file.pico_file) != 0) {

    dma_printf("zmodem write to pico flash failed at %u (%u of %u bytes)\r\n",
      receive_file.pico_file_position, written, size);

    return false;
  }

  receive_file.pico_file_position += size;

  return true;
}

// A bad subpacket: ask for the data again from the last good byte. The
// sender restarts with a ZDATA header at that position.

static void bad_data_subpacket(void) {

  if (receive_subpacket.cancelled) {

    zmodem_receive_cancelled();

    return;
  }

  zmodem_receive_error();

  transmit_position_header(receive_file.pico_file_position);
}

static void receive_data_subpackets(void) {

  do {

    zmodem_receive_sub_packet();

    if (!zmodem_sub_packet_good()) {

      bad_data_subpacket();

      return;
    }

    if (!zmodem_write_payload_to_pico_flash()) {

      zmodem_note_file_failed();

      zmodem_receive_abort("write to flash failed (volume full?)");

      return;
    }

    zmodem_receive_progress();

    if (receive_subpacket.ack_expected) {

      transmit_ack_position_header(receive_file.pico_file_position);
    }

  } while (!receive_subpacket.data_frame_end);
}

void frame_z_file_data(void) {

  if (receive_file.pico_file == NULL) {

    dma_printf("zmodem ZDATA with no file open, ignored\r\n");

  } else if (receive_frame.frame_position != receive_file.pico_file_position) {

    // Data from before a ZRPOS, still in flight: ask again for the right place.

    zmodem_receive_error();

    transmit_position_header(receive_file.pico_file_position);

  } else {

    receive_data_subpackets();
  }
}
