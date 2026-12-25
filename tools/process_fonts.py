#!/usr/bin/env python3
"""Post-process Korean Patch bitmap fonts (.fnt/.png) after BMFont export.

Examples:
  # Freshly exported bigFont + goldFont (white + black outline):
  python tools/process_fonts.py --gold-gradient --offset 6

  # Only check current fonts against ko_KR.json without modifying files:
  python tools/process_fonts.py --check
"""

import argparse
import json
import re
from pathlib import Path
from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parent.parent
FONTS_DIR = ROOT / "resources" / "fonts"
KO_JSON = ROOT / "resources" / "lang" / "ko_KR.json"

TOP_GOLD = (255, 160, 10)  # #ffa00a
BOT_GOLD = (255, 230, 74)  # #ffe64a

CHAR_LINE_RE = re.compile(
    r"^(char\s+id=)(\d+)(\s+x=)(\d+)(\s+y=)(\d+)"
    r"(\s+width=)(\d+)(\s+height=)(\d+)"
    r"(\s+xoffset=)(-?\d+)(\s+yoffset=)(-?\d+)"
    r"(\s+xadvance=)(-?\d+)(.*)$",
    re.M,
)


def parse_chars(txt: str) -> list[tuple[int, int, int, int, int, int, int, int]]:
    rows = []
    for m in CHAR_LINE_RE.finditer(txt):
        rows.append(tuple(int(m.group(i)) for i in (2, 4, 6, 8, 10, 12, 14, 16)))
    return rows


def apply_gold_gradient(name: str) -> None:
    fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
    png_path = FONTS_DIR / f"{name}-uhd_ko_KR.png"
    txt = fnt_path.read_text(encoding="utf-8")
    im = Image.open(png_path).convert("RGBA")

    count = 0
    for cid, x, y, w, h, *_ in parse_chars(txt):
        if w <= 0 or h <= 0:
            continue
        crop = im.crop((x, y, x + w, y + h))
        rgb = crop.convert("RGB")
        alpha = crop.getchannel("A")
        r_bytes = rgb.getchannel("R").tobytes()
        a_bytes = alpha.tobytes()

        bright_rows = [
            ry for ry in range(h)
            if any(a_bytes[ry * w + rx] > 16 and r_bytes[ry * w + rx] > 30 for rx in range(w))
        ]
        if not bright_rows:
            continue

        y_min, y_max = bright_rows[0], bright_rows[-1]
        span = max(1, y_max - y_min)
        strip = Image.new("RGB", (1, h))
        for ry in range(h):
            t = max(0.0, min(1.0, (ry - y_min) / span if y_max > y_min else 0.5))
            strip.putpixel(
                (0, ry),
                (
                    round(TOP_GOLD[0] + (BOT_GOLD[0] - TOP_GOLD[0]) * t),
                    round(TOP_GOLD[1] + (BOT_GOLD[1] - TOP_GOLD[1]) * t),
                    round(TOP_GOLD[2] + (BOT_GOLD[2] - TOP_GOLD[2]) * t),
                ),
            )
        colored = ImageChops.multiply(rgb, strip.resize((w, h), Image.Resampling.NEAREST)).convert("RGBA")
        colored.putalpha(alpha)
        im.paste(colored, (x, y))
        count += 1

    im.save(png_path, format="PNG", optimize=True)
    print(f"[{name}] Applied #ffa00a -> #ffe64a gradient to {count} glyphs.")


def match_hangul_to_uppercase(name: str) -> None:
    fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
    png_path = FONTS_DIR / f"{name}-uhd_ko_KR.png"
    txt = fnt_path.read_text(encoding="utf-8")
    rows = parse_chars(txt)

    az = [r for r in rows if 65 <= r[0] <= 90]
    ko = [r for r in rows if 0xAC00 <= r[0] <= 0xD7A3]
    if not az or not ko:
        return

    az_h = sum(r[4] for r in az) / len(az)
    ko_h = sum(r[4] for r in ko) / len(ko)
    az_yo = sum(r[6] for r in az) / len(az)
    ko_yo = sum(r[6] for r in ko) / len(ko)

    scale = az_h / ko_h
    if 0.985 <= scale <= 1.015:
        print(f"[{name}] Hangul height ({ko_h:.1f}) already matches A-Z ({az_h:.1f}); skipping resize.")
        return

    # Align average vertical center of scaled Hangul to average vertical center of A-Z
    target_ko_yo = az_yo + (az_h - ko_h * scale) * 0.5
    delta_h = ko_h * (1.0 - scale)
    bias = (target_ko_yo - ko_yo) / delta_h if abs(delta_h) > 0.1 else 0.5

    im = Image.open(png_path).convert("RGBA")
    clear_box = Image.new("RGBA", (1, 1), (0, 0, 0, 0))
    lines = txt.splitlines(keepends=True)
    new_lines = []
    scaled = 0

    for line in lines:
        m = CHAR_LINE_RE.match(line.rstrip("\r\n"))
        if not m or not (0xAC00 <= int(m.group(2)) <= 0xD7A3):
            new_lines.append(line)
            continue

        cid = int(m.group(2))
        x, y, w, h, xo, yo, xa = (
            int(m.group(4)), int(m.group(6)), int(m.group(8)),
            int(m.group(10)), int(m.group(12)), int(m.group(14)), int(m.group(16))
        )

        if w > 0 and h > 0:
            new_w = max(1, round(w * scale))
            new_h = max(1, round(h * scale))
            crop = im.crop((x, y, x + w, y + h))
            resized = crop.resize((new_w, new_h), Image.Resampling.LANCZOS)
            im.paste(clear_box.resize((w, h)), (x, y))
            im.paste(resized, (x, y))
        else:
            new_w, new_h = w, h

        new_xo = round(xo * scale)
        new_yo = round(yo + (h - new_h) * bias)
        new_xa = max(1, round(xa * scale))

        eol = line[len(line.rstrip("\r\n")):]
        new_lines.append(
            f"{m.group(1)}{cid}{m.group(3)}{x}{m.group(5)}{y}"
            f"{m.group(7)}{new_w}{m.group(9)}{new_h}"
            f"{m.group(11)}{new_xo}{m.group(13)}{new_yo}"
            f"{m.group(15)}{new_xa}{m.group(17)}{eol}"
        )
        scaled += 1

    im.save(png_path, format="PNG", optimize=True)
    fnt_path.write_text("".join(new_lines), encoding="utf-8")
    print(f"[{name}] Scaled {scaled} Hangul glyphs by {scale:.4f} (A-Z {az_h:.1f} / KO {ko_h:.1f}).")


def ensure_dot_glyphs(name: str) -> None:
    fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
    png_path = FONTS_DIR / f"{name}-uhd_ko_KR.png"
    txt = fnt_path.read_text(encoding="utf-8")
    im = Image.open(png_path).convert("RGBA")
    rows = {r[0]: r for r in parse_chars(txt)}

    if 46 not in rows:
        return

    _, px, py, pw, ph, pxo, pyo, pxa = rows[46]
    az = [r for r in rows.values() if 65 <= r[0] <= 90]
    az_center = (sum(r[6] + r[4] * 0.5 for r in az) / len(az)) if az else (pyo + ph * 0.5)
    mid_yo = round(az_center - ph * 0.5)

    def is_visible(cid: int) -> bool:
        if cid not in rows:
            return False
        _, x, y, w, h, *_ = rows[cid]
        if w <= 0 or h <= 0:
            return False
        return im.crop((x, y, x + w, y + h)).getchannel("A").getextrema()[1] >= 20

    need_183 = not is_visible(183)
    need_8226 = not is_visible(8226)
    if not need_183 and not need_8226:
        return

    lines = txt.splitlines(keepends=True)
    has_183 = 183 in rows
    new_lines = []
    inserted_183 = False

    for line in lines:
        eol = line[len(line.rstrip("\r\n")):]
        if line.startswith("chars count="):
            m = re.match(r"chars count=(\d+)(.*)", line, re.S)
            cnt = int(m.group(1)) + (1 if (need_183 and not has_183) else 0)
            new_lines.append(f"chars count={cnt}{m.group(2)}")
            continue
        if need_8226 and line.startswith("char id=8226 "):
            new_lines.append(
                f"char id=8226  x={px:<5} y={py:<5} width={pw:<5} height={ph:<5} "
                f"xoffset={pxo + 3:<5} yoffset={mid_yo:<5} xadvance={pxa + 8:<5} page=0  chnl=15{eol}"
            )
            continue
        if need_183 and line.startswith("char id=183 "):
            new_lines.append(
                f"char id=183   x={px:<5} y={py:<5} width={pw:<5} height={ph:<5} "
                f"xoffset={pxo:<5} yoffset={mid_yo:<5} xadvance={pxa + 2:<5} page=0  chnl=15{eol}"
            )
            inserted_183 = True
            continue
        new_lines.append(line)
        if need_183 and not has_183 and not inserted_183 and line.startswith("char id=46 "):
            new_lines.append(
                f"char id=183   x={px:<5} y={py:<5} width={pw:<5} height={ph:<5} "
                f"xoffset={pxo:<5} yoffset={mid_yo:<5} xadvance={pxa + 2:<5} page=0  chnl=15{eol}"
            )
            inserted_183 = True

    fnt_path.write_text("".join(new_lines), encoding="utf-8")
    print(f"[{name}] Updated dot glyphs (id=183:{need_183}, id=8226:{need_8226}).")


def shift_offsets(name: str, dx: int, dy: int) -> None:
    if dx == 0 and dy == 0:
        return
    fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
    lines = fnt_path.read_text(encoding="utf-8").splitlines(keepends=True)
    out = []
    cnt = 0
    for line in lines:
        m = CHAR_LINE_RE.match(line.rstrip("\r\n"))
        if m:
            eol = line[len(line.rstrip("\r\n")):]
            out.append(
                f"{m.group(1)}{m.group(2)}{m.group(3)}{m.group(4)}{m.group(5)}{m.group(6)}"
                f"{m.group(7)}{m.group(8)}{m.group(9)}{m.group(10)}"
                f"{m.group(11)}{int(m.group(12)) + dx}{m.group(13)}{int(m.group(14)) + dy}"
                f"{m.group(15)}{m.group(16)}{m.group(17)}{eol}"
            )
            cnt += 1
        else:
            out.append(line)
    fnt_path.write_text("".join(out), encoding="utf-8")
    print(f"[{name}] Shifted {cnt} char offsets by ({dx:+d}, {dy:+d}).")


def validate_all() -> None:
    d = json.loads(KO_JSON.read_text(encoding="utf-8"))
    items = (
        list(d.get("exact", {}).items())
        + [(f"{s}:{k}", v) for s, m in d.get("scoped", {}).items() for k, v in m.items()]
        + [(p["regex"], p["replace"]) for p in d.get("patterns", [])]
    )

    for name in ("bigFont", "chatFont", "goldFont", "gjFont19"):
        fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
        png_path = FONTS_DIR / f"{name}-uhd_ko_KR.png"
        if not fnt_path.exists() or not png_path.exists():
            print(f"[{name}] Missing .fnt or .png!")
            continue
        txt = fnt_path.read_text(encoding="utf-8")
        rows = parse_chars(txt)
        cset = {r[0] for r in rows}
        az = [r for r in rows if 65 <= r[0] <= 90]
        ko = [r for r in rows if 0xAC00 <= r[0] <= 0xD7A3]
        miss = [v for _, v in items if any(ord(c) >= 32 and ord(c) not in cset for c in v)]
        az_h = sum(r[4] for r in az) / len(az) if az else 0.0
        ko_h = sum(r[4] for r in ko) / len(ko) if ko else 0.0
        m_cnt = re.search(r"^chars count=(\d+)", txt, re.M)
        hdr_cnt = int(m_cnt.group(1)) if m_cnt else -1
        m_lh = re.search(r"^common\s+lineHeight=(\d+)", txt, re.M)
        lh = int(m_lh.group(1)) if m_lh else -1
        print(
            f"[{name}] chars={len(rows)} (hdr={hdr_cnt}), lh={lh}, AZ_h={az_h:.1f}, KO_h={ko_h:.1f}, "
            f"has183={183 in cset}, has8226={8226 in cset}, "
            f"has30={30 in cset}, has127={127 in cset}, missing_in_ko_KR={len(miss)}"
        )


VANILLA_LINE_HEIGHTS = {
    "bigFont": 130,
    "chatFont": 65,
}
VANILLA_EMOTE_ADVANCES = {
    "bigFont": (169, 202),  # (id=127 normal, id=30 jumbo)
    "chatFont": (67, 83),
}


def ensure_emote_placeholders(name: str) -> None:
    if name not in VANILLA_EMOTE_ADVANCES:
        return
    fnt_path = FONTS_DIR / f"{name}-uhd_ko_KR.fnt"
    if not fnt_path.exists():
        return

    txt = fnt_path.read_text(encoding="utf-8")
    m_lh = re.search(r"^common\s+lineHeight=(\d+)", txt, re.M)
    if not m_lh:
        return
    line_height = int(m_lh.group(1))
    rows = parse_chars(txt)
    az = [r for r in rows if 65 <= r[0] <= 90]
    az_mid = (sum(r[6] + r[4] * 0.5 for r in az) / len(az)) if az else (line_height * 0.5)

    ref_lh = VANILLA_LINE_HEIGHTS[name]
    adv127_ref, adv30_ref = VANILLA_EMOTE_ADVANCES[name]
    adv127 = round(adv127_ref * line_height / ref_lh)
    adv30 = round(adv30_ref * line_height / ref_lh)
    yo = round(az_mid)

    def fmt_line(cid: int, xa: int, eol: str) -> str:
        xo = xa // 2
        return (
            f"char id={cid:<4} x=0     y=0     width=0     height=0     "
            f"xoffset={xo:<5} yoffset={yo:<5} xadvance={xa:<5} page=0  chnl=15{eol}"
        )

    lines = txt.splitlines(keepends=True)
    default_eol = "\r\n" if "\r\n" in txt else "\n"
    filtered = [
        line for line in lines
        if not (line.startswith("char id=127 ") or line.startswith("char id=30 "))
    ]

    last_char_idx = -1
    for i, line in enumerate(filtered):
        if line.startswith("char "):
            last_char_idx = i

    char_count = sum(1 for line in filtered if line.startswith("char ")) + 2
    out = []
    for i, line in enumerate(filtered):
        if line.startswith("chars count="):
            eol = line[len(line.rstrip("\r\n")):] or default_eol
            out.append(f"chars count={char_count}{eol}")
            continue
        out.append(line)
        if i == last_char_idx:
            eol = line[len(line.rstrip("\r\n")):] or default_eol
            out.append(fmt_line(127, adv127, eol))
            out.append(fmt_line(30, adv30, eol))

    if last_char_idx < 0:
        out.append(fmt_line(127, adv127, default_eol))
        out.append(fmt_line(30, adv30, default_eol))

    fnt_path.write_text("".join(out), encoding="utf-8")
    print(f"[{name}] Ensured emote placeholders id=127(xa={adv127}) and id=30(xa={adv30}) at yoffset={yo}.")


def ensure_chat_cursor_glyph() -> None:
    """Replace chatFont's '|' (id=124) with vanilla GD's crisp 5x57 bar and exact metrics."""
    fnt_path = FONTS_DIR / "chatFont-uhd_ko_KR.fnt"
    png_path = FONTS_DIR / "chatFont-uhd_ko_KR.png"
    if not fnt_path.exists() or not png_path.exists():
        return

    txt = fnt_path.read_text(encoding="utf-8")
    m_lh = re.search(r"^common\s+lineHeight=(\d+)", txt, re.M)
    line_height = int(m_lh.group(1)) if m_lh else 64
    yo = line_height - 65 + 12  # match vanilla bottom-up midpoint 24.5 (11 for lh=64, 12 for lh=65)

    rows = {r[0]: r for r in parse_chars(txt)}
    im = Image.open(png_path).convert("RGBA")
    clear_box = Image.new("RGBA", (1, 1), (0, 0, 0, 0))

    pipe = Image.new("RGBA", (5, 57), (0, 0, 0, 0))
    for ry in range(55):
        pipe.putpixel((1, ry), (255, 255, 255, 176))
        for rx in (2, 3, 4):
            pipe.putpixel((rx, ry), (255, 255, 255, 255))
    pipe.putpixel((1, 55), (255, 255, 255, 163))
    for rx in (2, 3, 4):
        pipe.putpixel((rx, 55), (255, 255, 255, 237))

    other_max_y = max((r[2] + r[4] for cid, r in rows.items() if cid != 124), default=0)
    if 124 in rows and rows[124][2] >= other_max_y + 2 and rows[124][3] == 5 and rows[124][4] == 57:
        nx, ny = rows[124][1], rows[124][2]
    else:
        if 124 in rows and rows[124][3] > 0 and rows[124][4] > 0:
            _, ox, oy, ow, oh, *_ = rows[124]
            im.paste(clear_box.resize((ow, oh)), (ox, oy))
        nx, ny = 0, other_max_y + 4
        if ny + 57 > im.height:
            raise RuntimeError(f"chatFont PNG height {im.height} too small for cursor glyph at y={ny}")

    im.paste(pipe, (nx, ny))
    im.save(png_path, format="PNG", optimize=True)

    lines = txt.splitlines(keepends=True)
    default_eol = "\r\n" if "\r\n" in txt else "\n"
    has_124 = 124 in rows
    out = []
    inserted = False

    def fmt_pipe(eol: str) -> str:
        return (
            f"char id=124  x={nx:<5} y={ny:<5} width=5     height=57    "
            f"xoffset=3     yoffset={yo:<5} xadvance=12    page=0  chnl=15{eol}"
        )

    last_char_idx = -1
    for i, line in enumerate(lines):
        if line.startswith("char "):
            last_char_idx = i

    for i, line in enumerate(lines):
        eol = line[len(line.rstrip("\r\n")):] or default_eol
        if not has_124 and line.startswith("chars count="):
            m = re.match(r"chars count=(\d+)(.*)", line, re.S)
            out.append(f"chars count={int(m.group(1)) + 1}{m.group(2)}")
            continue
        if line.startswith("char id=124 "):
            out.append(fmt_pipe(eol))
            inserted = True
            continue
        out.append(line)
        if not has_124 and not inserted and i == last_char_idx:
            out.append(fmt_pipe(eol))
            inserted = True

    fnt_path.write_text("".join(out), encoding="utf-8")
    print(f"[chatFont] Updated '|' (id=124) at ({nx},{ny}) 5x57 xo=3 yo={yo} xa=12.")


def ensure_gold_line_height(target_lh: int = 104) -> None:
    """Match goldFont lineHeight to vanilla GD (104) so auto-sized ButtonSprites keep full height."""
    fnt_path = FONTS_DIR / "goldFont-uhd_ko_KR.fnt"
    if not fnt_path.exists():
        return

    txt = fnt_path.read_text(encoding="utf-8")
    m_common = re.search(r"^(common\s+lineHeight=)(\d+)(\s+base=)(\d+)(.*)$", txt, re.M)
    if not m_common:
        return
    cur_lh = int(m_common.group(2))
    cur_base = int(m_common.group(4))
    if cur_lh >= target_lh:
        return

    delta = target_lh - cur_lh
    dy = delta // 2
    lines = txt.splitlines(keepends=True)
    out = []
    shifted = 0
    for line in lines:
        if line.startswith("common "):
            eol = line[len(line.rstrip("\r\n")):]
            out.append(
                f"{m_common.group(1)}{target_lh}{m_common.group(3)}{cur_base + dy}"
                f"{m_common.group(5).rstrip(chr(13) + chr(10))}{eol}"
            )
            continue
        m = CHAR_LINE_RE.match(line.rstrip("\r\n"))
        if m:
            eol = line[len(line.rstrip("\r\n")):]
            out.append(
                f"{m.group(1)}{m.group(2)}{m.group(3)}{m.group(4)}{m.group(5)}{m.group(6)}"
                f"{m.group(7)}{m.group(8)}{m.group(9)}{m.group(10)}"
                f"{m.group(11)}{m.group(12)}{m.group(13)}{int(m.group(14)) + dy}"
                f"{m.group(15)}{m.group(16)}{m.group(17)}{eol}"
            )
            shifted += 1
        else:
            out.append(line)

    fnt_path.write_text("".join(out), encoding="utf-8")
    print(f"[goldFont] Normalized lineHeight {cur_lh} -> {target_lh} (yoffset +{dy} on {shifted} chars).")


def main() -> None:
    parser = argparse.ArgumentParser(description="Korean Patch bitmap font post-processor")
    parser.add_argument("--check", action="store_true", help="Only validate fonts without modifying")
    parser.add_argument("--only-gradient", action="store_true", help="Only apply gold gradient to goldFont")
    parser.add_argument("--emotes-only", action="store_true", help="Only add/update emote placeholder glyphs (30, 127)")
    parser.add_argument("--chat-cursor", action="store_true", help="Only match chatFont '|' (id=124) to vanilla GD")
    parser.add_argument("--gold-lineheight", action="store_true", help="Only normalize goldFont lineHeight to 104")
    parser.add_argument("--gold-gradient", action="store_true", help="Apply #ffa00a -> #ffe64a gradient to goldFont")
    parser.add_argument("--offset", type=int, nargs="*", default=[0], help="Shift xoffset/yoffset (+N or X Y)")
    parser.add_argument("--fonts", nargs="+", default=["bigFont", "goldFont"], help="Fonts to process")
    args = parser.parse_args()

    if args.check:
        validate_all()
        return

    if args.only_gradient:
        apply_gold_gradient("goldFont")
        validate_all()
        return

    if args.emotes_only:
        for name in ("bigFont", "chatFont"):
            ensure_emote_placeholders(name)
        validate_all()
        return

    if args.chat_cursor:
        ensure_chat_cursor_glyph()
        validate_all()
        return

    if args.gold_lineheight:
        ensure_gold_line_height()
        validate_all()
        return

    dx = args.offset[0] if len(args.offset) >= 1 else 0
    dy = args.offset[1] if len(args.offset) >= 2 else dx

    if args.gold_gradient and "goldFont" in args.fonts:
        apply_gold_gradient("goldFont")

    for name in args.fonts:
        match_hangul_to_uppercase(name)
        ensure_dot_glyphs(name)
        shift_offsets(name, dx, dy)
        ensure_emote_placeholders(name)
        if name == "chatFont":
            ensure_chat_cursor_glyph()
        if name == "goldFont":
            ensure_gold_line_height()

    validate_all()


if __name__ == "__main__":
    main()
