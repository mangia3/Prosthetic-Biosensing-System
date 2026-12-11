"""Read-only local replay of the supplied v2.0 USB export."""
import argparse
from bisect import bisect_right
import csv
import json
from pathlib import Path
import threading

from dashboard_server import serve
from playback import PlaybackClock, playback_arguments

ARCHIVE = Path(__file__).resolve().parents[1]/"data"/"bench"/"session-v2.0.csv"


def value(row, key, convert=float):
    return convert(row[key]) if row.get(key) else None


def snapshot(row):
    sat = value(row,"probe_saturation",json.loads) or [False,False]
    return {
        "t":value(row,"device_time_s"), "boot":value(row,"boot",int),
        "connection":value(row,"connection_generation",int),
        "excRev":value(row,"exc_revision",int), "tareRev":value(row,"tare_revision",int),
        "enabled":row["exc_enabled"]=="true", "autoProbe":True,
        "hz":value(row,"exc_hz",int), "recordedGap":row["gap"]=="true",
        "temp":[value(row,site+"_c") for site in ("covered","reference")],
        "tempT":[value(row,site+"_temp_s") for site in ("covered","reference")],
        "cond":[{"mv":value(row,site+"_mv"),"t":value(row,site+"_s"),"sat":sat[i]}
                for i,site in enumerate(("covered","reference"))],
        "fsr":{"pct":value(row,"fsr_pct"),"mv":value(row,"fsr_mv"),"raw":value(row,"fsr_raw",int),
               "t":value(row,"fsr_s"),"sat":row["fsr_saturation"]=="true"},
        "historical":{"analytics":row["threshold_version"],"baseline":value(row,"baseline_id",int),
                      "M":value(row,"moisture_delta_mv"),"H":value(row,"heat_delta_c"),
                      "L":value(row,"loading_delta_pp"),"D":value(row,"exposure_index_s"),
                      "reason":row["reason"]}
    }


class Replay:
    def __init__(self, path=ARCHIVE, speed=1, paused=False):
        with path.open(encoding="utf-8-sig",newline="") as source:
            rows = list(csv.DictReader(source))
        self.samples = [snapshot(r) for r in rows if r["kind"]=="sample"]
        self.times = [p["t"] for p in self.samples]
        if not self.times or any(a>=b for a,b in zip(self.times,self.times[1:])):
            raise ValueError("Replay requires one strictly increasing device timeline")
        self.events = sorted([
            {"kind":r["kind"],"t":value(r,"device_time_s"),"baseline":value(r,"baseline",json.loads),
             "thresholds":value(r,"thresholds",json.loads),"recovery":value(r,"recovery",json.loads),
             "peak":value(r,"cycle_peak_pct"),"wet":r["cycle_wet"],"reason":r["reason"]}
            for r in rows if r["kind"] not in ("sample","fast diagnostic","session totals")
        ],key=lambda row:row["t"])
        self.fast = [[value(r,"fast_seq",int),value(r,"device_time_s"),value(r,"fsr_pct"),
                      value(r,"fsr_mv"),value(r,"fsr_raw",int)] for r in rows if r["kind"]=="fast diagnostic"]
        self.lock = threading.Lock()
        self.clock = PlaybackClock(speed,paused,self.times[0])

    def get(self,path,after):
        with self.lock:
            now = self.clock.now()
            end = bisect_right(self.times,now)
            if path == "/api/info":
                return 200, {"name":"Historical USB export v2.0","transport":"replay",
                             "recorded":True,"periodMs":500,"sourceVersion":"2.0",
                             "simulationFlag":"unknown (blank in archive)"}
            if path == "/api/playback":
                return 200, {"paused":self.clock.paused,"position":min(now,self.times[-1]),
                             "ended":end==len(self.times)}
            if path == "/api/latest":
                return 200, self.samples[end-1]
            if path == "/api/history":
                return 200, self.samples[bisect_right(self.times,after):end]
            if path == "/api/fast":
                return 200, [r for r in self.fast if r[1]<=now and r[0]>after]
            if path == "/api/events":
                return 200, [r for r in self.events if after<r["t"]<=now]
            if path == "/api/excitation":
                latest = self.samples[end-1]
                return 200, {k:latest[k] for k in ("enabled","autoProbe","hz")}
            return 404, {"error":"Unknown endpoint"}

    def playback(self,action):
        with self.lock:
            return self.clock.control(action)

    def control(self,_verb):
        return 409, {"error":"Recorded replay is read-only"}


if __name__ == "__main__":
    parser = playback_arguments(argparse.ArgumentParser(description=__doc__))
    parser.add_argument("--csv",type=Path,default=ARCHIVE)
    args = parser.parse_args()
    serve(Replay(args.csv,args.speed,args.paused),args.port)
