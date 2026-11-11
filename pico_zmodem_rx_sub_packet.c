#include "pico/stdlib.h"
#include "string.h"
//#include "stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_rx_sub_packet.h"

extern char get_printing_ascii_char(char test_char);

zmodem_subpacket_t receive_subpacket;

static void zmodem_update_sub_packet_payload(uint8_t zdle_byte) {

  if (receive_subpacket.payload_offset < 1024) {

    receive_subpacket.payload_bytes[receive_subpacket.payload_offset] = zdle_byte;

    receive_subpacket.payload_size += 1;

    receive_subpacket.payload_offset += 1;

  } else {

    receive_subpacket.payload_full = true;

    dma_printf("zmodem update subpacket, payload full (1024 bytes)\r\n");

  }
  
}

void zmodem_receive_sub_packet() {

  static uint payload_run_count = 0;

  receive_subpacket.type_number = 0; 
  receive_subpacket.payload_size = 0;
  receive_subpacket.payload_offset = 0;

  receive_subpacket.payload_full = false;
  receive_subpacket.nak_rejected = false;
  receive_subpacket.subpacket_end = false;
  
  receive_subpacket.timeout = false;

    int zdle_value;

    __builtin_memset(receive_subpacket.payload_bytes, 0, 1024);

    do {

      zdle_value = zmodem_receive_zdle_escaped_value();

      switch (zdle_value) {

        case (0x1000 + Z_CRCE):  zmodem_receive_subpacket_z_crce();  break;
        case (0x1000 + Z_CRCG):  zmodem_receive_subpacket_z_crcg();  break;
        case (0x1000 + Z_CRCQ):  zmodem_receive_subpacket_z_crcq();  break;
        case (0x1000 + Z_CRCW):  zmodem_receive_subpacket_z_crcw();  break;
            
        case PICO_ERROR_TIMEOUT:   
        receive_subpacket.timeout = true;
        break;

        case 0x2000:
 
        dma_printf("receive subpacket payload, skipping character %04x\r\n", zdle_value);
        receive_subpacket.data_frame_end = false;
        break;

        case 0x3000:

        dma_printf("receive subpacket payload, cancel sequence received\r\n");
        receive_subpacket.timeout = true;
        receive_subpacket.data_frame_end = true;

        break;

        default:

        zmodem_update_sub_packet_payload(zdle_value);

        break;

      };

    } while (receive_subpacket.subpacket_end == false && receive_subpacket.payload_full == false); 

  if (receive_subpacket.timeout == true) {

    dma_printf("zmodem receive subpacket, timeout, payload run = %i\r\n", payload_run_count);

  }

}

void zmodem_receive_subpacket_z_crcw() {

  receive_subpacket.type_number = Z_CRCW;
  receive_subpacket.subpacket_end = true;
  receive_subpacket.data_frame_end = false;
  receive_subpacket.ack_expected = true;

  zmodem_receive_subpacket_checksum();

}

void zmodem_receive_subpacket_z_crcq() {

  receive_subpacket.type_number = Z_CRCQ; // query
  receive_subpacket.subpacket_end = true;
  receive_subpacket.data_frame_end = false;
  receive_subpacket.ack_expected = true;
 
  zmodem_receive_subpacket_checksum();

}

void zmodem_receive_subpacket_z_crce() {

  receive_subpacket.type_number = Z_CRCE;
  receive_subpacket.subpacket_end = true;
  receive_subpacket.data_frame_end = true;

  zmodem_receive_subpacket_checksum();

  if (receive_subpacket.payload_size == 1024) {

    receive_subpacket.ack_expected = true;

  } else {

    receive_subpacket.ack_expected = false;

  }

}

void zmodem_receive_subpacket_z_crcg() {

  receive_subpacket.type_number = Z_CRCG; // go - continuous 

  receive_subpacket.nak_rejected = false;
  receive_subpacket.subpacket_end = true;
  receive_subpacket.data_frame_end = false;

  zmodem_receive_subpacket_checksum();

  dma_printf("frame_z_data handler, subpacket type = Z_CRCG, end of frame = N, ACK Expected = N\r\n");

 // dma_printf("frame_z_data handler, STREAM, receive payload size = %i, pico file position = %i\r\n", 
  //  receive_subpacket.payload_size, receive_file.pico_file_position);

  //uart_putc_raw(uart0, XOFF);

  stdio_putchar_raw(XOFF);

 // zmodem_write_payload_to_pico_flash();

  //transmit_ack_position_header(ftell(receive_file.pico_file));

}

void zmodem_receive_subpacket_checksum() {

  receive_subpacket.checksum_bytes[0] = zmodem_receive_zdle_escaped_value() & 0xff;
  receive_subpacket.checksum_bytes[1] = zmodem_receive_zdle_escaped_value() & 0xff;

  if (receive_frame.frame_encoding == 'C') {

    receive_subpacket.checksum_bytes[2] = zmodem_receive_zdle_escaped_value() & 0xff;
    receive_subpacket.checksum_bytes[3] = zmodem_receive_zdle_escaped_value() & 0xff;

  } else {

    receive_subpacket.checksum_bytes[2] = 0;
    receive_subpacket.checksum_bytes[3] = 0;

  };

}

