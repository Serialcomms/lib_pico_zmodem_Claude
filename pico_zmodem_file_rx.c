#include "pico/stdlib.h"
#include "pico/printf.h"
#include "string.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_file_info.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

#define ZM_MAX_DATA_LEN 1024

// VERY IMPORTANT FOR USE ON RASPBERRY PICO SDK OR OTHER NON-OPERATING-SYSTEM DEVICE 
// =================================================================================
//
// 1. Receiver must set flag ZF0_CANFDX for sender to use Z_CRCQ (Query) subpackets 
//    this allows Pico time to write to flash before the next subpacket is received
//
// 2. Sender must set maxmimum window size in zmodem sender configuration settings.
// 
// Example:  sz -vv --zmodem -b -w 1024
//
// Default sender behaviour is to send streaming ZCRC_G (go) subpackets which the Pico 
// is unable to receive reliably, primarily due to the blocking delay in writing to flash

const uint8_t ZF0_FLAGS = ZF0_CANFDX | ZF0_CANBRK;
const uint8_t ZF1_FLAGS = 0;
const uint8_t ZF2_FLAGS = (ZM_MAX_DATA_LEN >> 8) & 0xff;
const uint8_t ZF3_FLAGS = (ZM_MAX_DATA_LEN & 0xff);

const uint start_timeout_seconds = 10;
const uint frame_header_wait_milliseconds = 100; 

uint zmodem_files_received;
uint zmodem_files_remaining;
uint zmodem_timeouts_remaining;

extern char get_printing_ascii_char(char test_char);

extern zmodem_subpacket_t receive_subpacket;

zmodem_file_t receive_file;

void zmodem_receive_file() {

  zmodem_files_received = 0;
  zmodem_files_remaining = 1;
  zmodem_timeouts_remaining = 100;

  dma_printf("Zmodem receive file loop starting, timeouts remaining = %i\r\n",  zmodem_timeouts_remaining);

  do {

    zmodem_rx_frame_header(frame_header_wait_milliseconds); 

    switch (receive_frame.frame_type_number) {

      case Z_TIMEOUT:   frame_z_timeout();          break;
      case Z_RQINIT:    frame_z_request_init();     break;
      case Z_FILE:      frame_z_file_info();        break;    
      case Z_DATA:      frame_z_file_data();        break;
      case Z_EOF:       frame_z_file_end();         break;  
      case Z_FIN:       frame_z_finish();           break; 

      default:          frame_z_unknown();          break;
      
    }

  } while (zmodem_timeouts_remaining && receive_frame.frame_type_number != Z_FIN);


  if (zmodem_timeouts_remaining == 0) {

    dma_printf("zmodem receive file, main frame receive loop timeout\r\n");
  
  } else {

    zmodem_receive_complete();

  } 

}

void zmodem_receive_complete() {

  char OVER = stdio_getchar();

  char OUT = stdio_getchar();

  char *last_frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

  dma_printf("zmodem complete, last frame type = %s, over = %c, out = %c\r\n", last_frame_type, OVER, OUT);

  dma_printf("zmodem complete, timeouts remaining = %i, files received = %i\r\n", zmodem_timeouts_remaining, zmodem_files_received);

}

void frame_z_timeout() {

  zmodem_timeouts_remaining -= 1;

  if ((zmodem_timeouts_remaining % 10) == 0) {

    dma_printf("zmodem loop timeouts remaining = %i\r\n", zmodem_timeouts_remaining);

  }

}

void frame_z_request_init() {

  dma_printf("Zmodem rqinit_handler called, send zrinit back to sender\r\n");

  transmit_zrinit_header(ZF0_FLAGS, ZF1_FLAGS, ZF2_FLAGS, ZF3_FLAGS);

}

void frame_z_finish() {

  dma_printf("Zmodem Z_FIN responder called, send zfin back to sender\r\n");

  transmit_fin_position_header(0);

}

void frame_z_file_end() {

  receive_file.file_complete = true;

  zmodem_files_remaining -= 1;

  zmodem_files_received += 1;

  dma_printf("Zmodem z_eof handler called, host file position = %i, files remaining = %i\r\n", 
    receive_file.host_file_position,  zmodem_files_remaining);

  fclose(receive_file.pico_file);

  receive_file.pico_file = NULL;

  dma_printf("zmodem test rx file, Z_EOF handler, closed pico file and sending next zrinit\r\n");

  transmit_zrinit_header(ZF0_FLAGS, ZF1_FLAGS, ZF2_FLAGS, ZF3_FLAGS);

}

void frame_z_unknown() {

  char frame_type_char = get_printing_ascii_char(receive_frame.frame_type_number);

  dma_printf("ERROR: Zmodem receive file, unexpected frame header type = %c (%02x)\r\n", frame_type_char, receive_frame.frame_type_number);

}

void zmodem_show_bin_frame_file_data() {

  dma_printf("zmodem receive payload, sender file name = %s, %i bytes\r\n", 
    receive_file.host_file_name, receive_file.host_file_size);
 
  show_rx_bin_payload_buffer(48);

}

void show_rx_bin_payload_buffer(uint buffer_bytes) {

  size_t remainder = buffer_bytes % 8;

  size_t buffer_index = 0;

  buffer_bytes += remainder;

  char *payload = &receive_subpacket.payload_bytes[0];

  do {

    dma_printf(

      "zmodem payload bytes received = %02x %02x %02x %02x %02x %02x %02x %02x\t\t%c %c %c %c %c %c %c %c\r\n",

      payload[buffer_index + 0], payload[buffer_index + 1],
      payload[buffer_index + 2], payload[buffer_index + 3],
      payload[buffer_index + 4], payload[buffer_index + 5],
      payload[buffer_index + 6], payload[buffer_index + 7],

      get_printing_ascii_char(payload[buffer_index + 0]),
      get_printing_ascii_char(payload[buffer_index + 1]),
      get_printing_ascii_char(payload[buffer_index + 2]),
      get_printing_ascii_char(payload[buffer_index + 3]),
      get_printing_ascii_char(payload[buffer_index + 4]),
      get_printing_ascii_char(payload[buffer_index + 5]),
      get_printing_ascii_char(payload[buffer_index + 6]),
      get_printing_ascii_char(payload[buffer_index + 7])

    );

    buffer_index += 8;

  } while (buffer_index < buffer_bytes);

}

