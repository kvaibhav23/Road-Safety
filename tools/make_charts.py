"""Draws evidence/batch-chart.svg and .png from evidence/batch.csv."""
import csv, pathlib
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
R = pathlib.Path(__file__).resolve().parent.parent
rows = [r for r in csv.DictReader((R / "evidence/batch.csv").open()) if r["condition"] in ("clear", "trucks_between")]
plt.rcParams.update({"font.size": 11, "svg.hashsalt": "sanket", "font.family": "sans-serif"})
f, ax = plt.subplots(figsize=(9, 4.6)); names = []
for i, r in enumerate(rows):
    y, stop, mean, lo, hi = -i, *(float(r[k]) for k in ("stopping_distance_m", "first_voice_mean_m", "first_voice_p05_m", "first_voice_p95_m"))
    ax.plot([lo, hi], [y, y], color="#2a78d6", lw=5, alpha=.28, solid_capstyle="round", label="First voice, middle 90 % of runs" if not i else None)
    ax.plot(stop, y, "o", ms=9, color="#eb6834", label="Stopping distance" if not i else None); ax.plot(mean, y, "o", ms=9, color="#2a78d6", label="First voice, average" if not i else None)
    ax.text(510, y, f"{float(r['warned_in_time_percent']):.1f} %", va="center"); names.append(f"{'Clear road' if r['condition'] == 'clear' else 'Trucks between'}, {r['speed_kmh']} km/h")
ax.text(510, .75, "Warned in time", fontweight="bold"); ax.set_yticks([-i for i in range(len(rows))], names); ax.set_xlim(0, 590); ax.set_ylim(-len(rows) + .4, 1.1); ax.set_xticks(range(0, 501, 100)); ax.set_xlabel("Metres before the hazard")
ax.grid(axis="x", color="#e2e2e2"); ax.set_axisbelow(True); [ax.spines[s].set_visible(False) for s in ("top", "right", "left")]; ax.tick_params(axis="y", length=0)
ax.legend(loc="upper center", bbox_to_anchor=(.4, -.15), ncol=3, frameon=False); f.suptitle("First voice against stopping distance, 1,000 runs per row (simulation, real firmware)", x=.02, ha="left", fontweight="bold", fontsize=12); f.tight_layout()
for e in ("svg", "png"): f.savefig(R / f"evidence/batch-chart.{e}", dpi=140, metadata={"Date": None} if e == "svg" else None)
print("evidence/batch-chart.svg and .png written")
