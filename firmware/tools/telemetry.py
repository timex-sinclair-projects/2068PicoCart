#!/usr/bin/env python3
"""PicoCart telemetry: log what the cart sees while the 2068 starts up.

Runs on Linux (a Raspberry Pi is fine) or a Mac, using only Python 3's standard library.

  1. Put the PicoCart in the 2068, with the 2068 switched off.
  2. Plug the PicoCart into this computer with a USB data cable.
  3. Run:  python3 telemetry.py
  4. Switch the 2068 on. Leave it on for about 20 seconds, then switch it off.
     A summary of that power-up appears as soon as the 2068 is off.
  5. Repeat as you like (for example, once holding MENU as you switch on).
  6. Press Ctrl-C to stop. The log file it names holds everything; send that file.

The cart prints a status line once a second over USB serial. This script finds the cart,
timestamps every line into a log file, and after each 2068 power-up it summarises that power-up:
the 2068's +5 V at the cart, what the cart served, how many dock reads and writes the 2068 made
and when they stopped, and the last dock address it read. Firmware built with BUS_TRACE=1 also prints its first dock
cycles 3 s after each power-up; those go into the log and the summary, not onto the screen.

  python3 telemetry.py --replay picocart-....log   summarise an existing log again
  python3 telemetry.py --port /dev/ttyACM0          use this serial port
"""

import argparse
import datetime
import glob
import os
import re
import select
import sys
import time

DOCK_ON_V = 4.4                     # the firmware's thresholds (main.c)
DOCK_OFF_V = 4.0
HEALTHY_WRITES = 16385              # dock writes in a normal 2068 power-up, measured on rev 0.1

STATUS = re.compile(
    r"romemu (?P<ver>\S+) (?P<serving>\w+) \[(?P<name>.*)\] chunks (?P<chunks>[0-9a-fA-F]+) "
    r"RAM (?P<ram>[0-9a-fA-F]+)\s+DOCK (?P<dock>-?[\d.]+) V VBUS (?P<vbus>-?[\d.]+) V\s+"
    r"bus (?P<bus>\w+)\s+reads (?P<reads>\d+) \(\+\d+\)\s+writes (?P<writes>\d+)\s+"
    r"last (?P<last>[0-9a-fA-F]+)")
TRACE = re.compile(r"trace\s+(\d+) \+\s*(\d+) us ([RW]) ([0-9a-fA-F]{4}) ([0-9a-fA-F]{2})(.*)$")
LOG_LINE = re.compile(r"^(\d\d:\d\d:\d\d\.\d\d\d)  (.*)$")


def clock(t):
    return datetime.datetime.fromtimestamp(t).strftime("%H:%M:%S.%f")[:-3]


class Session:
    """One 2068 power-up, from +5 V rising to +5 V falling."""

    def __init__(self, n, t):
        self.n, self.start, self.end = n, t, None
        self.serving = self.name = self.chunks = self.ram = None
        self.dock_min = self.dock_max = None
        self.bus = set()
        self.reads = self.writes = 0
        self.peak_rate = 0
        self.last_read_t = None          # time of the last second with new dock reads
        self.reading_at_end = False
        self.addrs = []                  # distinct last-read addresses, in order seen
        self.messages = []
        self.trace_header = None         # from a diagnostic build (BUS_TRACE=1)
        self.trace = []                  # (us, R/W, address, data, flags)
        self.prev_reads = 0
        self.samples = 0

    def status(self, t, s):
        dock = float(s["dock"])
        if dock < DOCK_OFF_V:
            return                       # the sample that shows the 2068 off
        self.dock_min = dock if self.dock_min is None else min(self.dock_min, dock)
        self.dock_max = dock if self.dock_max is None else max(self.dock_max, dock)
        self.samples += 1
        self.serving, self.name = s["serving"], s["name"]
        self.chunks, self.ram = s["chunks"], s["ram"]
        self.bus.add(s["bus"])
        reads = int(s["reads"])
        delta = reads - self.prev_reads if reads >= self.prev_reads else reads
        self.prev_reads = reads
        self.reads, self.writes = reads, int(s["writes"])
        self.peak_rate = max(self.peak_rate, delta)
        self.reading_at_end = delta > 0
        if delta > 0:
            self.last_read_t = t
        last = s["last"].upper().zfill(4)
        if not self.addrs or self.addrs[-1] != last:
            self.addrs.append(last)

    def summary(self):
        out = []
        lasted = " (lasted %d s)" % round(self.end - self.start) if self.end else " (still on)"
        out.append("Power-up %d at %s%s" % (self.n, clock(self.start), lasted))
        if self.dock_min is not None:
            out.append("  2068 +5 V at the cart: %.2f to %.2f V (the cart needs over %.1f V)"
                       % (self.dock_min, self.dock_max, DOCK_ON_V))
        for m in self.messages:
            out.append("  cart said: " + m)
        if not self.samples:
            out.append("  No status lines while the 2068 was on.")
            return "\n".join(out)
        what = {"cart": "cart [%s]" % self.name, "menu": "the cart menu",
                "none": "nothing (off the bus)"}.get(self.serving, self.serving)
        out.append("  Serving: %s, chunks %s, RAM %s" % (what, self.chunks, self.ram))
        out.append("  Bus: " + "/".join(sorted(self.bus)))
        if self.reads == 0:
            out.append("  Dock reads: none. The 2068 never read the cart.")
        else:
            when = ("still reading at the end" if self.reading_at_end else
                    "reads stopped %.0f s after power-up" % (self.last_read_t - self.start))
            out.append("  Dock reads: %s in all, up to %s a second; %s"
                       % ("{:,}".format(self.reads), "{:,}".format(self.peak_rate), when))
        out.append("  Dock writes: %s (a normal power-up makes %s)"
                   % ("{:,}".format(self.writes), "{:,}".format(HEALTHY_WRITES)))
        shown = self.addrs[-8:]
        more = "... " if len(self.addrs) > 8 else ""
        out.append("  Last dock address each second: %s%s" % (more, " ".join("$" + a for a in shown)))
        out.extend(self.trace_summary())
        return "\n".join(out)

    def trace_summary(self):
        if self.trace_header is None:
            return []
        out = ["  " + self.trace_header]
        if not self.trace:
            return out
        held = sum(1 for e in self.trace if "held" in e[4])
        out.append("  Recorded: %d reads, %d writes; %d with the bus held off, %d with it on"
                   % (sum(1 for e in self.trace if e[1] == "R"), sum(1 for e in self.trace if e[1] == "W"),
                      held, len(self.trace) - held))
        out.append("  First cycles (time after the cart started serving):")
        for us, kind, addr, data, flags in self.trace[:16]:
            out.append("    +%8.3f ms  %s $%s  %s %s" % (us / 1000.0, kind, addr, data, flags.strip()))
        if len(self.trace) > 16:
            us, kind, addr, data, flags = self.trace[-1]
            out.append("    ... last recorded at +%.3f ms: %s $%s" % (us / 1000.0, kind, addr))
        return out


class Tracker:
    def __init__(self):
        self.sessions = []
        self.current = None

    def _open(self, t):
        self.current = Session(len(self.sessions) + 1, t)
        self.sessions.append(self.current)

    def feed(self, t, line):
        """Take one line from the cart. Returns what to show on screen."""
        if line.startswith("trace"):
            return self.trace_line(t, line)
        m = STATUS.search(line)
        if not m:
            if line.startswith("2068 on:") and self.current is None:
                self._open(t)
            if self.current is not None:
                self.current.messages.append(line)
            return [clock(t) + "  >> " + line]
        s = m.groupdict()
        dock = float(s["dock"])
        out = []
        if self.current is None and dock > DOCK_ON_V:
            self._open(t)
        if self.current is not None:
            self.current.status(t, s)
        on = dock >= DOCK_OFF_V
        out.append("%s  2068 %-3s %5.2f V  %-4s bus %-3s  reads %9s  writes %6s  last $%s"
                   % (clock(t), "on" if on else "off", dock, s["serving"], s["bus"],
                      s["reads"], s["writes"], s["last"].upper().zfill(4)))
        if self.current is not None and dock < DOCK_OFF_V:
            self.current.end = t
            out.append("")
            out.append(self.current.summary())
            out.append("")
            self.current = None
        return out


    def trace_line(self, t, line):
        """A diagnostic build prints its trace 3 s after power-up: it belongs to that power-up."""
        s = self.current or (self.sessions[-1] if self.sessions else None)
        m = TRACE.match(line)
        if s is not None and m:
            s.trace.append((int(m.group(2)), m.group(3), m.group(4).upper(), m.group(5).upper(), m.group(6)))
            return []                    # in the log and the summary, not on screen
        if s is not None and line.startswith("trace:"):
            s.trace_header = line
            s.trace = []
        return [clock(t) + "  >> " + line]


def find_port():
    ports = sorted(glob.glob("/dev/serial/by-id/*PicoCart*"))
    if ports:
        return ports[0]
    for dev in sorted(glob.glob("/dev/ttyACM*")):
        try:
            with open("/sys/class/tty/%s/device/../product" % os.path.basename(dev)) as f:
                if "PicoCart" in f.read():
                    return dev
        except OSError:
            pass
    macs = sorted(glob.glob("/dev/cu.usbmodem*"))
    return macs[0] if len(macs) == 1 else None


def open_port(path):
    import termios
    import tty
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    tty.setraw(fd)
    attrs = termios.tcgetattr(fd)
    attrs[2] |= termios.CLOCAL | termios.CREAD
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def drive_listing():
    """The carts on the PICOCART drive, if this computer has it mounted."""
    out = []
    for mount in sorted(glob.glob("/media/*/PICOCART") + glob.glob("/media/PICOCART")
                        + glob.glob("/Volumes/PICOCART")):
        out.append("PICOCART drive at %s:" % mount)
        try:
            names = sorted(n for n in os.listdir(mount) if not n.startswith("."))
        except OSError as e:
            out.append("  (can't read it: %s)" % e)
            continue
        for n in names:
            p = os.path.join(mount, n)
            if os.path.isfile(p):
                out.append("  %8d  %s" % (os.path.getsize(p), n))
    return out


def run_live(port_arg, log_path):
    tracker = Tracker()
    log = open(log_path, "a", buffering=1)

    def note(text):
        for line in text.split("\n"):
            print(line)
            log.write("# " + line + "\n")

    note("PicoCart telemetry, %s. Logging to %s"
         % (datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), log_path))
    for line in drive_listing():
        note(line)
    fd, waited = None, False
    buf = b""
    try:
        while True:
            if fd is None:
                port = port_arg or find_port()
                if port is None or not os.path.exists(port):
                    if not waited:
                        note("Waiting for the PicoCart: plug it into this computer with a USB data cable.")
                        waited = True
                    time.sleep(1)
                    continue
                try:
                    fd = open_port(port)
                except OSError as e:
                    note("Can't open %s: %s" % (port, e))
                    if e.errno == 13:
                        note("Permission denied: run  sudo usermod -aG dialout $USER  then log out and in,"
                             " or run this script with sudo.")
                        return tracker
                    time.sleep(2)
                    continue
                note("Connected to %s. Switch the 2068 on now; switch it off after about 20 s." % port)
                waited, buf = False, b""
            try:
                ready, _, _ = select.select([fd], [], [], 0.5)
                chunk = os.read(fd, 4096) if ready else b""
                if ready and not chunk:
                    raise OSError("the cart went away")
            except OSError as e:
                note("Lost the cart (%s). Waiting for it to come back..." % e)
                os.close(fd)
                fd = None
                continue
            buf += chunk
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.decode("ascii", "replace").strip()
                if not line:
                    continue
                t = time.time()
                log.write("%s  %s\n" % (clock(t), line))
                for out in tracker.feed(t, line):
                    print(out)
    except KeyboardInterrupt:
        pass
    finally:
        if tracker.current is not None:
            log.write("# " + tracker.current.summary().replace("\n", "\n# ") + "\n")
        log.close()
    return tracker


def run_replay(path):
    tracker = Tracker()
    base = None
    with open(path, errors="replace") as f:
        for raw in f:
            m = LOG_LINE.match(raw.rstrip("\n"))
            if not m:
                continue
            h, mi, s = m.group(1).split(":")
            secs = int(h) * 3600 + int(mi) * 60 + float(s)
            if base is None:
                base = time.mktime(datetime.date.today().timetuple())
            for out in tracker.feed(base + secs, m.group(2)):
                pass
    return tracker


def main():
    ap = argparse.ArgumentParser(description="Log and summarise PicoCart telemetry over USB serial.")
    ap.add_argument("--port", help="serial port (found automatically if left out)")
    ap.add_argument("--log", help="log file (default: picocart-DATE-TIME.log in your home folder)")
    ap.add_argument("--replay", metavar="LOG", help="summarise an existing log instead of reading the cart")
    args = ap.parse_args()

    if args.replay:
        tracker = run_replay(args.replay)
    else:
        log = args.log or os.path.join(os.path.expanduser("~"), datetime.datetime.now().strftime(
            "picocart-%Y%m%d-%H%M%S.log"))
        tracker = run_live(args.port, log)

    print()
    if not tracker.sessions:
        print("No 2068 power-ups seen.")
    else:
        print("=== Summary: %d power-up(s) ===" % len(tracker.sessions))
        for s in tracker.sessions:
            print(s.summary())
    if not args.replay:
        print("\nThe full log is in %s" % log)


if __name__ == "__main__":
    sys.exit(main())
