
#include "stdio.h"
#include "string.h"
#include "pico/stdlib.h"
//#include "pico/malloc.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_rx_file_info.h"
#include "pico_zmodem_rx_file_data.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_sub_packet.h"

//extern void dma_printf(const char *format, ...);

extern char get_printing_ascii_char(char test_char);

//extern zmodem_frame_t receive_frame;

extern zmodem_subpacket_t receive_subpacket;

extern zmodem_file_t receive_file;

extern uint zmodem_files_received;
extern uint zmodem_files_remaining;


void frame_z_file_info() {
 
  receive_file.host_file_size = 0;
  receive_file.pico_file_size = 0;
  receive_file.host_file_position = 0;
  receive_file.pico_file_position = 0;

  receive_file.file_complete = false;

  receive_subpacket.payload_size = 0;

  zmodem_receive_sub_packet();

  if (receive_subpacket.type_number == Z_CRCW) {

    dma_printf("frame_z_file handler, Z_CRCW, receive payload size = %i, host file position = %i\r\n", 
    receive_subpacket.payload_size, receive_file.host_file_position);

    zmodem_extract_sender_file_data();

    zmodem_show_bin_frame_file_data();

    // Pico can elect to intruct sender to skip or start sending this file here

    //transmit_file_skip_header();

   // receive_file.pico_file = fopen(receive_file.host_file_name, "w+");

    if (receive_file.pico_file != NULL) {

      dma_printf("stale pico file handle open, closing it now\r\n", receive_file.host_file_name);

      fclose(receive_file.pico_file);

    }

    receive_file.pico_file = fopen(receive_file.host_file_name, "w"); 

    // spiffs_file file_handle = SPIFFS_open(&pico_fs, file_name, spiffs_open_flags, 0);

    if (receive_file.pico_file != NULL) {

     // busy_wait_ms(100);

      dma_printf("pico file %s opened for write\r\n", receive_file.host_file_name);

      busy_wait_ms(10);

      transmit_position_header(0);  // pico starting new file from position 0

    } else {

      dma_printf("ERROR: frame_z_file_info, failed to open pico file %s\r\n", receive_file.host_file_name);

      transmit_file_skip_header();

    }

  } else {

    dma_printf("ERROR: frame_z_file handler called, unexpected subframe type %i\r\n", receive_subpacket.type_number);

  }


}

void zmodem_extract_sender_file_data() {

  __builtin_strcpy(receive_file.host_file_name, receive_subpacket.payload_bytes);

  size_t filename_length = __builtin_strlen(receive_file.host_file_name);

  char *file_size_field = &receive_subpacket.payload_bytes[filename_length + 1];

  char *file_size_chars = strtok(file_size_field, " ");

  char *file_date_chars = strtok(NULL, " ");
  char *file_mode_chars = strtok(NULL, " ");
  char *file_index_char = strtok(NULL, " ");
  char *files_remaining = strtok(NULL, " ");
  char *bytes_remaining = strtok(NULL, " ");

  (void) file_date_chars;
  (void) file_mode_chars;
  (void) file_index_char;

 // dma_printf("Extracted file data, files remaining = %i (%s bytes)\r\n", zmodem_files_remaining, bytes_remaining);

  zmodem_files_remaining = convert_ascii_to_unsigned_integer(files_remaining);

  receive_file.host_file_size = convert_ascii_to_unsigned_integer(file_size_chars);

  dma_printf("Extracted file data, files remaining = %i (%s bytes)\r\n", zmodem_files_remaining, bytes_remaining);

}