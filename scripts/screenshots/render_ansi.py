#!/usr/bin/env python3
"""
render_ansi.py -- Render a `tmux capture-pane -e -p` dump to a crisp PNG.

Draws a dark terminal window (title bar + traffic-light dots) with a
monospace font at 2x scale. Only SGR escape sequences are interpreted,
which is all tmux emits for a captured pane.

Usage:
    python3 render_ansi.py <input.ansi> <output.png> [--title TEXT]
                           [--cols N] [--font PATH] [--scale N]

Requires Pillow (pip install pillow) and a monospace TTF font
(DejaVu Sans Mono is used by default).
"""
import argparse
import re
import sys

from PIL import Image, ImageDraw, ImageFont

# GitHub-dark-like palette
BG = (13, 17, 23)
FG = (201, 209, 217)
TITLE_BG = (22, 27, 34)
TITLE_FG = (139, 148, 158)
BORDER = (48, 54, 61)
ANSI16 = [
    (72, 79, 88), (255, 123, 114), (63, 185, 80), (210, 153, 34),
    (88, 166, 255), (188, 140, 255), (57, 197, 207), (177, 186, 196),
    (110, 118, 129), (255, 161, 152), (86, 211, 100), (227, 179, 65),
    (121, 192, 255), (210, 168, 255), (86, 212, 221), (240, 246, 252),
]
SELECT_BG = (31, 111, 235)   # reverse-video rows render as a blue highlight
SELECT_FG = (255, 255, 255)

DEFAULT_FONTS = [
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    "/Library/Fonts/Menlo.ttc",
    "C:/Windows/Fonts/consola.ttf",
]
SGR_RE = re.compile(r"\x1b\[([0-9;]*)m")
OTHER_ESC_RE = re.compile(r"\x1b(\[[0-9;?]*[A-Za-z]|\][^\x07]*\x07|[()][A-Z0-9])")


def xterm256(n):
    if n < 16:
        return ANSI16[n]
    if n < 232:
        n -= 16
        steps = [0, 95, 135, 175, 215, 255]
        return (steps[n // 36], steps[(n // 6) % 6], steps[n % 6])
    v = 8 + (n - 232) * 10
    return (v, v, v)


class Style:
    def __init__(self):
        self.reset()

    def reset(self):
        self.fg = None
        self.bg = None
        self.bold = False
        self.reverse = False

    def copy(self):
        s = Style()
        s.fg, s.bg, s.bold, s.reverse = self.fg, self.bg, self.bold, self.reverse
        return s

    def apply(self, params):
        codes = [int(p) if p else 0 for p in params.split(";")] if params else [0]
        i = 0
        while i < len(codes):
            c = codes[i]
            if c == 0:
                self.reset()
            elif c == 1:
                self.bold = True
            elif c == 22:
                self.bold = False
            elif c == 7:
                self.reverse = True
            elif c == 27:
                self.reverse = False
            elif 30 <= c <= 37:
                self.fg = ANSI16[c - 30]
            elif 90 <= c <= 97:
                self.fg = ANSI16[c - 90 + 8]
            elif c == 39:
                self.fg = None
            elif 40 <= c <= 47:
                self.bg = ANSI16[c - 40]
            elif 100 <= c <= 107:
                self.bg = ANSI16[c - 100 + 8]
            elif c == 49:
                self.bg = None
            elif c in (38, 48) and i + 1 < len(codes):
                if codes[i + 1] == 5 and i + 2 < len(codes):
                    col = xterm256(codes[i + 2])
                    i += 2
                elif codes[i + 1] == 2 and i + 4 < len(codes):
                    col = tuple(codes[i + 2:i + 5])
                    i += 4
                else:
                    col = None
                if c == 38:
                    self.fg = col
                else:
                    self.bg = col
                i += 1
            i += 1


def parse(text):
    """Return a list of rows; each row is a list of (char, Style)."""
    rows = []
    style = Style()
    for raw in text.split("\n"):
        row = []
        pos = 0
        for m in SGR_RE.finditer(raw):
            chunk = OTHER_ESC_RE.sub("", raw[pos:m.start()])
            row.extend((ch, style.copy()) for ch in chunk)
            style.apply(m.group(1))
            pos = m.end()
        chunk = OTHER_ESC_RE.sub("", raw[pos:])
        row.extend((ch, style.copy()) for ch in chunk)
        rows.append(row)
    # Trim trailing blank rows
    while rows and all(ch == " " for ch, _ in rows[-1]):
        rows.pop()
    return rows


def render(rows, out_path, title, cols, font_path, scale):
    font_size = 15 * scale
    font = ImageFont.truetype(font_path, font_size)
    bold_font = font
    for cand in (font_path.replace("Mono.ttf", "Mono-Bold.ttf"),):
        try:
            bold_font = ImageFont.truetype(cand, font_size)
        except OSError:
            pass
    cell_w = round(font.getlength("M"))
    asc, desc = font.getmetrics()
    cell_h = round((asc + desc) * 1.18)

    if cols is None:
        cols = max((len(r) for r in rows), default=80)
    pad_x, pad_y = 22 * scale, 18 * scale
    bar_h = 34 * scale
    radius = 10 * scale
    width = pad_x * 2 + cols * cell_w
    height = bar_h + pad_y * 2 + max(len(rows), 1) * cell_h

    img = Image.new("RGB", (width, height), BG)
    d = ImageDraw.Draw(img)
    # Window frame and title bar
    d.rounded_rectangle([0, 0, width - 1, height - 1], radius=radius, fill=BG, outline=BORDER, width=scale)
    d.rounded_rectangle([0, 0, width - 1, bar_h + radius], radius=radius, fill=TITLE_BG)
    d.rectangle([0, bar_h, width - 1, bar_h + radius], fill=BG)
    d.line([0, bar_h, width, bar_h], fill=BORDER, width=scale)
    for i, col in enumerate([(255, 95, 86), (255, 189, 46), (39, 201, 63)]):
        cx = 20 * scale + i * 20 * scale
        cy = bar_h // 2
        r = 6 * scale
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)
    if title:
        tf = ImageFont.truetype(font_path, 13 * scale)
        tw = tf.getlength(title)
        d.text(((width - tw) / 2, (bar_h - 13 * scale) / 2 - scale), title, font=tf, fill=TITLE_FG)

    y0 = bar_h + pad_y
    for r, row in enumerate(rows):
        y = y0 + r * cell_h
        for c, (ch, st) in enumerate(row[:cols]):
            x = pad_x + c * cell_w
            fg = st.fg or FG
            bg = st.bg
            if st.reverse:
                fg, bg = SELECT_FG, SELECT_BG
            if bg:
                d.rectangle([x, y, x + cell_w, y + cell_h], fill=bg)
            if ch != " ":
                f = bold_font if st.bold else font
                d.text((x, y + (cell_h - (asc + desc)) / 2), ch, font=f, fill=fg)
    img.save(out_path, optimize=True)
    return img.size


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--title", default="")
    ap.add_argument("--cols", type=int, default=None)
    ap.add_argument("--font", default=None)
    ap.add_argument("--scale", type=int, default=2)
    a = ap.parse_args()
    font = a.font
    if not font:
        import os
        font = next((f for f in DEFAULT_FONTS if os.path.exists(f)), None)
        if not font:
            sys.exit("render_ansi.py: no monospace font found; pass --font")
    with open(a.input, encoding="utf-8", errors="replace") as fh:
        rows = parse(fh.read())
    size = render(rows, a.output, a.title, a.cols, font, a.scale)
    print(f"wrote {a.output} {size[0]}x{size[1]}")


if __name__ == "__main__":
    main()
