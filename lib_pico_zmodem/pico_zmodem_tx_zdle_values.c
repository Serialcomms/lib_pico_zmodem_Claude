#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico_zmodem_tx_hex_frame.h"
#include "pico_zmodem_tx_zdle_values.h"

extern zmodem_frame_t receive_frame;

void send_zdle_escaped_char(uint8_t send_char) {

    switch (send_char) {

		case Z_DLE:		stdio_putchar_raw(Z_DLE);		stdio_putchar_raw(Z_DLEE);       break;
        case 0x10:		stdio_putchar_raw(Z_DLE);		stdio_putchar_raw(0x10 ^ 0x40);  break;
        case 0x11:		stdio_putchar_raw(Z_DLE);    	stdio_putchar_raw(0x11 ^ 0x40);  break;
        case 0x13:		stdio_putchar_raw(Z_DLE);  		stdio_putchar_raw(0x13 ^ 0x40);  break;
		case 0x91:		stdio_putchar_raw(Z_DLE);		stdio_putchar_raw(0x91 ^ 0x40);  break;
        case 0x93:		stdio_putchar_raw(Z_DLE);  		stdio_putchar_raw(0x93 ^ 0x40);  break;
    
        default:    
        
        if ((send_char & 0x60) == 0) {

			stdio_putchar_raw(Z_DLE);

			stdio_putchar_raw(send_char ^ 0x40);

        } else {

			stdio_putchar_raw(send_char);

        }
        
        break;

    }

}

/*
Send character c with ZMODEM escape sequence encoding.

void zsendline(register int c) {
	switch (c &= 0xFF) {
		case 0xFF:
			lastsent = c;
			if (Zctlesc || Zsendmask[32]) {
				xsendline(ZDLE);  c = ZRUB1;
			}
			xsendline(c);
			break;
		case ZDLE:
			xsendline(ZDLE);  xsendline (lastsent = (c ^= 0x40));
			break;
		case 0x11: case 0x13:
		case 0x91: case 0x93:
			xsendline(ZDLE);  c ^= 0x40;  xsendline(lastsent = c);
			break;
		default:
			if (((c & 0x60) == 0) && (Zctlesc || Zsendmask[c & 0x1F])) {
				xsendline(ZDLE);  c ^= 0x40;
			}
			xsendline(lastsent = c);
	}
}

*/
