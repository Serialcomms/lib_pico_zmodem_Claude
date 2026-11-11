#!/usr/bin/env python3
"""
zmodem_test.py - drives lib_pico_zmodem's receiver (./zmodem_rx, built by
'make') with an independent ZMODEM sender, over pipes, and checks the file
it stores. The sender follows the Synchronet / Forsberg description: binary
headers with ZDLE escaping, CRC-16 or CRC-32, and the subpacket pacing a
receiver asks for (ZCRCW per buffer when ZRINIT gives a buffer size, else
ZCRCG with a ZCRCQ every window). It can corrupt bytes on the line to
exercise the receiver's error recovery.

    make test              all scenarios
    python3 zmodem_test.py -v name ...   chosen scenarios, with the log
"""
import binascii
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

HERE = os.path.dirname(os.path.abspath(__file__))
RX_BINARY = os.path.join(HERE, "zmodem_rx")
TX_BINARY = os.path.join(HERE, "zmodem_tx")

ZPAD, ZDLE, XON, XOFF, CAN = 0x2A, 0x18, 0x11, 0x13, 0x18
ZCRCE, ZCRCG, ZCRCQ, ZCRCW = ord("h"), ord("i"), ord("j"), ord("k")
ZRQINIT, ZRINIT, ZSINIT, ZACK, ZFILE, ZSKIP, ZNAK, ZABORT = 0, 1, 2, 3, 4, 5, 6, 7
ZFIN, ZRPOS, ZDATA, ZEOF, ZFERR = 8, 9, 10, 11, 12
CANFDX, CANOVIO, CANFC32 = 0x01, 0x02, 0x20
NAMES = {0: "ZRQINIT", 1: "ZRINIT", 2: "ZSINIT", 3: "ZACK", 4: "ZFILE", 5: "ZSKIP",
         6: "ZNAK", 7: "ZABORT", 8: "ZFIN", 9: "ZRPOS", 10: "ZDATA", 11: "ZEOF",
         12: "ZFERR"}
ESCAPED = {ZDLE, 0x10, 0x11, 0x13, 0x90, 0x91, 0x93}


class TestFailure(Exception):
    pass


# --- Encoding --------------------------------------------------------------

def escape(data):
    out = bytearray()
    for b in data:
        if b in ESCAPED:
            out += bytes((ZDLE, b ^ 0x40))
        else:
            out.append(b)
    return bytes(out)


def crc16(data):
    return binascii.crc_hqx(bytes(data), 0)


def crc32(data):
    return zlib.crc32(bytes(data)) & 0xFFFFFFFF


def position_bytes(pos):
    return bytes((pos & 0xFF, (pos >> 8) & 0xFF, (pos >> 16) & 0xFF, (pos >> 24) & 0xFF))


def hex_header(ftype, info):
    body = bytes((ftype,)) + info
    c = crc16(body)
    text = (body + bytes((c >> 8, c & 0xFF))).hex().encode()
    tail = b"\r\x8a" + (b"" if ftype in (ZACK, ZFIN) else bytes((XON,)))
    return b"**\x18B" + text + tail


def bin_header(ftype, info, use_crc32):
    body = bytes((ftype,)) + info
    if use_crc32:
        c = crc32(body)
        check = bytes((c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, c >> 24))
        return bytes((ZPAD, ZDLE, ord("C"))) + escape(body + check)
    c = crc16(body)
    return bytes((ZPAD, ZDLE, ord("A"))) + escape(body + bytes((c >> 8, c & 0xFF)))


def subpacket(data, end, use_crc32):
    if use_crc32:
        c = crc32(bytes(data) + bytes((end,)))
        check = bytes((c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, c >> 24))
    else:
        c = crc16(bytes(data) + bytes((end,)))
        check = bytes((c >> 8, c & 0xFF))
    tail = bytes((XON,)) if end == ZCRCW else b""
    return escape(data) + bytes((ZDLE, end)) + escape(check) + tail


# --- The line to the receiver ----------------------------------------------

class Line:
    """Pipes to ./zmodem_rx. Bytes it sends are queued by a reader thread;
    bytes we send can be corrupted at a chosen rate."""

    def __init__(self, workdir, rng, corrupt_rate, log):
        env = dict(os.environ)
        if log:
            env["ZMODEM_LOG"] = "1"
        self.proc = subprocess.Popen([RX_BINARY], cwd=workdir, stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE,
                                     stderr=None if log else subprocess.DEVNULL, env=env)
        self.rng = rng
        self.corrupt_rate = corrupt_rate
        self.corruptions = 0
        self.inbox = queue.Queue()
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        while True:
            b = self.proc.stdout.read(1)
            if not b:
                self.inbox.put(None)
                return
            self.inbox.put(b[0])

    def send(self, data, may_corrupt=True):
        data = bytearray(data)
        if may_corrupt and self.corrupt_rate and self.rng.random() < self.corrupt_rate:
            i = self.rng.randrange(len(data))
            data[i] ^= 1 << self.rng.randrange(8)
            self.corruptions += 1
        try:
            self.proc.stdin.write(bytes(data))
            self.proc.stdin.flush()
        except BrokenPipeError:
            raise TestFailure("receiver exited early")

    def get(self, timeout):
        try:
            b = self.inbox.get(timeout=timeout)
        except queue.Empty:
            return None
        if b is None:
            raise TestFailure("receiver exited early")
        return b

    def read_header(self, timeout):
        """Next valid hex header from the receiver, as (type, info), or None."""
        deadline = time.time() + timeout
        while time.time() < deadline:
            b = self.get(max(0.0, deadline - time.time()))
            if b != ZPAD:
                continue
            found = self._read_hex_header_body(deadline)
            if found:
                return found
        return None

    def _read_hex_header_body(self, deadline):
        prefix = [self.get(max(0.0, deadline - time.time())) for _ in range(3)]
        if prefix != [ZPAD, ZDLE, ord("B")]:
            return None
        text = bytes(self.get(max(0.0, deadline - time.time())) or 0 for _ in range(14))
        try:
            raw = bytes.fromhex(text.decode())
        except (ValueError, UnicodeDecodeError):
            return None
        if crc16(raw[:5]) != (raw[5] << 8 | raw[6]):
            return None
        return raw[0], raw[1:5]

    def finish(self, timeout):
        try:
            self.proc.stdin.close()
        except BrokenPipeError:
            pass
        try:
            return self.proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            raise TestFailure("receiver did not finish")


# --- The sender -------------------------------------------------------------

def position_of(info):
    return info[0] | info[1] << 8 | info[2] << 16 | info[3] << 24


class Sender:
    def __init__(self, line, opts):
        self.line = line
        self.o = opts
        self.use_crc32 = False
        self.rx_buffer = 0
        self.headers = []       # receiver headers seen, by name

    def expect(self, wanted, timeout=3.0):
        h = self.line.read_header(timeout)
        if h:
            self.headers.append(NAMES.get(h[0], str(h[0])))
        return h if h and (wanted is None or h[0] in wanted) else (h if h else None)

    def data_crc32(self):
        """Subpackets use the CRC of the header before them: CRC-16 after a hex header."""
        return self.use_crc32 and not self.o.get("hex_headers")

    def header(self, ftype, info, may_corrupt=True):
        if ftype in (ZRQINIT, ZFIN) or self.o.get("hex_headers"):
            self.line.send(hex_header(ftype, info), may_corrupt)
        else:
            self.line.send(bin_header(ftype, info, self.use_crc32), may_corrupt)

    def start(self):
        self.line.send(b"rz\r", False)
        for _ in range(10):
            self.header(ZRQINIT, bytes(4), False)
            h = self.expect((ZRINIT,))
            if h and h[0] == ZRINIT:
                self.rx_buffer = h[1][0] | h[1][1] << 8
                self.use_crc32 = bool(h[1][3] & CANFC32) and self.o.get("crc32", True)
                return
        raise TestFailure("no ZRINIT")

    def file_info(self, name, size):
        if self.o.get("minimal_info"):
            return name.encode() + b"\0" + str(size).encode() + b"\0"
        return name.encode() + b"\0" + f"{size} 15134525000 100644 0 1 {size}".encode() + b"\0"

    def send_file(self, name, data):
        info = self.file_info(name, len(data))
        for _ in range(10):
            self.header(ZFILE, bytes((0, 0, 0, 1)))
            self.line.send(subpacket(info, ZCRCW, self.data_crc32()))
            h = self.wait_for_file_reply()
            if h and h[0] == ZSKIP:
                return "skipped"
            if h and h[0] == ZRPOS:
                return self.send_data(data, position_of(h[1]))
        raise TestFailure("no ZRPOS after ZFILE")

    def wait_for_file_reply(self):
        """As lrzsz sz: a ZRINIT followed at once by another header is
        skipped; a ZRINIT on its own, silence or ZNAK sends ZFILE again."""
        h = self.expect((ZRPOS, ZSKIP, ZNAK))
        while h and h[0] == ZRINIT:
            h = self.expect((ZRPOS, ZSKIP, ZNAK), 0.5)
        return h

    def send_data(self, data, pos):
        rounds = 0
        while True:
            rounds += 1
            if rounds > 200:
                raise TestFailure("too many retries")
            pos = self.send_from(data, pos)
            if pos is None:
                return "sent"

    def send_from(self, data, pos):
        """Send data from pos to the end and ZEOF. Returns None once the
        receiver has acknowledged the file, or a position to resend from."""
        self.header(ZDATA, position_bytes(pos))
        if pos >= len(data):
            self.line.send(subpacket(b"", ZCRCE, self.data_crc32()))   # ZDATA always has data
            return self.end_of_file(len(data))
        since_ack = 0
        while True:
            chunk = data[pos:pos + 1024]
            last = pos + len(chunk) >= len(data)
            end = self.frame_end(last, since_ack + len(chunk))
            self.line.send(subpacket(chunk, end, self.data_crc32()))
            pos += len(chunk)
            since_ack += len(chunk)
            if end in (ZCRCW, ZCRCQ):
                resend = self.wait_for_ack(pos)
                if resend is not None:
                    return resend
                since_ack = 0
                if end == ZCRCW and not last:
                    self.header(ZDATA, position_bytes(pos))   # ZCRCW ended the frame
            elif self.line.inbox.qsize():
                resend = self.check_backchannel()
                if resend is not None:
                    return resend
            if last:
                break
        return self.end_of_file(len(data))

    def frame_end(self, last, unacked):
        if last:
            return ZCRCE
        if self.rx_buffer and unacked + 1024 > self.rx_buffer:
            return ZCRCW
        window = self.o.get("window", 0)
        if window and unacked >= window:
            return ZCRCQ
        return ZCRCG

    def wait_for_ack(self, pos):
        for _ in range(3):
            h = self.expect((ZACK, ZRPOS), 2.0)
            if h is None:
                continue
            if h[0] == ZRPOS:
                return position_of(h[1])
            if h[0] == ZACK:
                return None
        return pos                      # nothing heard: resend from here

    def check_backchannel(self):
        h = self.expect((ZRPOS,), 0.01)
        return position_of(h[1]) if h and h[0] == ZRPOS else None

    def end_of_file(self, size):
        for attempt in range(10):
            self.header(ZEOF, position_bytes(size))
            if self.o.get("duplicate_zeof") and attempt == 0:
                self.header(ZEOF, position_bytes(size))
            h = self.expect((ZRINIT, ZRPOS))
            if h and h[0] == ZRINIT:
                return None
            if h and h[0] == ZRPOS:
                return position_of(h[1])
        raise TestFailure("no ZRINIT after ZEOF")

    def finish(self):
        for _ in range(5):
            self.header(ZFIN, bytes(4), False)
            h = self.expect((ZFIN,))
            if h and h[0] == ZFIN:
                break
        if not self.o.get("no_over_and_out"):
            self.line.send(b"OO", False)

    def cancel(self):
        self.line.send(bytes((CAN,)) * 10 + b"\b" * 10, False)


# --- Scenarios --------------------------------------------------------------

def pattern(size, seed=1):
    rng = random.Random(seed)
    return bytes(rng.randrange(256) for _ in range(size))


def all_bytes(size):
    return bytes(i & 0xFF for i in range(size))


SCENARIOS = {
    # name: (file name, data, sender options)
    "small text":        ("hello.txt", b"Hello, Pico!\r\n" * 10, {}),
    "empty file":        ("empty.bin", b"", {}),
    "one byte":          ("one.bin", b"\x18", {}),
    "exactly 1 KB":      ("k1.bin", all_bytes(1024), {}),
    "1 KB + 1":          ("k1p.bin", all_bytes(1025), {}),
    "every byte value":  ("bytes.bin", all_bytes(64 * 1024), {}),
    "300 KB, CRC-16":    ("big16.bin", pattern(300 * 1024), {"crc32": False}),
    "300 KB, CRC-32":    ("big32.bin", pattern(300 * 1024, 2), {}),
    "window 1024 (sz -w 1024)": ("win.bin", pattern(100 * 1024, 3), {"window": 1024}),
    "corrupt 1 in 10":   ("noisy.bin", pattern(200 * 1024, 4), {"corrupt": 0.1}),
    "corrupt 1 in 3":    ("noisier.bin", pattern(60 * 1024, 5), {"corrupt": 0.33}),
    "duplicate ZEOF":    ("dup.bin", pattern(5000, 6), {"duplicate_zeof": True}),
    "minimal ZFILE info": ("minimal.bin", pattern(3000, 7), {"minimal_info": True}),
    "hex headers":       ("hexhdr.bin", pattern(20 * 1024, 10), {"hex_headers": True}),
    "long file name":    ("a_rather_long_file_name_for_a_pico_volume.bin", b"x" * 100, {}),
    "no OO after ZFIN":  ("noo.bin", b"y" * 100, {"no_over_and_out": True}),
}


def run_scenario(name, verbose):
    file_name, data, opts = SCENARIOS[name]
    workdir = tempfile.mkdtemp(prefix="zmodem_")
    rng = random.Random(zlib.crc32(name.encode()) + int(os.environ.get("ZMODEM_SEED", "0")))
    line = Line(workdir, rng, opts.get("corrupt", 0.0), verbose)
    sender = Sender(line, opts)
    start = time.time()
    try:
        sender.start()
        sender.send_file(file_name, data)
        sender.finish()
        status = line.finish(15)
        if status != 0:
            raise TestFailure(f"receiver exit status {status}")
        return check_file(workdir, file_name, data, line, sender, time.time() - start)
    finally:
        if line.proc.poll() is None:
            line.proc.kill()
        shutil.rmtree(workdir, ignore_errors=True)


def check_file(workdir, file_name, data, line, sender, seconds):
    stored_name = file_name if len(file_name) < 32 else None
    names = os.listdir(workdir)
    if stored_name is None:
        stored = [n for n in names if file_name.startswith(n)]
        stored_name = stored[0] if stored else None
    if stored_name is None or stored_name not in names:
        raise TestFailure(f"file not stored (have {names})")
    with open(os.path.join(workdir, stored_name), "rb") as f:
        got = f.read()
    if got != data:
        first = next((i for i in range(min(len(got), len(data))) if got[i] != data[i]),
                     min(len(got), len(data)))
        raise TestFailure(f"stored {len(got)} bytes, want {len(data)}, first difference at {first}")
    return f"{len(data)} bytes, {line.corruptions} corruptions, {seconds:.1f} s"


def run_cancel(verbose):
    workdir = tempfile.mkdtemp(prefix="zmodem_")
    line = Line(workdir, random.Random(9), 0.0, verbose)
    sender = Sender(line, {})
    try:
        sender.start()
        info = sender.file_info("cancel.bin", 100000)
        sender.header(ZFILE, bytes((0, 0, 0, 1)))
        line.send(subpacket(info, ZCRCW, sender.data_crc32()))
        sender.expect((ZRPOS,))
        sender.header(ZDATA, position_bytes(0))
        line.send(subpacket(pattern(1024), ZCRCG, sender.data_crc32()))
        sender.cancel()
        start = time.time()
        line.finish(15)
        return f"receiver stopped {time.time() - start:.1f} s after the cancel"
    finally:
        if line.proc.poll() is None:
            line.proc.kill()
        shutil.rmtree(workdir, ignore_errors=True)


def pump(source, sink):
    while True:
        b = source.read1(4096) if hasattr(source, "read1") else source.read(1)
        if not b:
            break
        try:
            sink.write(b)
            sink.flush()
        except (BrokenPipeError, ValueError):
            break


def run_pico_to_pico(verbose):
    """The library's own sender, wired to its receiver."""
    files = {"first.txt": b"Pico to Pico\n" * 50, "empty.bin": b"",
             "second.bin": pattern(70 * 1024, 8), "exact.bin": all_bytes(2048)}
    src, dst = tempfile.mkdtemp(prefix="zm_src_"), tempfile.mkdtemp(prefix="zm_dst_")
    for name, data in files.items():
        with open(os.path.join(src, name), "wb") as f:
            f.write(data)
    log = None if verbose else subprocess.DEVNULL
    env = dict(os.environ, ZMODEM_LOG="1") if verbose else None
    rx = subprocess.Popen([RX_BINARY], cwd=dst, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=log, env=env)
    tx = subprocess.Popen([TX_BINARY] + list(files), cwd=src, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=log, env=env)
    threads = [threading.Thread(target=pump, args=(tx.stdout, rx.stdin), daemon=True),
               threading.Thread(target=pump, args=(rx.stdout, tx.stdin), daemon=True)]
    for t in threads:
        t.start()
    try:
        tx.wait(timeout=60)
        rx.wait(timeout=15)
    except subprocess.TimeoutExpired:
        raise TestFailure("did not finish")
    finally:
        for p in (tx, rx):
            if p.poll() is None:
                p.kill()
            for pipe in (p.stdin, p.stdout):
                try:
                    pipe.close()
                except (BrokenPipeError, OSError):
                    pass
    if tx.returncode != 0 or rx.returncode != 0:
        raise TestFailure(f"exit status: sender {tx.returncode}, receiver {rx.returncode}")
    try:
        for name, data in files.items():
            path = os.path.join(dst, name)
            if not os.path.exists(path):
                raise TestFailure(f"{name} not received")
            with open(path, "rb") as f:
                if f.read() != data:
                    raise TestFailure(f"{name} differs")
        return f"{len(files)} files, receiver exit {rx.returncode}"
    finally:
        shutil.rmtree(src, ignore_errors=True)
        shutil.rmtree(dst, ignore_errors=True)


def main():
    args = sys.argv[1:]
    verbose = "-v" in args
    chosen = [a for a in args if a != "-v"] or list(SCENARIOS) + ["cancel", "pico to pico"]
    failures = 0
    for name in chosen:
        try:
            if name == "cancel":
                detail = run_cancel(verbose)
            elif name == "pico to pico":
                detail = run_pico_to_pico(verbose)
            else:
                detail = run_scenario(name, verbose)
            print(f"  ok    {name:28} {detail}")
        except TestFailure as e:
            failures += 1
            print(f"  FAIL  {name:28} {e}")
    print(f"{len(chosen) - failures} passed, {failures} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
