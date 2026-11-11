#include "pico/stdlib.h"
#include "pico/time.h"
#include "pico/sync.h"

#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"

#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_zdle_values.h"

extern char get_printing_ascii_char(char test_char);

zmodem_frame_t receive_frame;

int wait_for_frame_start_zpad(int timeout_ms) {

  absolute_time_t frame_header_timeout = make_timeout_time_ms(timeout_ms); // use 100 as good default

  bool waiting_for_zpad = true;
  
  int start_char = 0;

  do {

    start_char = stdio_getchar_timeout_us(100);

    waiting_for_zpad = !time_reached(frame_header_timeout);

  } while (waiting_for_zpad == true && start_char != Z_PAD);

  return (start_char == Z_PAD) ? Z_PAD : PICO_ERROR_TIMEOUT;

}

void zmodem_rx_frame_header(int timeout_ms) {

  // receive_frame.frame_length = 0;
  receive_frame.frame_valid = false;
  receive_frame.frame_timeout = false;
  
  //bool waiting_for_zpad = false;

  int frame_type_char = PICO_ERROR_TIMEOUT;

  int start_char = wait_for_frame_start_zpad(timeout_ms);

   if (start_char == PICO_ERROR_TIMEOUT) {

    receive_frame.frame_timeout = true;

    receive_frame.frame_type_number = Z_TIMEOUT;
     
   } else {

    // expected next frame type character here = ZPAD or ZDLE only

    frame_type_char = stdio_getchar();

    if (frame_type_char == Z_PAD) { // ZPAD here = Hex Header

    // dma_printf("ZPAD Received, Starting Pico RX Frame Header, type = HEX\r\n");

      zmodem_receive_frame_header_hex();

    } else if (frame_type_char == Z_DLE) { // ZDLE here = 16/32 Bit CRC Binary Header

      // dma_printf("ZPAD Received, Starting Pico RX Frame Header, type = BIN\r\n");
        
      zmodem_receive_frame_header_binary();

    } else { // Malformed header or timeout

      if (frame_type_char == PICO_ERROR_TIMEOUT) {

        receive_frame.frame_type_number = Z_TIMEOUT;

        dma_printf("ZPAD Received, stdio timeout\r\n");

      } else {

        receive_frame.frame_type_number = 254;

        char wrong_char = get_printing_ascii_char(frame_type_char);

        dma_printf("ZPAD Received, malformed header, frame type char = %c (%02X)\r\n", wrong_char, frame_type_char);

      }
    
    }
  
  }

}  
