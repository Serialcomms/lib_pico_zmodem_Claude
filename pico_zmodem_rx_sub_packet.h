#ifndef ZMODEM_SUB_PACKET_RECEIVE_H
#define ZMODEM_SUB_PACKET_RECEIVE_H

int zmodem_receive_zdle_escaped_value();
void zmodem_receive_sub_packet();

void zmodem_receive_subpacket_z_crce();
void zmodem_receive_subpacket_z_crcw();
void zmodem_receive_subpacket_z_crcq();
void zmodem_receive_subpacket_z_crcg();

#endif
