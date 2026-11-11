#ifndef ZMODEM_HEX_FRAME_RECEIVE_H
#define ZMODEM_HEX_FRAME_RECEIVE_H

void zmodem_receive_frame_header_hex();
void zmodem_receive_hex_frame_header_info();
void zmodem_populate_hex_frame_header_info();
void show_rx_hex_header_buffer(uint buffer_bytes);

#endif