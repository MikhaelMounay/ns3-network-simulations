import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

import os

# images go to ../Submission/diagrams (relative to this script)
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Submission", "diagrams")
os.makedirs(OUT, exist_ok=True)

COLORS = {"host": "#dbe9f6", "router": "#fde9cf", "switch": "#e3f1de"}


def draw(name, nodes, links, size, title, notes=None, xlim=None, ylim=None):
    fig, ax = plt.subplots(figsize=size, dpi=200)
    for a, b, label, style in links:
        xa, ya = nodes[a][0], nodes[a][1]
        xb, yb = nodes[b][0], nodes[b][1]
        color = style.get("color", "#444444")
        ax.plot([xa, xb], [ya, yb], color=color, lw=style.get("lw", 1.6),
                ls=style.get("ls", "-"), zorder=1)
        if label:
            mx, my = (xa + xb) / 2 + style.get("dx", 0), (ya + yb) / 2 + style.get("dy", 0)
            ax.text(mx, my, label, fontsize=style.get("fs", 6.5), ha="center", va="center",
                    color="#222222", zorder=3,
                    bbox=dict(boxstyle="round,pad=0.2", fc="white", ec="none", alpha=0.9))
    for key, (x, y, label, kind) in nodes.items():
        w = 1.25 if kind != "switch" else 1.05
        h = 0.5 if "\n" not in label else 0.62
        box = FancyBboxPatch((x - w / 2, y - h / 2), w, h, boxstyle="round,pad=0.03",
                             fc=COLORS[kind], ec="#333333", lw=1.0, zorder=2)
        ax.add_patch(box)
        ax.text(x, y, label, fontsize=7, ha="center", va="center", zorder=4, weight="bold"
                if kind == "router" else "normal")
    if notes:
        for (x, y, text, kw) in notes:
            ax.text(x, y, text, fontsize=kw.get("fs", 7), ha=kw.get("ha", "left"),
                    va="top", color=kw.get("color", "#222222"))
    ax.set_title(title, fontsize=9)
    if xlim:
        ax.set_xlim(*xlim)
    if ylim:
        ax.set_ylim(*ylim)
    ax.set_aspect("equal")
    ax.axis("off")
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, name), bbox_inches="tight")
    plt.close(fig)


# ---------------- Ping LAN ----------------
draw("fig0_lan_ping.png",
     {"n0": (0, 0, "n0\n10.44.7.10", "host"),
      "s": (3, 0, "Switch S\n(BridgeHelper)", "switch"),
      "n1": (6, 0, "n1\n10.44.7.20", "host")},
     [("n0", "s", "CSMA 80 Mbps, 8 us", {"dy": 0.35}),
      ("s", "n1", "CSMA 80 Mbps, 8 us", {"dy": 0.35})],
     (6, 1.6), "Starting point: ping LAN, subnet 10.44.7.0/24",
     xlim=(-0.8, 6.8), ylim=(-0.6, 0.8))

# ---------------- Part (a) ----------------
fwd = {"color": "#1f5fbf", "lw": 2.4}
ret = {"color": "#d9822b", "lw": 2.4, "ls": "--"}
nodesA = {
    "ha": (-3.2, 2, "Host A\n10.22.1.2", "host"),
    "swa": (-1.4, 2, "Switch A", "switch"),
    "r1": (0.6, 2, "R1\n10.22.1.1", "router"),
    "r2": (3.2, 4, "R2", "router"),
    "r3": (3.2, 0, "R3", "router"),
    "r4": (6.4, 4, "R4", "router"),
    "r5": (6.4, 0, "R5", "router"),
    "r6": (9.0, 2, "R6\n10.22.6.1", "router"),
    "swb": (11.0, 2, "Switch B", "switch"),
    "hb": (12.8, 2, "Host B\n10.22.6.2", "host"),
}
linksA = [
    ("ha", "swa", "", {}), ("swa", "r1", "", {}),
    ("r6", "swb", "", {}), ("swb", "hb", "", {}),
    ("r1", "r2", "10.22.12.0/30\n.1 R1 / .2 R2", dict(ret, dx=-0.55, dy=0.15)),
    ("r1", "r3", "10.22.13.0/30\n.1 R1 / .2 R3", dict(fwd, dx=-0.55, dy=-0.15)),
    ("r2", "r3", "10.22.23.0/30\n.1 R2 / .2 R3", {"dx": 0}),
    ("r2", "r4", "10.22.24.0/30\n.1 R2 / .2 R4", dict(ret, dy=0.35)),
    ("r3", "r5", "10.22.35.0/30\n.1 R3 / .2 R5", dict(fwd, dy=-0.35)),
    ("r4", "r5", "10.22.45.0/30\n.1 R4 / .2 R5", {"dx": 0}),
    ("r4", "r6", "10.22.46.0/30\n.1 R4 / .2 R6", dict(ret, dx=0.55, dy=0.15)),
    ("r5", "r6", "10.22.56.0/30\n.1 R5 / .2 R6", dict(fwd, dx=0.55, dy=-0.15)),
]
draw("fig1_q2c_topology.png", nodesA, linksA, (10, 4.4),
     "Part (a): static routing topology",
     notes=[(-3.8, 3.4, "LAN A 10.22.1.0/24\nCSMA 80 Mbps, 8 us", {}),
            (10.4, 3.4, "LAN B 10.22.6.0/24\nCSMA 80 Mbps, 8 us", {}),
            (-3.8, -0.6, "Core links: PointToPoint 30 Mbps, 4 ms\n"
             "Solid blue: data path R1-R3-R5-R6\nDashed orange: ACK path R6-R4-R2-R1", {})],
     xlim=(-4, 13.6), ylim=(-1.6, 4.6))

# ---------------- Part (b) ----------------
nodesB = {
    "ha": (-3.2, 4, "Host A\n10.33.1.2", "host"),
    "swa": (-1.3, 4, "Switch A", "switch"),
    "r1": (1.5, 4, "R1\n10.33.1.1", "router"),
    "r2": (0, 2, "R2", "router"),
    "r3": (3, 2, "R3", "router"),
    "r4": (0, 0, "R4\n10.33.4.1", "router"),
    "r5": (3, 0, "R5", "router"),
    "swb": (-2.0, 0, "Switch B", "switch"),
    "hb": (-3.9, 0, "Host B\n10.33.4.2", "host"),
}
linksB = [
    ("ha", "swa", "", {}), ("swa", "r1", "", {}),
    ("r4", "swb", "", {}), ("swb", "hb", "", {}),
    ("r1", "r2", "10.33.12.0/30\n(fails 50-62 s)", {"dx": -0.75, "color": "#b03030"}),
    ("r2", "r4", "10.33.24.0/30\n(fails 20-32 s)", {"dx": -0.85, "color": "#b03030"}),
    ("r1", "r3", "10.33.13.0/30", {"dx": 0.7}),
    ("r3", "r5", "10.33.35.0/30", {"dx": 0.75}),
    ("r4", "r5", "10.33.45.0/30", {"dy": -0.3}),
]
draw("fig2_olsr_topology.png", nodesB, linksB, (7.5, 4.6),
     "Part (b): OLSR topology",
     notes=[(-4.6, 5.2, "LAN A 10.33.1.0/24, CSMA 100 Mbps, 8 us", {}),
            (-4.6, -0.7, "LAN B 10.33.4.0/24, CSMA 100 Mbps, 8 us\n"
             "Core links: PointToPoint 20 Mbps, 5 ms (.1 = lower router)\n"
             "Path 1 (2 hops): R1-R2-R4    Path 2 (3 hops): R1-R3-R5-R4", {})],
     xlim=(-4.8, 4.2), ylim=(-1.9, 5.4))

# ---------------- Part (c) ----------------
slow = {"color": "#888888"}
fast = {"color": "#1f5fbf", "lw": 2.4}
nodesC = {
    "ha": (-3.2, 6, "Host A\n10.54.1.2", "host"),
    "swa": (-1.3, 6, "Switch A", "switch"),
    "r1": (1.5, 6, "R1\n10.54.1.1", "router"),
    "r2": (0, 4, "R2", "router"),
    "r3": (3, 4, "R3", "router"),
    "r4": (0, 2, "R4", "router"),
    "r5": (3, 2, "R5", "router"),
    "r7": (0, 0, "R7\n10.54.7.1", "router"),
    "r6": (3, 0, "R6", "router"),
    "swb": (-2.0, 0, "Switch B", "switch"),
    "hb": (-3.9, 0, "Host B\n10.54.7.2", "host"),
}
linksC = [
    ("ha", "swa", "", {}), ("swa", "r1", "", {}),
    ("r7", "swb", "", {}), ("swb", "hb", "", {}),
    ("r1", "r2", "10.54.12.0/30\nmetric 9", dict(slow, dx=-0.8)),
    ("r2", "r4", "10.54.24.0/30\nmetric 9", dict(slow, dx=-0.8)),
    ("r4", "r7", "10.54.47.0/30\nmetric 9", dict(slow, dx=-0.8)),
    ("r1", "r3", "10.54.13.0/30\nmetric 2", dict(fast, dx=0.8)),
    ("r3", "r5", "10.54.35.0/30\nmetric 2\n(fails 18-43 s)", dict(fast, dx=0.85, color="#b03030")),
    ("r5", "r6", "10.54.56.0/30\nmetric 2", dict(fast, dx=0.8)),
    ("r6", "r7", "10.54.67.0/30\nmetric 2", dict(fast, dy=-0.35)),
]
draw("fig3_ospf_topology.png", nodesC, linksC, (7.5, 6),
     "Part (c): OSPF-like topology (Ipv4GlobalRouting)",
     notes=[(-4.6, 7.2, "LAN A 10.54.1.0/24, CSMA 100 Mbps", {}),
            (-4.6, -0.8, "LAN B 10.54.7.0/24, CSMA 100 Mbps\n"
             "Slow links (grey): 20 Mbps, 5 ms, metric 9, cost 27\n"
             "Fast links (blue): 60 Mbps, 5 ms, metric 2, cost 8", {})],
     xlim=(-4.8, 4.6), ylim=(-2.0, 7.4))

# ---------------- Part (d) ----------------
nodesD = {
    "ha": (0, 0, "Host A\n10.66.1.2", "host"),
    "swa": (2, 0, "Switch A", "switch"),
    "r1": (4, 0, "R1", "router"),
    "r2": (7, 0, "R2", "router"),
    "r3": (10, 0, "R3", "router"),
    "swb": (12, 0, "Switch B", "switch"),
    "hb": (14, 0, "Host B\n10.66.3.2", "host"),
}
linksD = [
    ("ha", "swa", "", {}), ("swa", "r1", "", {}),
    ("r1", "r2", "Core 1 10.66.12.0/30\n.1 R1 / .2 R2\n50 Mbps, MTU 1400", {"dy": 0.75}),
    ("r2", "r3", "Core 2 10.66.23.0/30\n.1 R2 / .2 R3\n50 Mbps, MTU 900", {"dy": 0.75}),
    ("r3", "swb", "", {}), ("swb", "hb", "", {}),
]
draw("fig4_frag_topology.png", nodesD, linksD, (10, 2.4),
     "Part (d): ARP and fragmentation topology",
     notes=[(0.0, -0.55, "LAN A 10.66.1.0/24, R1 = .1\nCSMA 100 Mbps, MTU 4000", {}),
            (10.4, -0.55, "LAN B 10.66.3.0/24, R3 = .1\nCSMA 100 Mbps, MTU 4000", {})],
     xlim=(-0.8, 14.8), ylim=(-1.4, 1.6))
print("ok")
