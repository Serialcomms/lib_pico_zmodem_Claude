
#include "pico/stdlib.h"
#include "string.h"
#include "stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_frame_rx.h"
#include "pico_zmodem_rx_hex_frame.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_rx_bin_frame.h"
//#include "pico_zmodem_rx_sub_packet.h"
#include "pico_zmodem_tx_sub_packet.h"

//extern void dma_printf(const char *format, ...);

extern char get_printing_ascii_char(char test_char);

extern zmodem_subpacket_t send_subpacket;

#include "pico_zmodem_crc_tables.h"

//#define UPDCRC16(cp, crc) (crc16tab[(((crc) >> 8) & 255)] ^ ((crc) << 8) ^ (cp))

//#define UPDCRC32(b, c)    (crc32tab[((int)(c) ^ (b)) & 0xff] ^ (((c) >> 8) & 0x00FFFFFF))

void update_tx_crc_16(int cp) {

    send_subpacket.CRC16 = update_crc_16(send_subpacket.CRC16, cp);

}

uint16_t update_crc_16(int crc, int cp) {
    
    uint8_t CRC16_index = (crc >> 8) & 0xff;

    uint16_t CRC16_entry = CRC16_table[CRC16_index];

    uint16_t CRC16_result = CRC16_entry ^ ((crc << 8) ^ (cp));

    return CRC16_result;

}

uint32_t generate_crc_32(uint8_t data_byte, uint32_t CRC) {

    //return (CRC32_table[((int)CRC ^ data_byte) & 0xff] ^ ((CRC >> 8) & 0x00FFFFFF));

    int32_t SIGNED_CRC = (int32_t)CRC;

    uint8_t CRC32_index = (SIGNED_CRC ^ data_byte) & 0xff;

    uint32_t CRC32_entry = CRC32_table[CRC32_index];

    uint32_t CRC32_result = CRC32_entry ^ ((CRC >> 8) & 0x00FFFFFF);

    return CRC32_result;
     
}

uint32_t update_crc_32( uint32_t crc, unsigned char c ) {

	return (crc >> 8) ^ CRC32_table[ (crc ^ (uint32_t) c) & 0x000000FFul ];

}  /* update_crc_32 */

