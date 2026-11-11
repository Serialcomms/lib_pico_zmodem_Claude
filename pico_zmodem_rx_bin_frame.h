#ifndef ZMODEM_BIN_FRAME_RECEIVE_H
#define ZMODEM_BIN_FRAME_RECEIVE_H

void zmodem_receive_frame_header_binary();
void zmodem_receive_subpacket_checksum();
void zmodem_receive_bin_frame_header_checksum();
void zmodem_receive_bin_frame_header_info();

#endif
