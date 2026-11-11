#include "pico/stdlib.h"
#include "string.h"
#include "stdlib.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
#include "pico_zmodem_tx_zdle_values.h"
//#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_tx_sub_packet.h"
#include "pico_zmodem_crc_tables.h"

extern void dma_printf(const char *format, ...);

extern char get_printing_ascii_char(char test_char);

//extern uint32_t generate_crc_32(int b, int c) ;

extern uint16_t update_crc_16(int cp, int crc);

//uint16_t generate_crc_16(int cp, int crc);

uint32_t generate_crc_32(uint8_t data_byte, uint32_t CRC);

extern uint32_t update_crc_32( uint32_t crc, unsigned char c ) ;

extern zmodem_frame_t receive_frame;

zmodem_subpacket_t send_subpacket;

#define CRC32_POLY 0xEDB88320 // reversed 0x04C11DB7

uint32_t software_crc32(uint32_t crc, uint8_t data) {
	
    int i;
	
    crc ^= data;

	for (i = 8; i > 0; i--) {
		
        if ((crc & 1) == 0)
			crc >>= 1;
		else
			crc = (crc >> 1) ^ CRC32_POLY;
	}
	
    return crc;
}

/* CRC16 polynomial 0x1021, initial value 0x0000 */
static uint16_t tx_zmodem_subpacket_calculate_crc16(uint16_t crc, uint8_t b) {
   
    crc ^= (uint16_t)b << 8;

    for (int i = 0; i < 8; i++) {

        crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : (crc << 1);
    }
       
    return crc;
}

static uint16_t tx_zmodem_subpacket_crc16(const uint8_t *data, size_t len) {
    
    uint16_t crc = 0;

    for (size_t i = 0; i < len; ++i) {

        crc = tx_zmodem_subpacket_calculate_crc16(crc, data[i]);
    }
    
    return crc;
}


static void tx_subpacket_data_hex(uint8_t hex_byte) {

    char *tx_hex_digits = "0123456789abcdef";

    stdio_putchar_raw(tx_hex_digits[hex_byte >> 4]);

    stdio_putchar_raw(tx_hex_digits[hex_byte & 0x0f]);

}

void zmodem_send_subpacket(bool send_crc32) {

    if (send_crc32) {

        zmodem_send_subpacket_crc_32();

    } else {

        zmodem_send_subpacket_crc_16();

    }

}


void zmodem_send_subpacket_crc_16() {

    uint32_t payload_index = 0;

    size_t subpacket_size = send_subpacket.payload_size;
  
    send_subpacket.CRC16 = 0;
  
    send_subpacket.timeout = false;

  while (payload_index < subpacket_size) {   // an empty subpacket sends no data bytes

    uint8_t send_byte = send_subpacket.payload_bytes[payload_index];

    update_tx_crc_16(send_byte);

   // while (!uart_is_writable(uart0)) {}

    send_zdle_escaped_char(send_byte);

    payload_index += 1;

  }

    //uart_tx_wait_blocking(uart0);

    //uart_putc_raw(uart0, Z_DLE);
    //uart_putc_raw(uart0, send_subpacket.type_number);


    stdio_putchar_raw(Z_DLE);
    stdio_putchar_raw(send_subpacket.type_number);
    
    update_tx_crc_16(send_subpacket.type_number);

    update_tx_crc_16(0);

    update_tx_crc_16(0);

    uint8_t CRC16_BYTE_0 = (send_subpacket.CRC16 >> 8) & 0xff;
    uint8_t CRC16_BYTE_1 = send_subpacket.CRC16 & 0xff;

    send_zdle_escaped_char(CRC16_BYTE_0);
    send_zdle_escaped_char(CRC16_BYTE_1);

    if (send_subpacket.type_number == Z_CRCW) {

        stdio_putchar_raw(XON);     // only after ZCRCW, as the spec says
    }

}


// CRC-32 subpackets: the CRC covers the data and the frame-end letter, and
// is sent inverted, low byte first.

void zmodem_send_subpacket_crc_32() {

    uint32_t crc = 0xffffffff;

    for (size_t i = 0; i < send_subpacket.payload_size; i++) {

        uint8_t send_byte = send_subpacket.payload_bytes[i];

        crc = update_crc_32(crc, send_byte);

        send_zdle_escaped_char(send_byte);
    }

    stdio_putchar_raw(Z_DLE);
    stdio_putchar_raw(send_subpacket.type_number);

    crc = ~update_crc_32(crc, send_subpacket.type_number);

    for (int i = 0; i < 4; i++) {

        send_zdle_escaped_char((crc >> (8 * i)) & 0xff);
    }

    if (send_subpacket.type_number == Z_CRCW) {

        stdio_putchar_raw(XON);
    }
}



void tx_32_data(int sub_frame_type, unsigned char *p, int l) {

    /*

    unsigned long crc;

    crc = 0xffffffffl;

    while (l > 0) {
        crc = UPDCRC32(*p, crc);
        tx(*p++);
        l--;
    }

    crc = UPDCRC32(sub_frame_type, crc);



    #define UPDCRC32(b, c)    (crc32tab[((int)(c) ^ (b)) & 0xff] ^ (((c) >> 8) & 0x00FFFFFF))

    tx_raw(Z_DLE);
    tx_raw(sub_frame_type);

    crc = ~crc;

    tx((int)(crc)&0xff);
    tx((int)(crc >> 8) & 0xff);
    tx((int)(crc >> 16) & 0xff);
    tx((int)(crc >> 24) & 0xff);

    */
}

void tx_16_data(int sub_frame_type, unsigned char *p, int l) {

    /*

    unsigned short crc;


    crc = 0;

    while (l > 0) {
        crc = UPDCRC16(*p, crc);
        tx(*p++);
        l--;
    }

    crc = UPDCRC16(sub_frame_type, crc);

    tx_raw(Z_DLE);
    tx_raw(sub_frame_type);

    crc = UPDCRC16(0, crc);
    crc = UPDCRC16(0, crc);

    tx(crc >> 8);
    tx(crc);

    */
}

// send a data subpacket using crc 16 or crc 32 as desired by the receiver

void tx_data(int sub_frame_type, unsigned char *p, int l) {
 
/*  
    if (want_fcs_32 && can_fcs_32) {
        tx_32_data(sub_frame_type, p, l);
    } else {
        tx_16_data(sub_frame_type, p, l);
    }

    if (sub_frame_type == ZCRCW) {
        tx_raw(XON);
    }

    tx_flush();

    */  
}



//extern unsigned short int crc16tab[0x100];
//extern unsigned long crc32tab[0x100];

//#define UPDCRC16(cp, crc) (crc16tab[(((crc) >> 8) & 255)] ^ ((crc) << 8) ^ (cp))

//#define UPDCRC32(b, c)    (crc32tab[((int)(c) ^ (b)) & 0xff] ^ (((c) >> 8) & 0x00FFFFFF))


void show_subpacket_buffer(size_t buffer_bytes) {

    size_t remainder = buffer_bytes % 8;

    size_t buffer_index = 0;

    buffer_bytes += remainder;

    do {

        dma_printf("zmodem subpacket sending payload bytes = %02x %02x %02x %02x %02x %02x %02x %02x\t%c %c %c %c %c %c %c %c\r\n", 

        send_subpacket.payload_bytes[buffer_index + 0],
        send_subpacket.payload_bytes[buffer_index + 1],
        send_subpacket.payload_bytes[buffer_index + 2],
        send_subpacket.payload_bytes[buffer_index + 3],
        send_subpacket.payload_bytes[buffer_index + 4],
        send_subpacket.payload_bytes[buffer_index + 5],
        send_subpacket.payload_bytes[buffer_index + 6],
        send_subpacket.payload_bytes[buffer_index + 7],

        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 0]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 1]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 2]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 3]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 4]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 5]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 6]),
        get_printing_ascii_char(send_subpacket.payload_bytes[buffer_index + 7])

        );

        buffer_index += 8;

    } while (buffer_index < buffer_bytes); 

}