#!/usr/bin/env python3
"""Serve web/index.html with a fake /api so the dashboard can be edited without
flashing the board.

    python3 tools/mock_server.py        # then open http://localhost:8000
"""
import json
import math
import random
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

INDEX = Path(__file__).resolve().parent.parent / "web" / "index.html"
PERIOD_MS = 500
START = time.time()
history = []
tare_mv = 0.0


def sample(t):
    fsr_phase = t % 8
    fsr_mv = 60 + 2400 * (math.sin(fsr_phase / 3 * math.pi) if fsr_phase < 3 else 0) + random.uniform(-15, 15)
    pct = max(0.0, min(100.0, (fsr_mv - tare_mv) / (3000 - tare_mv) * 100))
    c1 = 900 + 250 * math.sin(t / 30) + random.uniform(-12, 12)
    c2 = 1800 + 150 * math.sin(t / 17 + 2) + random.uniform(-12, 12)
    raw = max(0, min(4095, int(fsr_mv / 3300 * 4095)))
    us = lambda mv: 1e6 / (10000 * (3300 - mv) / mv)
    return {
        "t": round(t, 2),
        "temp": [round(25 + 2.5 * math.sin(t / 20) + random.uniform(-0.05, 0.05), 2),
                 round(28 + 1.7 * math.sin(t / 13 + 1) + random.uniform(-0.05, 0.05), 2)],
        "fsr": {"pct": round(pct, 1), "mv": round(fsr_mv), "raw": raw,
                "level": "none" if raw < 50 else "light" if raw < 1000 else "medium" if raw < 2500 else "hard"},
        "cond": [{"mv": round(c1), "us": round(us(c1), 1)}, {"mv": round(c2), "us": round(us(c2), 1)}],
    }


def tick():
    t = time.time() - START
    while not history or t - history[-1]["t"] >= PERIOD_MS / 1000:
        nt = (history[-1]["t"] + PERIOD_MS / 1000) if history else t
        history.append(sample(nt))
        del history[:-360]


class Handler(BaseHTTPRequestHandler):
    def send(self, code, body, ctype="application/json"):
        data = body.encode() if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        tick()
        if self.path == "/":
            self.send(200, INDEX.read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/api/info":
            self.send(200, json.dumps({"name": "Mock ESP32-C6", "simulated": "temperature, pressure, conductance",
                                       "periodMs": PERIOD_MS, "historyLen": 360}))
        elif self.path == "/api/latest":
            self.send(200, json.dumps(history[-1]))
        elif self.path == "/api/history":
            self.send(200, json.dumps(history))
        else:
            self.send(404, "Not found", "text/plain")

    def do_POST(self):
        global tare_mv
        if self.path == "/api/fsr/tare":
            tick()
            tare_mv = history[-1]["fsr"]["mv"]
            self.send(200, '{"ok":true}')
        else:
            self.send(404, "Not found", "text/plain")

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    print("Mock dashboard on http://localhost:8000")
    ThreadingHTTPServer(("127.0.0.1", 8000), Handler).serve_forever()
