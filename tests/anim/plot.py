# overlay 岛仔 (daozai_curves.rs) and HX-Island (hx_curves.mjs) curves; prints the largest difference per column
import csv, sys
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams["font.family"] = ["Noto Sans CJK JP", "DejaVu Sans"]
def load(p):
    d = {}
    for r in csv.DictReader(open(p)):
        d.setdefault(r["scenario"], []).append(r)
    return d
dz, hx = load(sys.argv[1]), load(sys.argv[2])
cols = ["w", "h", "p", "reveal", "slide", "in_opacity", "header"]
for sc in dz:
    for c in cols:
        a = [float(r[c]) for r in dz[sc] if r[c] != ""]; b = [float(r[c]) for r in hx[sc] if r[c] != ""]
        if a: print(f"{sc:6s} {c:10s} max|daozai-hx| = {max(abs(x-y) for x,y in zip(a,b)):.4f}  ({len(a)} frames)")
fig, ax = plt.subplots(2, 3, figsize=(15, 8))
for i, sc in enumerate(["open", "close", "page"]):
    t = [float(r["t"]) * 1000 for r in dz[sc]]
    for c, col in (("w", "#3eacf8"), ("h", "#f23046")):
        ax[0][i].plot(t, [float(r[c]) for r in dz[sc]], color=col, lw=5, alpha=0.35, label=f"岛仔 {c}")
        ax[0][i].plot(t, [float(r[c]) for r in hx[sc]], color=col, lw=1.4, ls="--", marker=".", ms=3, label=f"HX-Island {c}")
    ax[0][i].set_title(f"{sc}: size (px) vs time (ms), 60 Hz"); ax[0][i].grid(alpha=0.3); ax[0][i].legend(fontsize=8)
    rc = ["p", "reveal"] + (["in_opacity", "header"] if sc == "page" else [])
    for c, col in zip(rc, ["#30d158", "#ffc43d", "#8e8e99", "#ff8a3d"]):
        ax[1][i].plot(t, [float(r[c]) for r in dz[sc]], color=col, lw=5, alpha=0.35, label=f"岛仔 {c}")
        ax[1][i].plot(t, [float(r[c]) for r in hx[sc]], color=col, lw=1.4, ls="--", label=f"HX-Island {c}")
    if sc == "page":
        a2 = ax[1][i].twinx()
        a2.plot(t, [float(r["slide"]) for r in dz[sc]], color="#66dbff", lw=5, alpha=0.35, label="岛仔 slide px")
        a2.plot(t, [float(r["slide"]) for r in hx[sc]], color="#66dbff", lw=1.4, ls="--", label="HX slide px"); a2.legend(fontsize=7, loc="center right")
    ax[1][i].set_title(f"{sc}: progress / content"); ax[1][i].grid(alpha=0.3); ax[1][i].legend(fontsize=7)
fig.suptitle("岛仔 Spring (daozai src/anim.rs, Rust) vs HX-Island DzSpring (qml/dzanim.js) — thick: 岛仔, dashed: ours")
fig.tight_layout(); fig.savefig(sys.argv[3], dpi=90)
