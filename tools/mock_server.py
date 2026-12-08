"""Deterministic dashboard fixtures. All data served here is simulated."""
import argparse
from collections import deque
import math
import threading
import time

from dashboard_server import serve


class Simulation:
    def __init__(self, profile):
        self.profile = profile
        self.start = time.monotonic()
        self.enabled = False
        self.exc_rev = self.tare_rev = 0
        self.zero = 0
        self.seq = 0
        self.history = deque(maxlen=360)
        self.fast = deque(maxlen=1200)
        self.probes = [{"mv": None, "us": None, "t": 0, "sat": False} for _ in range(2)]
        self.lock = threading.Lock()
        self.enabled_at = 0

    def signals(self, t):
        phase = max(0, t - self.enabled_at)
        ramp = min(max(0, phase - 26), max(0, 230 - phase), 95)
        active = 70 < phase < 145
        wet = ramp * 0.27 if self.profile != "heat" else 0
        heat = ramp * 0.025 if self.profile != "wet" else 0
        common = ramp * 0.6 if self.profile == "common" else 0
        if self.profile == "common":
            wet = heat = 0
        load = (780 + 780 * max(0, math.sin(t * 2 * math.pi * 1.1))) if active else 0
        return wet, heat, common, 90 + load + 3 * math.sin(t * 3)

    def fsr(self, mv):
        return {"pct": max(0, (mv - self.zero) / (3100 - self.zero) * 100),
                "mv": mv, "raw": round(mv / 3300 * 4095), "level": "medium" if mv > 800 else "light"}

    def tick(self):
        end = int((time.monotonic() - self.start) * 50)
        self.seq = max(self.seq, end - 1200)
        while self.seq < end:
            self.seq += 1
            t = self.seq / 50
            wet, heat, common, mv = self.signals(t)
            force = self.fsr(mv)
            self.fast.append([self.seq, t, force["pct"], mv, force["raw"]])
            phase = t - self.enabled_at
            fault = self.profile == "faults" and 45 < phase < 75
            if self.enabled and self.seq % 44 == 0 and not (fault and phase > 55):
                channel = (self.seq // 44) % 2
                self.probes[channel] = {"mv": None if fault else 36 + channel * 4 + common +
                                        (wet if channel == 0 else 0) + 0.2 * math.sin(t),
                                        "us": None, "t": t, "sat": fault}
            if self.seq % 25 == 0:
                self.history.append({"t": t, "boot": 1, "excRev": self.exc_rev, "tareRev": self.tare_rev,
                                     "enabled": self.enabled, "autoProbe": True, "hz": 5000,
                                     "tempT": [t, t], "temp": [None if fault else 29 + heat + common / 10,
                                                               28 + common / 10],
                                     "fsr": {**force, "t": t, "sat": False}, "cond": self.probes.copy()})

    def get(self, path, after):
        with self.lock:
            self.tick()
            if path == "/api/info":
                return 200, {"name": "Bench simulator", "transport": "mock", "simulated": "all sensors",
                             "periodMs": 500, "historyLen": 360}
            if path == "/api/excitation":
                return 200, {"enabled": self.enabled, "autoProbe": True, "hz": 5000}
            if path == "/api/history":
                return 200, [p for p in self.history if p["t"] > after]
            if path == "/api/fast":
                return 200, [p for p in self.fast if p[0] > after]
            if path == "/api/latest":
                return (200, self.history[-1]) if self.history else (503, {"error": "Starting fixture"})
            return 404, {"error": "Unknown endpoint."}

    def control(self, verb):
        with self.lock:
            self.tick()
            if verb == "tare":
                mv = self.signals(self.seq / 50)[-1]
                if 3100 - mv < 500:
                    return 409, {"error": "Release the sensor before taring."}
                self.zero = mv
                self.tare_rev += 1
                return 200, {"ok": True}
            self.enabled = verb == "on"
            self.enabled_at = self.seq / 50
            self.exc_rev += 1
            self.probes = [{"mv": None, "us": None, "t": 0, "sat": False} for _ in range(2)]
            return 200, {"enabled": self.enabled, "autoProbe": True, "hz": 5000}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--profile", choices=["trial", "wet", "heat", "common", "faults"], default="trial")
    args = parser.parse_args()
    serve(Simulation(args.profile), args.port)
