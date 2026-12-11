"""Run chronological backtests against the same JavaScript used by the dashboard."""
import argparse
import json
from pathlib import Path
import subprocess

from mock_server import Simulation
from replay_server import Replay

ROOT = Path(__file__).resolve().parents[1]


def synthetic(seed,profile="trial"):
    fixture = Simulation(profile=profile,seed=seed,paused=True)
    rows = []
    fast = []
    for end in range(20,661,20):
        fixture.tick(end)
        rows.extend(row for row in fixture.history if end-20<row["t"]<=end)
        fast.extend(row for row in fixture.fast if end-20<row[1]<=end)
    return {"name":f"synthetic {profile} seed {seed}","rows":rows,"fast":fast,"assessCycles":profile=="trial"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",type=Path,default=ROOT/"docs/results/validation.json")
    parser.add_argument("--recorded",action="store_true",help="Include the private archived recording")
    parser.add_argument("--audit",type=Path,help="Write the private recorded signal and gate timeline")
    args = parser.parse_args()
    if args.audit and not args.recorded:
        parser.error("--audit requires --recorded")
    sources = [synthetic(4782),synthetic(4783),synthetic(4784,"stress")]
    if args.recorded:
        replay = Replay()
        sources.append({"name":"recorded USB v2.0 exploratory","rows":replay.samples,
                        "events":replay.events,"recorded":True})
    run = subprocess.run(["node",str(ROOT/"tools/validate_session.cjs")],cwd=ROOT,
                         input=json.dumps(sources),text=True,encoding="utf-8",capture_output=True,check=True)
    result = json.loads(run.stdout)
    for session in result["sessions"]:
        audit = session.pop("audit",None)
        if audit is not None and args.audit:
            args.audit.parent.mkdir(exist_ok=True,parents=True)
            args.audit.write_text(json.dumps(audit),encoding="utf-8")
    args.out.parent.mkdir(exist_ok=True,parents=True)
    args.out.write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
    print(f"Wrote {args.out}")


if __name__ == "__main__":
    main()
