import os
import re

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

# reads ../Submission/outputs and writes ../Submission/diagrams (relative to this script)
HERE = os.path.dirname(os.path.abspath(__file__))
SUB = os.path.join(HERE, "..", "Submission")


def load(run):
    """Return (times, MiB received) from the 2 s progress lines of a run."""
    times, mib = [], []
    with open(os.path.join(SUB, "outputs", run, "console_output.txt")) as f:
        for line in f:
            m = re.match(r"t = (\d+) s  BytesReceived = (\d+)", line)
            if m:
                times.append(int(m.group(1)))
                mib.append(int(m.group(2)) / 1048576)
    return times, mib


def plot(runs, labels, events, name, title):
    colors = ["#1f5fbf", "#d9822b"]
    fig, ax = plt.subplots(figsize=(7.5, 3.4), dpi=200)
    for run, label, color in zip(runs, labels, colors):
        t, m = load(run)
        ax.plot(t, m, marker="o", ms=2.5, lw=1.6, label=label, color=color)
    for x, text in events:
        ax.axvline(x, color="#999999", ls=":", lw=1)
        ax.text(x, ax.get_ylim()[1] * 0.98, text, rotation=90, fontsize=6.5,
                va="top", ha="right", color="#555555")
    ax.set_xlabel("Simulation time (s)", fontsize=8)
    ax.set_ylabel("Data received at Host B (MiB)", fontsize=8)
    ax.set_title(title, fontsize=9)
    ax.tick_params(labelsize=7)
    ax.grid(alpha=0.3)
    ax.legend(fontsize=7, loc="lower right")
    fig.tight_layout()
    fig.savefig(os.path.join(SUB, "diagrams", name))
    plt.close(fig)


plot(["part3_olsr_baseline", "part3_olsr_fail24"],
     ["Baseline (R2-R4 fails at 20 s)", "Delayed run (R2-R4 fails at 24 s)"],
     [(20, "R2-R4 down (baseline)"), (24, "R2-R4 down (delayed)"), (32, "R2-R4 up"),
      (50, "R1-R2 down"), (62, "R1-R2 up")],
     "fig5_olsr_progress.png", "Part (b): sink progress every 2 s")

plot(["q4_metric2", "q4_metric8"],
     ["Fast metric 2 (fast path preferred)", "Fast metric 8 (slow path preferred)"],
     [(18, "R3-R5 down"), (43, "R3-R5 up"), (115, "original stop time")],
     "fig6_ospf_progress.png", "Part (c): sink progress every 2 s")

print("ok")
