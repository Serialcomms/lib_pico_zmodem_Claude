#include "stdio.h"
#include "string.h"
#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_rx_file_info.h"
#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_tx_hex_frame.h"

// The ZFILE subpacket is   name NUL  "size mtime mode serial files-left bytes-left" NUL
// Only the name is required; the other fields may be missing.

extern zmodem_file_t receive_file;

extern uint zmodem_files_remaining;

static void copy_file_name(void) {

  const char *name = receive_subpacket.payload_bytes;

  size_t length = strnlen(name, sizeof(receive_file.host_file_name) - 1);

  memcpy(receive_file.host_file_name, name, length);

  receive_file.host_file_name[length] = 0;

  if (name[length] != 0) {

    dma_printf("zmodem file name %s... truncated to %u characters\r\n", receive_file.host_file_name, length);
  }
}

static const char *file_info_fields(void) {

  size_t name_length = strnlen(receive_subpacket.payload_bytes, receive_subpacket.payload_size);

  if (name_length + 1 >= receive_subpacket.payload_size) {

    return "";      // name only
  }

  return &receive_subpacket.payload_bytes[name_length + 1];
}

// Field n (0 = size) of the space-separated list, or 0 if it is missing.

static uint32_t file_info_field(const char *fields, int n) {

  const char *p = fields;

  for (int i = 0; i < n && *p; i++) {

    while (*p && *p != ' ') p++;
    while (*p == ' ') p++;
  }

  return convert_ascii_to_unsigned_integer(p);
}

void zmodem_extract_sender_file_data(void) {

  copy_file_name();

  const char *fields = file_info_fields();

  receive_file.host_file_size = file_info_field(fields, 0);

  zmodem_files_remaining = file_info_field(fields, 4);

  dma_printf("zmodem file %s, %u bytes, files remaining %u\r\n",
    receive_file.host_file_name, receive_file.host_file_size, zmodem_files_remaining);
}

static void start_new_file(void) {

  receive_file.host_file_size = 0;
  receive_file.pico_file_size = 0;
  receive_file.host_file_position = 0;
  receive_file.pico_file_position = 0;
  receive_file.file_complete = false;
}

// A repeated ZFILE (our ZRPOS was lost) reopens the file from the start.

static void open_pico_file(void) {

  if (receive_file.pico_file != NULL) {

    fclose(receive_file.pico_file);
  }

  receive_file.pico_file = fopen(receive_file.host_file_name, "w");

  if (receive_file.pico_file != NULL) {

    dma_printf("pico file %s opened for write\r\n", receive_file.host_file_name);

    transmit_position_header(0);    // start sending from byte 0

  } else {

    dma_printf("ERROR: cannot open pico file %s, skipping it\r\n", receive_file.host_file_name);

    zmodem_note_file_failed();

    transmit_file_skip_header();
  }
}

void frame_z_file_info(void) {

  zmodem_receive_sub_packet();

  if (receive_subpacket.cancelled) {

    zmodem_receive_cancelled();

  } else if (!zmodem_sub_packet_good() || receive_subpacket.payload_bytes[0] == 0) {

    dma_printf("zmodem ZFILE subpacket bad, asking for it again\r\n");

    zmodem_receive_error();

    transmit_nak_header(0);

  } else {

    start_new_file();

    zmodem_extract_sender_file_data();

    open_pico_file();
  }
}
