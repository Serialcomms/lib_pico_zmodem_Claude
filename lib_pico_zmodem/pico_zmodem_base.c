
#include "pico/stdlib.h"
#include "pico_dma_printf.h"
#include "pico_zmodem_base.h"

const zmodem_frame_lookup_type_t ZMODEM_FRAME_TYPE_DECODER[] = {

    [Z_RQINIT]    = { NULL,              "Z_RQINIT"      ,   "(s->r) request receive init"               }, 
    [Z_RINIT]     = { NULL,              "Z_RINIT"       ,   "(r->s) receive init"                       },
    [Z_SINIT]     = { NULL,              "Z_SINIT"       ,   "(s->r) send init sequence (optional)"      },
    [Z_ACK]       = { NULL,              "Z_ACK"         ,   "(s<->r) ack to ZRQINIT ZRINIT or ZSINIT"   },
    [Z_FILE]      = { NULL,              "Z_FILE"        ,   "(s->r) file name"                          },
    [Z_SKIP]      = { NULL,              "Z_SKIP"        ,   "(r->s) skip this file"                     },
    [Z_NAK]       = { NULL,              "Z_NAK"         ,   "last packet was corrupted"                 },
    [Z_ABORT]     = { NULL,              "Z_ABORT"       ,   "abort batch transfers"                     },
    [Z_FIN]       = { NULL,              "Z_FIN"         ,   "(s<->r) finish session"                    },
    [Z_RPOS]      = { NULL,              "Z_RPOS"        ,   "(r->s) resume data transmission here"      },
    [Z_DATA]      = { NULL,              "Z_DATA"        ,   "(s->r) data packet(s) follow"              },
    [Z_EOF]       = { NULL,              "Z_EOF"         ,   "(s->r) end of file reached"                },
    [Z_FERR]      = { NULL,              "Z_FERR"        ,   "fatal read or write error detected (?)"    },
    [Z_CRC]       = { NULL,              "Z_CRC"         ,   "request for file CRC and response (?)"     },
    [Z_CHALLENGE] = { NULL,              "Z_CHALLENGE"   ,   "(r->s) security challenge"                 },
    [Z_COMPL]     = { NULL,              "Z_COMPL"       ,   "request is complete (?)"                   },
    [Z_CAN]       = { NULL,              "Z_CAN"         ,   "pseudo frame;  other end cancelled"        },
    [Z_FREECNT]   = { NULL,              "Z_FREECNT"     ,   "(s->r) request free bytes on file system"  },
    [Z_COMMAND]   = { NULL,              "Z_COMMAND"     ,   "(s->r) issue command"                      },
    [Z_STDERR]    = { NULL,              "Z_STDERR"      ,   "output data to stderr (?)"                 },
    
    [Z_WAITING]   = { NULL,              "Z_WAITING"     ,   "pseudo frame type: waiting for new frame"  },
    [Z_SENDING]   = { NULL,              "Z_SENDING"     ,   "pseudo frame type: transmitting frame"     },
    [Z_RECEIVE]   = { NULL,              "Z_RECEIVING"   ,   "pseudo frame type: receiving frame"        },
    [Z_TIMEOUT]   = { NULL,              "Z_TIMEOUT"     ,   "pseudo frame type: stdio timeout"          },
    [Z_INVALID]   = { NULL,              "Z_INVALID"     ,   "pseudo frame type: garbled header"         }
  
};

const zmodem_zdle_lookup_type_t ZMODEM_ZDLE_TYPE_DECODER[] = {

    [0] = { "Z_CRCE" ,   "Z_CRCE [END]   subpacket end, frame end,       header packet next" }, 
    [1] = { "Z_CRCG" ,   "Z_CRCG [GO]    subpacket end, frame continues, nonstop"            },
    [2] = { "Z_CRCQ" ,   "Z_CRCQ [QUERY] subpacket end, frame continues, ZACK expected"      },
    [3] = { "Z_CRCW" ,   "Z_CRCW [WAIT]  subpacket end, frame end,       ZACK expected"      },
    [4] = { "Z_RUB0" ,   "translate to rubout 0x7f"                                          },
    [5] = { "Z_RUB1" ,   "translate to rubout 0xFF"                                          },

};

#define FRAME_TYPE_COUNT (sizeof(ZMODEM_FRAME_TYPE_DECODER) / sizeof(ZMODEM_FRAME_TYPE_DECODER[0]))

static bool known_frame_type(int zmodem_frame_type) {

    return zmodem_frame_type >= 0 && zmodem_frame_type < (int)FRAME_TYPE_COUNT &&
           ZMODEM_FRAME_TYPE_DECODER[zmodem_frame_type].ZMODEM_FRAME_TEXT_SHORT != NULL;
}

char *get_zmodem_frame_short_text_from_value(int zmodem_frame_type) {

    if (!known_frame_type(zmodem_frame_type)) {

        return "UNKNOWN";

    } else {

        return ZMODEM_FRAME_TYPE_DECODER[zmodem_frame_type].ZMODEM_FRAME_TEXT_SHORT;
    }
}

char *get_zmodem_frame_full_text_from_value(int zmodem_frame_type) {

    if (!known_frame_type(zmodem_frame_type)) {

        return "Unknown Zmodem Frame type";

    } else {

        return ZMODEM_FRAME_TYPE_DECODER[zmodem_frame_type].ZMODEM_FRAME_TEXT_FULL;
    }
}

char *get_zmodem_zdle_short_text_from_value(int zmodem_zdle_type) {

    if (zmodem_zdle_type < Z_CRCE || zmodem_zdle_type > Z_RUB1) {

        return "UNKNOWN";

    } else {

        return ZMODEM_ZDLE_TYPE_DECODER[zmodem_zdle_type - Z_CRCE].ZMODEM_ZDLE_TEXT_SHORT;
    }
}

char *get_zmodem_zdle_full_text_from_value(int zmodem_zdle_type) {

    if (zmodem_zdle_type < Z_CRCE || zmodem_zdle_type > Z_RUB1) {

        return "UNKNOWN";

    } else {

        return ZMODEM_ZDLE_TYPE_DECODER[zmodem_zdle_type - Z_CRCE].ZMODEM_ZDLE_TEXT_FULL;
    }
}

uint8_t convert_ascii_char_to_byte(char ascii_char) {

    // __attribute__((nonstring)) 

  static const char ascii_hex_digits[] = "0123456789abcdef?";

  uint8_t index = 0;

  if (ascii_char >= 'A' && ascii_char <= 'F') {

    ascii_char += 'a' - 'A';    // the spec says lower case; accept either

  }
  
  while (ascii_char != ascii_hex_digits[index] && ascii_hex_digits[index] != '?') {

    index += 1;
    
  }

  if (ascii_hex_digits[index] == '?') {

    dma_printf("ERROR converting ascii char %c (%02x) to byte %02x\r\n", ascii_char, ascii_char, index);

    return 0xff;

  } else {

   // dma_printf("convert ascii char %c (%02x) to byte %02x\r\n", ascii_char, ascii_char, index);

    return index;
  }
}

uint8_t convert_ascii_char_pair_to_byte(char high, char low) {

  uint8_t byte = 0;

  uint8_t byte_lo = convert_ascii_char_to_byte(low);
  uint8_t byte_hi = convert_ascii_char_to_byte(high);

  byte |= (byte_hi & 0x0f) << 4;

  byte |= (byte_lo & 0x0f);

  return byte;
}

uint32_t convert_ascii_to_unsigned_integer(const char *c) {

    size_t i = 0;
    
    uint32_t uint_value = 0;

    
    while (c[i] >= '0' && c[i] <= '9' && c[i] !=0) {

        uint_value *= 10;

        uint_value += c[i] - '0';

        i += 1;
    }

    return uint_value;

}
