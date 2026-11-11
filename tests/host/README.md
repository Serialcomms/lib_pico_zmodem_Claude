# Host tests

The library built on Linux, with small stand-ins for the Pico SDK calls it
uses (`host_sdk.c`, `pico/`), its serial line being stdin and stdout.
`zmodem_test.py` drives the receiver with an independent ZMODEM sender over
pipes: binary and hex headers, CRC-16 and CRC-32, the pacing the receiver
asks for, and line errors injected at random. It also wires the library's
own sender to its receiver.

    make test                                   all scenarios
    python3 zmodem_test.py -v "corrupt 1 in 10"   one scenario, with the log
    ZMODEM_SEED=7 make test                     a different error pattern

Built with `-funsigned-char` (as on ARM) and AddressSanitizer.
