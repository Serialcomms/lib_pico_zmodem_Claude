# Host build of lib_pico_zmodem's receiver, for tests/host/zmodem_test.py.
LIB    = ../../lib_pico_zmodem
CC     = cc
CFLAGS = -std=gnu11 -funsigned-char -g -O1 -Wall -Wextra -Wno-unused-parameter \
         -fsanitize=address,undefined -fno-sanitize-recover=undefined \
         -I. -I$(LIB)
SRCS   = $(filter-out $(LIB)/pico_zmodem_frame_tx.c,$(wildcard $(LIB)/pico_zmodem_*.c))

all: zmodem_rx zmodem_tx

zmodem_rx: rx_main.c host_sdk.c $(SRCS) $(wildcard $(LIB)/*.h)
	$(CC) $(CFLAGS) rx_main.c host_sdk.c $(SRCS) -o $@

zmodem_tx: tx_main.c host_sdk.c $(SRCS) $(wildcard $(LIB)/*.h)
	$(CC) $(CFLAGS) tx_main.c host_sdk.c $(SRCS) -o $@

test: zmodem_rx zmodem_tx
	python3 zmodem_test.py && python3 zmodem_tx_test.py

clean:
	rm -f zmodem_rx zmodem_tx

.PHONY: all test clean
