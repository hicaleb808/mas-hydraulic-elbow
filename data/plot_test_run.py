"""Plot the full test run and print the key numbers.

Usage:  python plot_test_run.py            (reads full_test_run.csv next to this file)
Needs:  pip install pandas numpy matplotlib

The CSV is the Mega's Serial log from firmware/src/phase1 (phase1_test environment):
ms, state, target_psi, dial, flex_psi, extend_psi, elbow_deg, act_pos, pump, valves, act
valves is 4 digits: flex inlet, flex exhaust, extend inlet, extend exhaust (1 = open).
"""
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

HERE = Path(__file__).parent
df = pd.read_csv(HERE / "full_test_run.csv", dtype={"valves": str})
df = df[df.state == "RUNNING"].copy()
df["t"] = df.ms / 1000

fig, ax = plt.subplots(figsize=(13, 5.6))
ax.plot(df.t, df.flex_psi, color="#2a78d6", lw=2, label="Flex muscle")
ax.plot(df.t, df.extend_psi, color="#eb6834", lw=2, label="Extend muscle")
ax.axhline(60, color="#52514e", lw=1, ls=(0, (4, 3)))
ax.text(150, 60.8, "60 psi pump cutoff", fontsize=10.5, color="#52514e")
for x0, x1, lab in ((0, 50.5, "3 flex cycles"), (50.5, 93, "3 extend cycles"),
                    (93, 177, "Flex hold"), (177, 256, "Extend hold")):
    ax.axvline(x1, color="#e4e3df", lw=1.5)
    ax.text((x0 + x1) / 2, 69, lab, ha="center", fontsize=11.5)
ax.set(xlim=(0, 256), ylim=(-2, 72), xlabel="Time (s)", ylabel="Pressure (psi)")
ax.spines[["top", "right"]].set_visible(False)
ax.grid(color="#e4e3df")
ax.legend(loc="upper left", bbox_to_anchor=(0, 1.09), ncol=2, frameon=False)
fig.tight_layout()
fig.savefig(HERE / "full_test_run.png", dpi=200)


def slope(col, t0, t1):
    """Pressure change in psi/s over a window (least-squares line)."""
    w = df[(df.t >= t0) & (df.t <= t1)]
    return np.polyfit(w.t, w[col], 1)[0]


print(f"flex hold leak:   {slope('flex_psi', 110, 170):+.3f} psi/s")
print(f"extend hold leak: {slope('extend_psi', 202, 226):+.3f} psi/s")
print("saved full_test_run.png")
