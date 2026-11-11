#ifndef ZMODEM_ZDLE_VALUES_RECEIVE_H
#define ZMODEM_ZDLE_VALUES_RECEIVE_H

#include <stdbool.h>
#include <stdint.h>

// Values zmodem_receive_zdle_escaped_value() returns besides data bytes 0x00-0xff

#define ZDLE_FRAME_END_CRCE   (0x1000 + Z_CRCE)   // ZDLE h: subpacket ends, frame ends
#define ZDLE_FRAME_END_CRCG   (0x1000 + Z_CRCG)   // ZDLE i: subpacket ends, frame continues
#define ZDLE_FRAME_END_CRCQ   (0x1000 + Z_CRCQ)   // ZDLE j: subpacket ends, ZACK expected
#define ZDLE_FRAME_END_CRCW   (0x1000 + Z_CRCW)   // ZDLE k: subpacket ends, frame ends, ZACK expected
#define ZDLE_BAD_ESCAPE       0x2000              // ZDLE followed by a byte ZMODEM never sends
#define ZDLE_CANCELLED        0x3000              // five CAN in a row: sender aborted
#define ZDLE_TIMEOUT          PICO_ERROR_TIMEOUT

#define ZMODEM_RX_CHAR_TIMEOUT_US (1000u * 1000u)   // within a header or subpacket

int zmodem_rx_char(uint32_t timeout_us);
bool zmodem_rx_cancel_received(void);
void zmodem_rx_cancel_reset(void);

int zmodem_receive_zdle_escaped_value(void);
int zmodem_convert_zdle_escaped_byte(void);

#endif
