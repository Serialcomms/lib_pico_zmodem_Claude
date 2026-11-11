#ifndef ZMODEM_HEX_FRAME_TRANSMIT_H
#define ZMODEM_HEX_FRAME_TRANSMIT_H

#include <stddef.h>
#include <stdint.h>

void transmit_header_type_hex(uint8_t *header_data, size_t header_size);
void transmit_position_header(uint32_t file_position);
void transmit_zdata_header(uint32_t file_position);
void transmit_zeof_header(uint32_t file_position);
void transmit_nak_header(uint32_t file_position);
void transmit_ack_position_header(uint32_t file_position);
void transmit_fin_position_header(uint32_t file_position);
void transmit_zfile_header(uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3);
void transmit_zrinit_header(uint8_t F0, uint8_t F1, uint8_t F2, uint8_t F3);
void transmit_zrqinit_header();
void transmit_file_skip_header();
void update_tx_header_buffer(uint32_t file_position);
void transmit_last_header_again(void);
void transmit_cancel_sequence(void);

#endif