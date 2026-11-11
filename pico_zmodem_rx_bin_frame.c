#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_tx_hex_frame.h"

//extern void dma_printf(const char *format, ...);

extern char get_printing_ascii_char(char test_char);
extern uint8_t convert_ascii_char_to_byte(char ascii_char);
extern uint8_t convert_ascii_char_pair_to_byte(char high, char low);

extern zmodem_file_t receive_file;
//extern zmodem_frame_t receive_frame;

void zmodem_receive_bin_frame_header_info() {

  if (receive_frame.frame_type_number == Z_ACK  || 
      receive_frame.frame_type_number == Z_RPOS ||  
      receive_frame.frame_type_number == Z_DATA ||  
      receive_frame.frame_type_number == Z_EOF) {

    uint32_t new_file_position = 0;

    uint8_t P0 = stdio_getchar();
    uint8_t P1 = stdio_getchar();
    uint8_t P2 = stdio_getchar();
    uint8_t P3 = stdio_getchar();
   
    receive_frame.frame_file_position[0] = P0;
    receive_frame.frame_file_position[1] = P1;
    receive_frame.frame_file_position[2] = P2;
    receive_frame.frame_file_position[3] = P3;

    new_file_position |= (uint32_t)(P0 << 0);  
    new_file_position |= (uint32_t)(P1 << 8); 
    new_file_position |= (uint32_t)(P2 << 16); 
    new_file_position |= (uint32_t)(P3 << 24);

    receive_file.host_file_position = new_file_position;

   // dma_printf("Receive binary frame header, type = %i, position bytes = %02x %02x %02x %02x\r\n", 
   //   receive_frame.frame_type_number, P0, P1, P2, P3);

   // dma_printf("Receive binary frame header, new file position = %ld\r\n", new_file_position);

  } else {
   
    receive_frame.frame_header_flags[0] = stdio_getchar();
    receive_frame.frame_header_flags[1] = stdio_getchar();
    receive_frame.frame_header_flags[2] = stdio_getchar();
    receive_frame.frame_header_flags[3] = stdio_getchar();

  }

}

void zmodem_receive_bin_frame_header_checksum() {

  receive_frame.frame_checksum_bytes[0] = stdio_getchar();
  receive_frame.frame_checksum_bytes[1] = stdio_getchar();

  if (receive_frame.frame_encoding == 'C') {

    receive_frame.frame_checksum_bytes[2] = stdio_getchar();
    receive_frame.frame_checksum_bytes[3] = stdio_getchar();

  } else {

    receive_frame.frame_checksum_bytes[2] = 0; 
    receive_frame.frame_checksum_bytes[3] = 0;

  }

}

void zmodem_receive_frame_header_binary() {

  int encoding_char = stdio_getchar();

  if (encoding_char == 'A' || encoding_char == 'C') {

    receive_frame.frame_encoding = encoding_char;

    int frame_type_number = stdio_getchar();

    if (frame_type_number >= Z_RQINIT && frame_type_number <= Z_FREECNT) {

      receive_frame.frame_type_number = frame_type_number;

      zmodem_receive_bin_frame_header_info();

      zmodem_receive_bin_frame_header_checksum();

      receive_frame.frame_valid = true;

    } else {

      dma_printf("Receive binary header, invalid frame type\r\n");
    }

  } else {

    dma_printf("Receive binary header, invalid encoding type\r\n");
  }

}
