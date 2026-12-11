"""Seeded, illustrative dashboard fixtures served from loopback."""
import argparse
from collections import deque
import math
import random
import threading

from dashboard_server import serve
from playback import PlaybackClock, playback_arguments

SCENARIOS = ("trial", "wet", "heat", "common", "faults", "stress")
EVENTS = {150: "baseline", 500: "recovery start", 640: "recovery end"}


class Simulation:
    def __init__(self, profile="trial", seed=4781, speed=1, paused=False):
        self.profile = profile
        self.seed = seed
        self.random = random.Random(seed)
        self.clock = PlaybackClock(speed, paused)
        self.enabled = True
        self.exc_rev = self.tare_rev = self.boot = 1
        self.zero = 0
        self.seq = 0
        self.history = deque(maxlen=360)
        self.fast = deque(maxlen=1200)
        self.probes = self.empty_probes()
        self.lock = threading.Lock()
        self.tick(0.5)

    @staticmethod
    def empty_probes():
        return [{"mv": None, "us": None, "t": 0, "sat": False} for _ in range(2)]

    def signals(self, t):
        ramp = min(1, max(0, (t-158)/320))
        wet = min(25, 28.8*ramp)
        heat = min(3.1, 3.52*ramp)
        common = max(0, 1-abs(t-155)/4)*5
        if t >= 500:
            wet = 25*math.exp(-(t-500)/60)
            heat = 3.1*math.exp(-(t-500)/80)
        if self.profile == "common":
            common += wet*0.75
        if self.profile in ("common", "heat"):
            wet = 0
        if self.profile in ("common", "wet"):
            heat = 0
        active = 165 < t < 185 or 400 < t < 455
        load = 1400*max(0,math.sin(2*math.pi*t))**2 if active else 0
        if 435 < t < 515:
            load += 720
        if self.profile == "faults":
            if 660 < t < 700:
                wet -= 23
            if 720 < t < 741:
                wet += 16
            if 750 < t < 751:
                wet += 22
        if self.profile == "stress":
            wet = 0.055*max(0,min(t,325)-158)
            if 325 <= t < 510:
                wet += 17
            if 383 <= t < 384:
                wet += 22
            heat = min(1.7,0.014*max(0,t-158))
            if t >= 500:
                heat = 1.7*math.exp(-(t-500)/54)
        return wet, heat, common, 90+load+3*math.sin(t*3)

    def fsr(self, mv):
        return {"pct": max(0,(mv-self.zero)/(3100-self.zero)*100),
                "mv": mv, "raw": round(mv/3300*4095), "level": "medium" if mv>800 else "light"}

    def tick(self, until=None):
        end = int(min(900,self.clock.now() if until is None else until)*50)
        while self.seq < end:
            self.seq += 1
            t = self.seq/50
            wet, heat, common, mv = self.signals(t)
            force = self.fsr(mv)
            if self.profile == "faults" and t == 800:
                self.boot += 1
                self.tare_rev += 1
                self.probes = self.empty_probes()
            if not (self.profile == "faults" and 770 < t < 774):
                self.fast.append([self.seq,t,force["pct"],mv,force["raw"]])
            clipped = self.profile == "faults" and 760 < t < 765
            dropout = self.profile == "faults" and 770 < t < 774
            clipped |= self.profile == "stress" and 450 <= t < 458
            dropout |= self.profile == "stress" and 565 <= t < 572
            if self.enabled and self.seq%44 == 0 and not dropout:
                channel = (self.seq//44)%2
                electrode_noise = 0.9 if self.profile == "stress" and 250 <= t < 450 else 0.16
                self.probes[channel] = {"mv": None if clipped else 10+channel*4+common+
                                        (wet if channel==0 else 0)+self.random.uniform(-electrode_noise,electrode_noise),
                                        "us": None,"t": t,"sat": clipped}
            if self.seq%25 == 0 and not dropout:
                noise = self.random.uniform(-0.008,0.008)
                self.history.append({"t":t,"boot":self.boot,"excRev":self.exc_rev,"tareRev":self.tare_rev,
                                     "enabled":self.enabled,"autoProbe":True,"hz":2000,
                                     "tempT":[t,t],"temp":[29+heat+common/10+noise,28+common/10],
                                     "fsr":{**force,"t":t,"sat":False},"cond":self.probes.copy(),
                                     "annotation":EVENTS.get(t)})

    def get(self, path, after):
        with self.lock:
            self.tick()
            if path == "/api/info":
                return 200, {"name":"Bench simulator","transport":"mock","simulated":"all sensors",
                             "periodMs":500,"historyLen":360,"seed":self.seed,"scenario":self.profile}
            if path == "/api/playback":
                return 200, {"paused":self.clock.paused,"position":self.seq/50,"ended":self.seq>=45000}
            if path == "/api/excitation":
                return 200, {"enabled":self.enabled,"autoProbe":True,"hz":2000}
            if path == "/api/history":
                return 200, [p for p in self.history if p["t"]>after]
            if path == "/api/fast":
                return 200, [p for p in self.fast if p[0]>after]
            if path == "/api/latest":
                return 200, self.history[-1]
            return 404, {"error":"Unknown endpoint"}

    def playback(self, action):
        with self.lock:
            self.tick()
            return self.clock.control(action)

    def control(self, verb):
        with self.lock:
            self.tick()
            if verb == "tare":
                mv = self.signals(self.seq/50)[-1]
                if 3100-mv < 500:
                    return 409, {"error":"Release the simulated sensor before taring"}
                self.zero = mv
                self.tare_rev += 1
                return 200, {"ok":True}
            self.enabled = verb == "on"
            self.exc_rev += 1
            self.probes = self.empty_probes()
            return 200, {"enabled":self.enabled,"autoProbe":True,"hz":2000}


if __name__ == "__main__":
    parser = playback_arguments(argparse.ArgumentParser(description=__doc__))
    parser.add_argument("--scenario","--profile",choices=SCENARIOS,default="trial")
    parser.add_argument("--seed",type=int,default=4781)
    args = parser.parse_args()
    serve(Simulation(args.scenario,args.seed,args.speed,args.paused),args.port)
