
#include "string.h"
#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_file_data.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_sub_packet.h"

extern char get_printing_ascii_char(char test_char);

extern zmodem_file_t receive_file;

extern zmodem_frame_t receive_frame;

extern zmodem_subpacket_t receive_subpacket;

void frame_z_file_data() {

  receive_subpacket.data_frame_end = false;

  do {
  
    zmodem_receive_sub_packet();

    zmodem_write_payload_to_pico_flash();

    if (receive_subpacket.ack_expected == true) {

      transmit_ack_position_header(receive_file.pico_file_position);

    }

  } while (receive_subpacket.data_frame_end == false);

}

void zmodem_write_payload_to_pico_flash() {

  if (receive_subpacket.payload_size > 0) {

    char *payload = &receive_subpacket.payload_bytes[0];

    size_t bytes_written = fwrite(payload, 1, receive_subpacket.payload_size, receive_file.pico_file);

    (void) bytes_written;

    fflush(receive_file.pico_file);

    receive_file.pico_file_position = ftell(receive_file.pico_file);
    
   // dma_printf("zmodem data write to pico flash, bytes written = %i, pico file position = %i\r\n", 
   // bytes_written, receive_file.pico_file_position );

  } else {

    dma_printf("zmodem data write to pico flash, zero-length payload, no bytes written to file\r\n");

  }
 
}
