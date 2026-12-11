"""Plot the private recorded forecast audit created by validate_session.py."""
import argparse
import json
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLORS = {
    "Collecting trend":"#cf8400",
    "Trend reset · abrupt change":"#b03236",
    "Contact advisory":"#732f87",
    "Trend below noise gate":"#14736e",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--audit",type=Path,default=Path("data/bench/forecast-audit.json"))
    parser.add_argument("--out",type=Path,default=Path("docs/images/results/electrode-forecast-audit.png"))
    args = parser.parse_args()
    rows = json.loads(args.audit.read_text(encoding="utf-8"))
    start = rows[0]["t"]
    minutes = [(r["t"]-start)/60 for r in rows]
    paired = [(t,r["M"],r["MGate"]) for t,r in zip(minutes,rows) if "MGate" in r]
    fig,axes = plt.subplots(3,1,figsize=(12,7.8),sharex=True,layout="constrained")
    fig.suptitle("Recorded bench session · why electrode forecasts were withheld",fontsize=16,fontweight="bold")
    for key,color in (("covered","#14736e"),("reference","#404f84")):
        axes[0].plot(minutes,[r[key] for r in rows],label=key.capitalize(),color=color,lw=0.9)
    axes[0].set_ylabel("ADC envelope (mV)")
    axes[0].legend(loc="upper right",ncols=2,frameon=False)
    axes[1].plot(minutes,[r["M"] for r in rows],color="#426886",lw=1,label="Causal independent pair (held between updates)")
    axes[1].axhline(20,color="#b03236",ls="--",lw=1,label="Candidate upper threshold")
    for status,color in COLORS.items():
        values = [(t,m) for t,m,gate in paired if gate["status"]==status]
        if values:
            x,y = zip(*values)
            axes[1].scatter(x,y,s=11,color=color,label=status)
    axes[1].set_ylabel("Differential change (mV)")
    axes[1].legend(loc="upper right",ncols=2,frameon=True,fontsize=8)
    axes[2].scatter([t for t,m,gate in paired],[gate["span"] for t,m,gate in paired],
                    s=8,c="#426886",label="Available uninterrupted fit span")
    axes[2].axhline(120,color="#b03236",ls="--",lw=1,label="120 s required")
    axes[2].legend(loc="upper right",ncols=2,frameon=False,fontsize=8)
    axes[2].set_ylabel("Fit history (s)")
    axes[2].set_xlabel("Minutes since first recorded snapshot")
    for ax in axes:
        ax.grid(alpha=0.22)
        ax.spines[["top","right"]].set_visible(False)
    args.out.parent.mkdir(exist_ok=True,parents=True)
    fig.savefig(args.out,dpi=165)
    plt.close(fig)


if __name__=="__main__":
    main()
