
#ifndef _ZMODEM_CRC_H
#define _ZMODEM_CRC_H

#include <stdint.h>

uint16_t update_crc_16(int crc, int cp);
uint32_t update_crc_32(uint32_t crc, unsigned char c );

void update_tx_crc_16(int cp);

uint32_t generate_crc_32(uint8_t data_byte, uint32_t CRC);

#define ZMODEM_CRC32_RESIDUE 0xDEBB20E3   // CRC-32 over data plus its own checksum

extern const uint16_t CRC16_table[256];
extern const uint32_t CRC32_table[256];

#endif

/* End of crctab.c */