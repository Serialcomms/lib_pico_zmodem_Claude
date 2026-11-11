#include "pico/stdlib.h"

#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"

extern char get_printing_ascii_char(char test_char);
extern uint8_t convert_ascii_char_to_byte(char ascii_char);
extern uint8_t convert_ascii_char_pair_to_byte(char high, char low);

void zmodem_receive_frame_header_hex() {

  int zdle_char; 
  int encoding_ascii_char; //frame_type_ascii_char;

  zdle_char = stdio_getchar();

  if (zdle_char == Z_DLE) {

    encoding_ascii_char = stdio_getchar(); // this char must be ASCII capital B only

    if (encoding_ascii_char == 'B') { // ASCII

      receive_frame.frame_encoding = 'B';

      zmodem_receive_hex_frame_header_info();

      zmodem_populate_hex_frame_header_info();

    } else {

      dma_printf("incorrect encoding at start of hex header\r\n");

    }
  
  } else {

    dma_printf("ZDLE character not found at start of hex header\r\n");

  }
 
}

void zmodem_receive_hex_frame_header_info() {
    
  size_t byte_count = 0;
    
  bool waiting_for_header = true;
    
  receive_frame.frame_header_length = 0;
    
  do {     // <frame header> [CR] LF [XON]

    char header_info_char = stdio_getchar();

    if (header_info_char >= '0' && header_info_char <= '9') {

      receive_frame.frame_info_bytes[byte_count] = header_info_char;

      byte_count += 1;

    } else if (header_info_char >= 'a' && header_info_char <= 'f') {

      receive_frame.frame_info_bytes[byte_count] = header_info_char;

      byte_count += 1;

    } else if (header_info_char == LF || header_info_char == 0x8A)  {   

      receive_frame.frame_header_length = byte_count;

      waiting_for_header = false; // LF marks formal end of hex frame.

      dma_printf("hex frame header info, bytes received = %i\r\n", byte_count);
            
    } else if (header_info_char == CR || header_info_char == 0x8D) {

      dma_printf("HEX header, receive frame header info, skipping CR\r\n");

      //byte_count += 1;  // skip CR 
          
    } else {

      dma_printf("HEX header, receive frame header info, invalid byte = %02x\r\n", header_info_char);

      //byte_count += 1;
      
    }

  } while (waiting_for_header == true && byte_count < 18);

  dma_printf("HEX header, receive frame header info, bytes received = %u\r\n", byte_count);

  show_rx_hex_header_buffer(16);

}

void zmodem_populate_hex_frame_header_info() {

  uint8_t Type_hi = receive_frame.frame_info_bytes[0];
  uint8_t Type_lo = receive_frame.frame_info_bytes[1];

  uint8_t F3_hi = receive_frame.frame_info_bytes[2];
  uint8_t F3_lo = receive_frame.frame_info_bytes[3];

  uint8_t F2_hi = receive_frame.frame_info_bytes[4];
  uint8_t F2_lo = receive_frame.frame_info_bytes[5];

  uint8_t F1_hi = receive_frame.frame_info_bytes[6];
  uint8_t F1_lo = receive_frame.frame_info_bytes[7];

  uint8_t F0_hi = receive_frame.frame_info_bytes[8];
  uint8_t F0_lo = receive_frame.frame_info_bytes[9];

  uint8_t CRC1_hi = receive_frame.frame_info_bytes[10];
  uint8_t CRC1_lo = receive_frame.frame_info_bytes[11];
  uint8_t CRC2_hi = receive_frame.frame_info_bytes[12];
  uint8_t CRC2_lo = receive_frame.frame_info_bytes[13];

  receive_frame.frame_type_number = convert_ascii_char_pair_to_byte(Type_hi, Type_lo);

  char *hex_frame_type = get_zmodem_frame_short_text_from_value(receive_frame.frame_type_number);

  dma_printf("HEX FRAME: Populate hex frame, extracted frame type number %u = %s\r\n", 
    
    receive_frame.frame_type_number, hex_frame_type);

  receive_frame.frame_header_flags[0] = convert_ascii_char_pair_to_byte(F3_hi, F3_lo);
  receive_frame.frame_header_flags[1] = convert_ascii_char_pair_to_byte(F2_hi, F2_lo);
  receive_frame.frame_header_flags[2] = convert_ascii_char_pair_to_byte(F1_hi, F1_lo);
  receive_frame.frame_header_flags[3] = convert_ascii_char_pair_to_byte(F0_hi, F0_lo);

  receive_frame.frame_checksum_bytes[0] = convert_ascii_char_pair_to_byte(CRC1_hi, CRC1_lo);
  receive_frame.frame_checksum_bytes[1] = convert_ascii_char_pair_to_byte(CRC2_hi, CRC2_lo);

  receive_frame.frame_checksum_bytes[2] = 0;  // not used for hex frames
  receive_frame.frame_checksum_bytes[3] = 0;  // not used for hex frames

  dma_printf("HEX FRAME: Populate hex frame, Flags = %02x %02x %02x %02x, Checksum = %02x %02x\r\n",

    receive_frame.frame_header_flags[0],
    receive_frame.frame_header_flags[1],
    receive_frame.frame_header_flags[2],
    receive_frame.frame_header_flags[3],

    receive_frame.frame_checksum_bytes[0],
    receive_frame.frame_checksum_bytes[1]
  
  );
  

}


void show_rx_hex_header_buffer(uint buffer_bytes) {

  size_t remainder = buffer_bytes % 8;

  size_t buffer_index = 0;

  buffer_bytes += remainder;

  uint8_t *payload = &receive_frame.frame_info_bytes[0];

  do {

    dma_printf(

      "zmodem hex header bytes received = %02x %02x %02x %02x %02x %02x %02x %02x\t\t%c %c %c %c %c %c %c %c\r\n",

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
