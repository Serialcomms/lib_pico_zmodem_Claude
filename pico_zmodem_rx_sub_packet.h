#ifndef ZMODEM_SUB_PACKET_RECEIVE_H
#define ZMODEM_SUB_PACKET_RECEIVE_H

#include <stdbool.h>

void zmodem_receive_sub_packet(void);
bool zmodem_sub_packet_good(void);

extern zmodem_subpacket_t receive_subpacket;

#endif
