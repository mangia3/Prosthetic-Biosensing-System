"""Bridge the ESP32-C6 native USB CDC port to the local dashboard."""
import argparse
from collections import deque
import json
from pathlib import Path
import sys
import threading
import time

import serial
from serial.tools import list_ports

from dashboard_server import serve


class Bridge:
    def __init__(self, port, archive=None):
        self.port = port
        self.archive = archive
        self.archive_error = None
        self.archived_packets = 0
        self.link = None
        self.lock = threading.Lock()
        self.samples = deque(maxlen=360)
        self.fast = deque(maxlen=1200)
        self.request_id = 0
        self.waiting = {}
        self.simulated = ""
        self.last_seen = 0
        self.generation = 0
        threading.Thread(target=self.read_serial, daemon=True).start()

    def read_serial(self):
        while True:
            try:
                with serial.Serial(self.port, 115200, timeout=0.25, write_timeout=0.5) as link:
                    with self.lock:
                        self.generation += 1
                        self.link = link
                        self.samples.clear()
                        self.fast.clear()
                    link.write(b"\n@stream\n")
                    requested = heartbeat = time.monotonic()
                    buffer = bytearray()
                    while True:
                        buffer.extend(link.read(link.in_waiting or 1))
                        while b"\n" in buffer:
                            line, _, buffer = buffer.partition(b"\n")
                            if line.startswith(b"{"):
                                try:
                                    packet = json.loads(line)
                                except (ValueError, UnicodeError):
                                    continue
                                self.receive(packet)
                        if len(buffer) > 8192:
                            buffer.clear()
                        now = time.monotonic()
                        if now - max(requested, self.last_seen) > 2:
                            link.write(b"\n@stream\n")
                            requested = heartbeat = now
                        elif now - heartbeat > 1:
                            link.write(b"@keepalive\n")
                            heartbeat = now
            except (serial.SerialException, OSError):
                with self.lock:
                    self.link = None
                time.sleep(1)

    def receive(self, packet):
        with self.lock:
            if "sample" in packet:
                sample = packet["sample"]
                sample["connection"] = self.generation
                if self.samples and sample["boot"] != self.samples[-1]["boot"]:
                    self.fast.clear()
                    self.samples.clear()
                if not self.samples or sample["t"] > self.samples[-1]["t"]:
                    cursor = self.fast[-1][0] if self.fast else 0
                    fast = [row for row in packet.get("fast",[]) if row[0]>cursor]
                    self.fast.extend(fast)
                    if self.archive and self.archive_error is None:
                        try:
                            entry = {"schema":1,"transport":"usb","simulated":packet.get("simulated",""),
                                     "sample":sample,"fast":fast}
                            self.archive.write(json.dumps(entry,allow_nan=False,separators=(",",":"))+"\n")
                            self.archive.flush()
                            self.archived_packets += 1
                        except (OSError,ValueError) as exc:
                            self.archive_error = str(exc)
                            print(f"USB archive stopped: {exc}",file=sys.stderr,flush=True)
                    self.samples.append(sample)
                    self.simulated = packet.get("simulated", "")
                    self.last_seen = time.monotonic()
            if packet.get("reply") in self.waiting:
                self.waiting[packet["reply"]].append((packet["code"], packet["data"]))

    def online(self):
        return self.link and self.samples and time.monotonic() - self.last_seen < 2.5

    def get(self, path, after):
        with self.lock:
            if path == "/api/info":
                return 200, {"name": "ESP32-C6", "transport": "usb", "simulated": self.simulated,
                             "periodMs": 500, "historyLen": self.samples.maxlen,
                             "archiveEnabled":self.archive is not None,"archiveError":self.archive_error,
                             "archivedPackets":self.archived_packets}
            if not self.online():
                return 503, {"error": f"Waiting for telemetry from {self.port}."}
            latest = self.samples[-1]
            if path == "/api/latest":
                return 200, latest
            if path == "/api/history":
                return 200, [p for p in self.samples if p["t"] > after]
            if path == "/api/fast":
                return 200, [p for p in self.fast if p[0] > after]
            if path == "/api/excitation":
                return 200, {key: latest[key] for key in ("enabled", "hz", "autoProbe")}
            return 404, {"error": "Unknown endpoint."}

    def control(self, verb):
        with self.lock:
            if not self.online():
                return 503, {"error": "USB telemetry unavailable."}
            self.request_id = self.request_id % 0xffffffff + 1
            request = self.request_id
            reply = self.waiting[request] = deque()
            try:
                self.link.write(f"@api {request} {verb}\n".encode())
            except (serial.SerialException, OSError):
                del self.waiting[request]
                return 503, {"error": "USB connection lost."}
        try:
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                with self.lock:
                    if reply:
                        return reply.popleft()
                    if not self.link:
                        break
                time.sleep(0.02)
            return 504, {"error": "No firmware acknowledgment. Check the displayed device state."}
        finally:
            with self.lock:
                self.waiting.pop(request, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB COM port or /dev device")
    parser.add_argument("--http-port", type=int, default=8000)
    parser.add_argument("--archive",type=Path,help="Write received USB samples and fast rows to a new JSONL file")
    parser.add_argument("--list", action="store_true", help="List serial devices and exit")
    args = parser.parse_args()
    if args.list:
        for entry in list_ports.comports():
            print(f"{entry.device}  {entry.description}")
    elif args.port:
        if args.archive:
            with args.archive.open("x",encoding="utf-8",newline="\n") as archive:
                serve(Bridge(args.port,archive),args.http_port)
        else:
            serve(Bridge(args.port),args.http_port)
    else:
        parser.error("specify --port or use --list to find the ESP32")


if __name__ == "__main__":
    main()
