#!/usr/bin/env python3
"""
zmodem_tx_test.py - drives lib_pico_zmodem's sender (./zmodem_tx, built by
'make') with an independent ZMODEM receiver, over pipes, and checks the
files it receives. The receiver behaves as rz does: ZRPOS from the last good
byte after any bad subpacket, positions checked on ZDATA and ZEOF. It can
offer different capabilities, corrupt bytes coming from the sender, garble
its own replies, lose ZACKs, refuse a file, or resume part-way through.

    make test                         (runs this after zmodem_test.py)
    python3 zmodem_tx_test.py -v name ...
"""
import os
import queue
import random
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import zlib

from zmodem_test import (CAN, CANFC32, CANFDX, CANOVIO, ZACK, ZCRCE, ZCRCG, ZCRCQ, ZCRCW, ZDATA,
                         ZDLE, ZEOF, ZFILE, ZFIN, ZNAK, ZPAD, ZRINIT, ZRPOS, ZRQINIT, ZSKIP,
                         TestFailure, all_bytes, crc16, crc32, hex_header, pattern,
                         position_bytes, position_of)

HERE = os.path.dirname(os.path.abspath(__file__))
TX_BINARY = os.path.join(HERE, "zmodem_tx")
CRC32_RESIDUE = 0x2144DF1C     # zlib.crc32 (inverted) over data plus its CRC; the register itself gives 0xDEBB20E3
END, BAD, TIMEOUT, CANCELLED = "end", "bad", "timeout", "cancelled"


class SenderLine:
    """Pipes to ./zmodem_tx. Bytes from the sender may be corrupted on the
    way in; our replies may be garbled on the way out."""

    def __init__(self, workdir, names, rng, opts, log):
        env = dict(os.environ, ZMODEM_LOG="1") if log else None
        self.proc = subprocess.Popen([TX_BINARY] + names, cwd=workdir, stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE,
                                     stderr=None if log else subprocess.DEVNULL, env=env)
        self.rng = rng
        self.corrupt_in = opts.get("corrupt_in", 0.0)
        self.corrupt_out = opts.get("corrupt_out", 0.0)
        self.corruptions = 0
        self.inbox = queue.Queue()
        self.cans = 0
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        while True:
            chunk = self.proc.stdout.read1(4096)
            if not chunk:
                self.inbox.put(None)
                return
            for b in chunk:
                if self.corrupt_in and self.rng.random() < self.corrupt_in:
                    b ^= 1 << self.rng.randrange(8)
                    self.corruptions += 1
                self.inbox.put(b)

    def get(self, timeout):
        try:
            b = self.inbox.get(timeout=max(0.0, timeout))
        except queue.Empty:
            return None
        if b is None:
            raise EOFError
        self.cans = self.cans + 1 if b == CAN else 0
        return b

    def send(self, data):
        data = bytearray(data)
        if self.corrupt_out and self.rng.random() < self.corrupt_out:
            i = self.rng.randrange(len(data))
            data[i] ^= 1 << self.rng.randrange(8)
            self.corruptions += 1
        try:
            self.proc.stdin.write(bytes(data))
            self.proc.stdin.flush()
        except (BrokenPipeError, ValueError):
            pass


class Decoder:
    """ZDLE decoding, headers and subpackets, from a SenderLine."""

    def __init__(self, line):
        self.line = line

    def zdl_read(self, timeout=2.0):
        c = self.line.get(timeout)
        while c in (0x11, 0x13, 0x91, 0x93):
            c = self.line.get(timeout)
        if c is None:
            return TIMEOUT, None
        if c != ZDLE:
            return "byte", c
        c = self.line.get(timeout)
        while c == CAN and self.line.cans < 5:
            c = self.line.get(timeout)
        if self.line.cans >= 5:
            return CANCELLED, None
        if c is None:
            return TIMEOUT, None
        if c in (ZCRCE, ZCRCG, ZCRCQ, ZCRCW):
            return END, c
        if c == ord("l"):
            return "byte", 0x7F
        if c == ord("m"):
            return "byte", 0xFF
        if (c & 0x60) == 0x40:
            return "byte", c ^ 0x40
        return BAD, None

    def escaped_bytes(self, count):
        out = bytearray()
        for _ in range(count):
            kind, value = self.zdl_read()
            if kind != "byte":
                return None
            out.append(value)
        return bytes(out)

    def read_header(self, timeout):
        """(type, info, encoding), or TIMEOUT, BAD or CANCELLED."""
        deadline = time.time() + timeout
        while time.time() < deadline:
            c = self.line.get(deadline - time.time())
            if self.line.cans >= 5:
                return CANCELLED
            if c != ZPAD:
                continue
            while c == ZPAD:
                c = self.line.get(2.0)
            if c != ZDLE:
                continue
            enc = self.line.get(2.0)
            if enc in (ord("A"), ord("B"), ord("C")):
                return self.header_body(enc)
        return TIMEOUT

    def header_body(self, enc):
        if enc == ord("B"):
            text = bytes(self.line.get(2.0) or 0 for _ in range(14))
            try:
                raw = bytes.fromhex(text.decode())
            except (ValueError, UnicodeDecodeError):
                return BAD
            ok = crc16(raw[:5]) == (raw[5] << 8 | raw[6])
        elif enc == ord("A"):
            raw = self.escaped_bytes(7)
            ok = raw is not None and crc16(raw) == 0
        else:
            raw = self.escaped_bytes(9)
            ok = raw is not None and zlib.crc32(raw) & 0xFFFFFFFF == CRC32_RESIDUE
        return (raw[0], raw[1:5], enc) if ok else BAD

    def read_subpacket(self, enc):
        """(data, frame end), or None if bad."""
        data = bytearray()
        while len(data) <= 1024:
            kind, value = self.zdl_read()
            if kind == "byte":
                data.append(value)
            elif kind == END:
                return self.check_subpacket(data, value, enc)
            else:
                return None
        return None

    def check_subpacket(self, data, end, enc):
        size = 4 if enc == ord("C") else 2
        check = self.escaped_bytes(size)
        if check is None:
            return None
        body = bytes(data) + bytes((end,)) + check
        if enc == ord("C"):
            ok = zlib.crc32(body) & 0xFFFFFFFF == CRC32_RESIDUE
        else:
            ok = crc16(body) == 0
        return (bytes(data), end) if ok else None


class Receiver:
    def __init__(self, line, opts):
        self.line = line
        self.d = Decoder(line)
        self.o = opts
        self.files = {}
        self.name = None
        self.data = None
        self.ends_seen = set()
        self.zrpos_sent = 0

    def reply(self, ftype, info=bytes(4)):
        if ftype == ZRPOS:
            self.zrpos_sent += 1
        self.line.send(hex_header(ftype, info))

    def zrinit(self):
        flags = self.o.get("flags", CANFDX | CANOVIO | CANFC32)
        buf = self.o.get("buffer", 0)
        self.reply(ZRINIT, bytes((buf & 0xFF, buf >> 8, 0, flags)))

    def have(self):
        return len(self.data)

    def run(self):
        self.zrinit()
        silent = 0
        while True:
            h = self.d.read_header(1.0)
            if h == CANCELLED:
                return "cancelled"
            if h == TIMEOUT:
                silent += 1
                if silent > 30:
                    raise TestFailure("sender went silent")
                self.on_silence()
                continue
            silent = 0
            if h == BAD:
                if self.data is None:
                    self.zrinit()
                continue
            if self.handle(h) == "done":
                return "done"

    def on_silence(self):
        if self.data is not None:
            self.reply(ZRPOS, position_bytes(self.have()))
        else:
            self.zrinit()

    def handle(self, h):
        ftype, info, enc = h
        if ftype == ZRQINIT:
            self.zrinit()
        elif ftype == ZFILE:
            self.on_file(enc)
        elif ftype == ZDATA:
            self.on_data(position_of(info), enc)
        elif ftype == ZEOF:
            self.on_eof(position_of(info))
        elif ftype == ZFIN:
            self.reply(ZFIN)
            for _ in range(2):
                self.line.get(1.0)
            return "done"
        return None

    def on_file(self, enc):
        sp = self.d.read_subpacket(enc)
        if sp is None:
            self.reply(ZNAK)
            return
        name = sp[0].split(b"\0")[0].decode()
        if name in self.o.get("skip", ()):
            self.reply(ZSKIP)
            return
        self.name = name
        resume = self.o.get("resume", {}).get(name, b"")
        self.data = bytearray(resume)
        self.reply(ZRPOS, position_bytes(self.have()))

    def on_data(self, pos, enc):
        if self.data is None:
            return
        if pos != self.have():
            self.reply(ZRPOS, position_bytes(self.have()))
            return
        while True:
            sp = self.d.read_subpacket(enc)
            if sp is None:
                self.reply(ZRPOS, position_bytes(self.have()))
                return
            chunk, end = sp
            self.data += chunk
            self.ends_seen.add(chr(end))
            if end in (ZCRCQ, ZCRCW) and not self.lose_ack():
                self.reply(ZACK, position_bytes(self.have()))
            if end in (ZCRCE, ZCRCW):
                return

    def lose_ack(self):
        p = self.o.get("lose_ack", 0.0)
        return p and self.line.rng.random() < p

    def on_eof(self, pos):
        if self.data is None:
            self.zrinit()
        elif pos == self.have():
            self.files[self.name] = bytes(self.data)
            self.data = None
            self.zrinit()
        else:
            self.reply(ZRPOS, position_bytes(self.have()))


FILES = {"alpha.txt": b"Pico sending\n" * 40, "empty.bin": b"",
         "bravo.bin": pattern(150 * 1024, 11), "exact.bin": all_bytes(3072)}

SCENARIOS = {
    # name: (receiver options, expected frame ends seen, sender should succeed)
    "streaming, CRC-32 (rz)":     ({}, {"i", "h"}, True),
    "streaming, CRC-16":          ({"flags": CANFDX | CANOVIO}, {"i", "h"}, True),
    "1 KB buffer (Pico rx)":      ({"flags": CANFDX | CANFC32, "buffer": 1024}, {"k", "h"}, True),
    "4 KB buffer":                ({"flags": CANFDX | CANOVIO, "buffer": 4096}, {"i", "k", "h"}, True),
    "no overlapped I/O":          ({"flags": CANFDX}, {"k", "h"}, True),
    "corrupt in, streaming":      ({"corrupt_in": 1 / 4000}, None, True),
    "corrupt in, 1 KB buffer":    ({"corrupt_in": 1 / 3000, "buffer": 1024,
                                    "flags": CANFDX | CANFC32}, None, True),
    "garbled replies":            ({"corrupt_out": 0.2, "buffer": 1024,
                                    "flags": CANFDX | CANFC32}, None, True),
    "lost ZACKs":                 ({"lose_ack": 0.1, "buffer": 1024,
                                    "flags": CANFDX | CANFC32}, None, True),
    "receiver resumes":           ({"resume": {"bravo.bin": FILES["bravo.bin"][:50000]}}, None, True),
    "receiver skips a file":      ({"skip": ("alpha.txt",)}, None, False),
}


def run_scenario(name, verbose, seed):
    opts, ends_expected, should_succeed = SCENARIOS[name]
    workdir = tempfile.mkdtemp(prefix="zm_tx_")
    for fname, data in FILES.items():
        with open(os.path.join(workdir, fname), "wb") as f:
            f.write(data)
    rng = random.Random(zlib.crc32(name.encode()) + seed)
    line = SenderLine(workdir, list(FILES), rng, opts, verbose)
    receiver = Receiver(line, opts)
    start = time.time()
    try:
        try:
            receiver.run()
        except EOFError:
            raise TestFailure("sender exited before ZFIN")
        try:
            status = line.proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            raise TestFailure("sender did not finish")
        return check(receiver, line, status, ends_expected, should_succeed, opts, time.time() - start)
    finally:
        if line.proc.poll() is None:
            line.proc.kill()
        shutil.rmtree(workdir, ignore_errors=True)


def check(receiver, line, status, ends_expected, should_succeed, opts, seconds):
    if (status == 0) != should_succeed:
        raise TestFailure(f"sender exit status {status}")
    for fname, data in FILES.items():
        if fname in opts.get("skip", ()):
            if fname in receiver.files:
                raise TestFailure(f"{fname} sent although skipped")
            continue
        got = receiver.files.get(fname)
        if got != data:
            raise TestFailure(f"{fname}: got {None if got is None else len(got)} bytes, want {len(data)}")
    if ends_expected is not None and receiver.ends_seen != ends_expected:
        raise TestFailure(f"frame ends {sorted(receiver.ends_seen)}, want {sorted(ends_expected)}")
    return (f"{len(receiver.files)} files, {line.corruptions} corruptions, "
            f"{receiver.zrpos_sent} ZRPOS, {seconds:.1f} s")


def main():
    args = sys.argv[1:]
    verbose = "-v" in args
    seed = int(os.environ.get("ZMODEM_SEED", "0"))
    chosen = [a for a in args if a != "-v"] or list(SCENARIOS)
    failures = 0
    for name in chosen:
        try:
            print(f"  ok    {name:28} {run_scenario(name, verbose, seed)}")
        except TestFailure as e:
            failures += 1
            print(f"  FAIL  {name:28} {e}")
    print(f"{len(chosen) - failures} passed, {failures} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
