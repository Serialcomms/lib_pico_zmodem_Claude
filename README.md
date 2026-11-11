# lib_pico_zmodem

ZMODEM file transfer for the Raspberry Pi Pico C SDK, over the Pico's stdio
(UART or USB). It receives files from a host into the Pico's file system
(for example [pico_spiffs](https://github.com/Serialcomms/Pico-spiffs)), and
sends files from it, using the C library's `fopen`/`fread`/`fwrite`.

```cmake
add_subdirectory(path/to/lib_pico_zmodem)
target_link_libraries(my_app pico_stdlib lib_pico_zmodem)
```

The library logs through `dma_printf()` (declared in `pico_dma_printf.h`),
which the application provides; it is not linked by this library.

```c
#include "pico_zmodem_file_rx.h"
#include "pico_zmodem_file_tx.h"

bool received = zmodem_receive_file();            // host runs: sz file ...
bool sent = zmodem_send_file(argc, argv);         // host runs: rz
```

Both return `true` only if every file arrived complete. A file that fails
part-way (cancelled, too many errors, volume full) is removed, so a short
file is never left looking like a good one.

## Receiving on a Pico: sender settings

**Important on the Raspberry Pi Pico, or any device without an operating
system.** A flash write blocks the Pico for milliseconds: longer than the
UART's 32-byte FIFO lasts (about 3 ms at 115200 baud). Data that arrives
during a write is lost. By default a ZMODEM sender streams `ZCRCG`
subpackets without waiting, which the Pico cannot receive reliably.

So the Pico must make the sender wait after each block until the data is in
flash. The receiver's ZRINIT header asks for this: it sets `ZF0_CANFDX`
(full duplex, which lets the sender use `ZCRCQ` query subpackets), leaves out
`ZF0_CANOVIO` (cannot receive during disk I/O), and gives a 1 KB receive
buffer in ZP0/ZP1. The Pico sends `ZACK` only after each block is written and
flushed.

**With lrzsz `sz`, also give the window size,** or it still streams:

    sz -vv --zmodem -b -w 1024 file

`-w 1024` makes `sz` send a `ZCRCQ` subpacket every 1 KB and wait for the
Pico's `ZACK`. `-b` is binary mode (no line-end conversion).

Other senders: if a transfer stalls or files arrive short, look for a window
or block-size setting and set it to 1024.

**Sending from the Pico** needs no settings: it reads the receiver's
capabilities from ZRINIT and streams to a PC's `rz`, or waits for `ZACK`
every 1 KB to another Pico.

**Do not print to stdio during a transfer.** ZMODEM uses the same line;
`printf` output would go down it in the middle of a session.

**Check the volume has room.** On SPIFFS, a 4 MB volume holds about 3.5 MB of
files, and a file received under a new name needs space beside the old copy.
A write or close that fails cancels the session and removes the partial file.

## Protocol

Follows the ZMODEM description on the
[Synchronet wiki](https://wiki.synchro.net/ref:zmodem): hex and binary
headers, CRC-16 and CRC-32 (offered by the receiver and used by the sender
when the other end offers it), ZDLE escaping, and error recovery with ZRPOS
in both directions. Not supported: compression, encryption, ZCOMMAND, and
resuming an interrupted file (the receiver always starts from byte 0).

## Tests

`tests/host` builds the library on Linux and runs it against an independent
ZMODEM sender and receiver written in Python, with line errors injected:

    make -C tests/host test

See [tests/host/README.md](tests/host/README.md).
