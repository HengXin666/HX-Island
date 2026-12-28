#!/usr/bin/env python3
# Signature card states.svg: real offscreen screenshots of the island (compact pills, expanded cards) laid out by row,
# from showcase.json "signature"; a glow walks from shot to shot, the shots themselves never move
# Usage: python3 docs/assets/signature.py docs/assets/showcase.json --skill <hx-readme-showcase dir>
import argparse
import json
import struct
import sys
from pathlib import Path

W, PAD, GAP = 1200, 28, 18


def png_size(path):
    with open(path, "rb") as fh:
        head = fh.read(24)
    return struct.unpack(">II", head[16:24])


def render(spec, kit):
    sig, pal = spec["signature"], kit.palette(spec)
    colors = kit.accents(pal)
    out = [f'<text class="mono" x="{PAD}" y="44" font-size="14" letter-spacing="2" style="fill:{pal["a1"]}">{kit.esc(sig["kicker"])}</text>']
    y = 64
    total = sum(len(r["items"]) for r in sig["rows"])
    period = 1.2 * total
    n = 0
    for r, row in enumerate(sig["rows"]):
        out.append(f'<text x="{PAD}" y="{y + 22}" font-size="18" font-weight="700">{kit.esc(row["title"])}</text>')
        if row.get("sub"):
            out.append(f'<text class="mute" x="{PAD + kit.text_width(row["title"], 18) + 14:.0f}" y="{y + 22}" font-size="14">{kit.esc(row["sub"])}</text>')
        y += 40
        items = row["items"]
        slot = (W - PAD * 2 - GAP * (len(items) - 1)) / len(items)
        sizes = [png_size(it["img"]) for it in items]
        scale = min(min(slot / w for w, _ in sizes), row.get("max_scale", 1.0))
        row_h = max(h for _, h in sizes) * scale
        for k, (it, (w, h)) in enumerate(zip(items, sizes)):
            dw, dh = w * scale, h * scale
            sx = PAD + k * (slot + GAP)
            x = sx + (slot - dw) / 2
            color = colors[n % 3]
            d = f"animation-delay:{n * 1.2:.1f}s;animation-duration:{period:.1f}s"
            out.append(
                f'<g class="rise" style="{kit.delay(n)}">'
                f'<rect class="hl" x="{x - 5:.0f}" y="{y - 5:.0f}" width="{dw + 10:.0f}" height="{dh + 10:.0f}" rx="14" fill="none" stroke="{color}" stroke-width="3" style="{d}"/>'
                f'<image href="{kit.data_uri(it["img"])}" x="{x:.1f}" y="{y:.1f}" width="{dw:.1f}" height="{dh:.1f}"/>'
                f'<circle cx="{sx + 8:.0f}" cy="{y + row_h + 22:.0f}" r="4" fill="{color}"/>'
                f'<text class="mute" x="{sx + 20:.0f}" y="{y + row_h + 27:.0f}" font-size="{kit.fit_size(it["caption"], 14, slot - 24)}">{kit.esc(it["caption"])}</text></g>'
            )
            n += 1
        y += row_h + 52
    height = int(y)
    css = ".hl{opacity:0;animation:hl 9s ease-in-out infinite}@keyframes hl{0%{opacity:0}4%,12%{opacity:.9}18%,100%{opacity:0}}"
    return kit.shell(W, height, sig["label"], "".join(out), pal, css)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("spec")
    ap.add_argument("--skill", required=True, help="hx-readme-showcase skill dir (its scripts/cards/kit.py is reused)")
    args = ap.parse_args()
    sys.path.insert(0, str(Path(args.skill) / "scripts"))
    from cards import kit

    spec = json.loads(Path(args.spec).read_text(encoding="utf-8"))
    target = Path(args.spec).parent / spec["signature"]["file"]
    target.write_text(render(spec, kit), encoding="utf-8")
    print(f"{target}  {target.stat().st_size / 1024:.0f} KiB")


if __name__ == "__main__":
    main()
