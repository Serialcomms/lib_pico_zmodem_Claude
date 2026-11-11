
#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"
#include "pico/status_led.h"
#include "pico_zmodem_rx_zdle_values.h"

int zmodem_convert_zdle_escaped_byte() {

    static size_t control_c_count = 0;

    int ZDLE_C = PICO_ERROR_TIMEOUT;
   
    //char NEXT_C = stdio_getchar();

    int NEXT_C = stdio_getchar_timeout_us(10000);

        switch (NEXT_C) {

        // zmodem software escapes ZDLE (0x18), 0x10, 0x90, 0x11, 0x91, 0x13, and 0x93.

        case Z_CRCE:  ZDLE_C = 0x1000 + Z_CRCE;  break;
        case Z_CRCG:  ZDLE_C = 0x1000 + Z_CRCG;  break; 
        case Z_CRCQ:  ZDLE_C = 0x1000 + Z_CRCQ;  break; 
        case Z_CRCW:  ZDLE_C = 0x1000 + Z_CRCW;  break;  
        case Z_RUB0:  ZDLE_C = 0x7f;             break;
        case Z_RUB1:  ZDLE_C = 0xff;             break;
        case PICO_ERROR_TIMEOUT: ZDLE_C = PICO_ERROR_TIMEOUT; break;
        //case Z_DLE:   ZDLE_C = Z_DLEE;           break;
         
        default:

            if (NEXT_C == Z_DLE) {

                control_c_count += 1;

                if (control_c_count == 5) {

                    status_led_set_state(1);

                    ZDLE_C = 0x3000;

                } else {

                    ZDLE_C = Z_DLEE;

                }
            
            } else {

                control_c_count = 0;

                ZDLE_C = NEXT_C ^ 0x40;

            }
        
           // ZDLE_C = NEXT_C ^ 0x40;

            // dma_printf("receive Z_DLE converted control escape sequence, NEXT_C = %02x, ZDLE_C = %02x\r\n", NEXT_C, ZDLE_C);

        break;

        }

    return ZDLE_C;

}

int zmodem_receive_zdle_escaped_value() {

    int ZDLE_C;

    //char THIS_C = stdio_getchar();

    int THIS_C = stdio_getchar_timeout_us(10000);

    if (THIS_C == Z_DLE) { 
        
        ZDLE_C = zmodem_convert_zdle_escaped_byte();

    } else {   

        ZDLE_C = THIS_C;

    } 

    return ZDLE_C;

}