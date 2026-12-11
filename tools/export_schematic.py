"""Regenerate nominal KiCad outputs without saving the original schematic."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SCHEMATIC = Path("hardware/schematic/ece6781-final-project.kicad_sch")
RECONCILED = Path("hardware/schematic/reconciled-r1/prosthetic-reconciled-r1.kicad_sch")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", default="kicad-cli")
    parser.add_argument("--revision",choices=("original","r1"),default="original")
    parser.add_argument("--out",type=Path)
    args = parser.parse_args()
    schematic = SCHEMATIC if args.revision=="original" else RECONCILED
    basename = "course-design" if args.revision=="original" else "reconciled-r1"
    out = (args.out or ROOT/schematic.parent/"exports").resolve()
    out.mkdir(parents=True,exist_ok=True)

    def run(*parts, accepted=(0,)):
        command = [args.cli,*map(str,parts)]
        result = subprocess.run(command,cwd=ROOT,check=False)
        if result.returncode not in accepted:
            raise subprocess.CalledProcessError(result.returncode,command)
        return result.returncode

    original = hashlib.sha256((ROOT/schematic).read_bytes()).hexdigest()
    run("version")
    erc_exit = run("sch","erc","--exit-code-violations","--format","json","--severity-all","-o",out/"erc.json",
                   schematic,accepted=(0,5))
    netlist = out/f"{basename}.xml"
    run("sch","export","netlist","--format","kicadxml","-o",netlist,schematic)
    run("sch","export","bom","--group-by","Value,Footprint","-o",out/f"{basename}-bom.csv",schematic)
    run("sch","export","svg","-o",str(out)+"/",schematic)
    # KiCad writes a machine-specific absolute source filename. Preserve its
    # net data and normalize only that field for the shared archive.
    portable,count = re.subn(r"<source>[^<]*</source>",f"<source>{schematic.as_posix()}</source>",
                            netlist.read_text(encoding="utf-8"),count=1)
    if count!=1:
        raise ValueError("KiCad netlist source element missing")
    netlist.write_text(portable,encoding="utf-8",newline="\n")
    report = json.loads((out/"erc.json").read_text(encoding="utf-8"))
    severity = Counter(v["severity"] for sheet in report["sheets"] for v in sheet["violations"])
    print(f"ERC exit {erc_exit}: {dict(severity)}. See {out/'erc.json'}.")
    if hashlib.sha256((ROOT/schematic).read_bytes()).hexdigest()!=original:
        raise RuntimeError("Original schematic changed during export")


if __name__ == "__main__":
    main()
