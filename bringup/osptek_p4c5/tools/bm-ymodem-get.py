#!/usr/bin/env python3
# bm-ymodem-get.py — host-side YMODEM receiver for a BMDS console.
# Pulls a file off the board over the SAME wire as the shell (serial console on
# silicon, --uart-tcp socket in the emulator). Port of the byte-verified client
# from guide5-espepu.py (2026-12-25: stats.txt landed byte-exact in emulation).
#
# On the bench:  python3 bm-ymodem-get.py --serial /dev/ttyUSB0 \
#                  --get "stats > /tmp/l5/stats.txt" "sz /tmp/l5/stats.txt" -o stats.txt
# In the emulator: add --tcp 127.0.0.1:5555 instead of --serial.
#
# BMDS sz protocol facts (ymodem.cpp), each one alone kills the transfer:
#  - send 'C' within ~1 s of the sz banner;
#  - after the header block 0 reply ACK then 'C';
#  - ACK every data block and the EOT, and send 'C' after EOT (it elicits the
#    batch-end empty-name block 0);
#  - batch end = empty-name block 0 -> ACK it and write the file there;
#  - console log spam interleaves with the stream: buffer-scan, never
#    fixed-size reads.
import argparse, re, socket, sys, time

def open_serial(dev, baud):
    import serial  # pyserial
    return serial.Serial(dev, baud, timeout=0.2)

class TcpConsole:
    def __init__(self, hostport):
        self.s = socket.create_connection(hostport, timeout=1)
    def write(self, b): self.s.sendall(b)
    def read(self, n=4096):
        try: return self.s.recv(n)
        except socket.timeout: return b""

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--serial")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--tcp", help="host:port of --uart-tcp console")
    ap.add_argument("--get", nargs="+", required=True, metavar="CMD",
                    help="commands to run; the LAST one must be the sz transfer")
    ap.add_argument("-o", "--out", help="local file (default: name from header)")
    a = ap.parse_args()
    if a.tcp:
        c = TcpConsole(tuple(x if not x.isdigit() else int(x) for x in a.tcp.split(":", 1)))
    elif a.serial:
        c = open_serial(a.serial, a.baud)
        try:
            import tty, termios
            fd = c.fileno()
            old = termios.tcgetattr(fd)
            tty.setraw(fd)
        except Exception:
            pass
    else:
        sys.exit("need --serial or --tcp")

    def rd():
        return c.read(4096) if not a.serial else (c.read(4096) or b"")

    # wake the console and wait for the prompt
    def wait_prompt(seconds):
        buf = b""
        end = time.time() + seconds
        while time.time() < end:
            buf += rd()
            if re.search(rb"bmds-\S+:\S*>", buf):
                return buf
        return buf
    c.write(b"\r\n")
    if not wait_prompt(10):
        sys.exit("no BMDS prompt within 10 s — wrong port or board not up?")

    for cmd in a.get[:-1]:
        c.write(cmd.encode() + b"\r\n")
        if not wait_prompt(30):
            print(f"warning: no prompt after {cmd!r}", file=sys.stderr)
    c.write(a.get[-1].encode() + b"\r\n")
    # banner drain (~3 s), then start the handshake immediately
    end = time.time() + 3
    while time.time() < end:
        rd()
    c.write(b"C")

    got, cur, buf = None, None, b""
    deadline = time.time() + 180
    while time.time() < deadline:
        d = rd()
        if d: buf += d
        progressed = True
        while progressed:
            progressed = False
            if buf:
                h = buf[0]
                if h in (0x01, 0x02):
                    ln = 128 if h == 0x01 else 1024
                    if len(buf) >= 3 + ln + 2:
                        blk, payload = buf[1], buf[3:3 + ln]
                        buf = buf[3 + ln + 2:]
                        progressed = True
                        if blk == 0:
                            f = payload.split(b"\0")
                            nm = f[0].decode("ascii", "replace")
                            sz = int(f[1].split()[0]) if len(f) > 1 and f[1].split() else 0
                            if not nm:  # batch end
                                c.write(b"\x06")
                                if cur:
                                    got = cur
                                break
                            cur = [nm, sz, b""]
                            print(f"receiving {nm} ({sz} bytes)...", flush=True)
                            c.write(b"\x06C")
                        elif cur:
                            cur[2] += payload
                            c.write(b"\x06")
                elif h == 0x04:
                    buf, progressed = buf[1:], True
                    c.write(b"\x06C")  # ACK then C elicits the batch-end block
                else:
                    buf, progressed = buf[1:], True  # log spam byte: resync
        if got:
            break
        if cur and len(buf) == 0:
            # stream idle; keep scanning until deadline
            pass
    if not got:
        sys.exit("transfer did not complete")
    dest = a.out or got[0]
    data = got[2][:got[1]]
    with open(dest, "wb") as fh:
        fh.write(data)
    print(f"saved {dest}: {len(data)} of {got[1]} bytes")
    if len(data) != got[1]:
        sys.exit("SHORT TRANSFER")

if __name__ == "__main__":
    main()
