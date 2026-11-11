#ifndef ZMODEM_SUB_PACKET_TRANSMIT_H
#define ZMODEM_SUB_PACKET_TRANSMIT_H

#include <stdbool.h>
#include <stddef.h>

void zmodem_send_subpacket(bool send_crc32);
void zmodem_send_subpacket_crc_16();
void zmodem_send_subpacket_crc_32();


void show_subpacket_buffer(size_t buffer_bytes);

#endif
