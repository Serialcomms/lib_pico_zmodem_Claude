#ifndef ZMODEM_BIN_FRAME_TRANSMIT_H
#define ZMODEM_BIN_FRAME_TRANSMIT_H

#include <stdbool.h>
#include <stdint.h>

void transmit_header_type_binary(const uint8_t header[5], bool crc32);
void transmit_binary_position_header(uint8_t frame_type, uint32_t file_position, bool crc32);
void transmit_binary_flags_header(uint8_t frame_type, uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3, bool crc32);

#endif
