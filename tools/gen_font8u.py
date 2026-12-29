#!/usr/bin/env python3
"""Build the 8x8 Unicode font: FONT8U.WEBP (the glyph atlas) + FONT8U.JSON (the
characters in it).

The game's original 8x8 text (PrintText8x8) is drawn from the ASCII cells of
the font sheet. Translated 8x8 text (a locale's OPTIONS lines) goes through
PrintText8x8U instead (src/game/Font8U.cpp), which draws any character this
font has. Every glyph is in the style of that sheet (FONTUS.TIM): one-pixel
strokes, their diagonals and corners softened with the sheet's greys. Sources,
in fonts/font8u/ (see the README there):

  fontus_style.txt    the drawn glyphs: ASCII (the sheet's own cells), Latin,
                      Greek, Cyrillic, punctuation, arrows. Accented letters
                      are composed from it, box drawing is generated
  misaki_gothic.bdf   Misaki Gothic: kana, CJK punctuation, softened here
  unscii-8.hex        public domain: blocks and geometric shapes, softened
                      here; also decides which characters are covered

FONT8U.WEBP  square cells, `columns` to a row, read left to right, top to
             bottom; white and grey glyphs on transparency (the game takes the
             alpha as coverage and the brightness as a shade of the 8x8
             sheet's colour, tinted by the colour byte). Any cell size: the cell is the image width /
             columns, so an HD version is the same layout drawn bigger.
FONT8U.JSON  {"columns": 32, "rows": ["...", ...]}: each row string holds the
             characters of that row of cells, in order.

Both are UTF-8 / lossless and meant to be edited: draw a glyph in a free cell,
add its character to the row. The launcher carries them
(core/Font8UGlyphs.inc) and writes <BIO>/Data/FONT8U.WEBP + FONT8U.JSON on every
PC run; a locale's data/font8u.webp + data/font8u.json replace them.

  python tools/gen_font8u.py            write core/Font8UGlyphs.inc
  python tools/gen_font8u.py --out DIR  also write FONT8U.WEBP / FONT8U.JSON
  python tools/gen_font8u.py --check    exit 1 when the .inc is stale
  python tools/gen_font8u.py --sheet FONTUS.TIM
                                        compare the ASCII glyphs with the sheet
"""
import io
import json
import math
import os
import re
import struct
import sys
import unicodedata

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'fonts', 'font8u')
INC = os.path.join(ROOT, 'src', 'core', 'Font8UGlyphs.inc')
COLUMNS = 32

# What the font covers: (first, last, source) - "unscii" first, then Misaki
# for whatever unscii lacks in the range; "misaki" takes Misaki first (its
# kana and full-width forms are drawn for the 8x8 grid; unscii has none).
RANGES = [
    (0x0021, 0x007E, 'unscii'),   # ASCII (no space: a blank cell is not drawn)
    (0x00A1, 0x00FF, 'unscii'),   # Latin-1
    (0x0100, 0x017F, 'unscii'),   # Latin Extended-A
    (0x0180, 0x024F, 'unscii'),   # Latin Extended-B (what unscii has)
    (0x0370, 0x03FF, 'unscii'),   # Greek
    (0x0400, 0x04FF, 'unscii'),   # Cyrillic
    (0x2010, 0x205E, 'unscii'),   # general punctuation
    (0x20A0, 0x20BF, 'unscii'),   # currency
    (0x2100, 0x214F, 'unscii'),   # letterlike (No, TM)
    (0x2190, 0x21FF, 'unscii'),   # arrows
    (0x2500, 0x259F, 'unscii'),   # box drawing, blocks
    (0x25A0, 0x25FF, 'unscii'),   # geometric shapes
    (0x3001, 0x303F, 'misaki'),   # CJK punctuation (no ideographic space)
    (0x3040, 0x309F, 'misaki'),   # hiragana
    (0x30A0, 0x30FF, 'misaki'),   # katakana
    (0xFF01, 0xFF60, 'misaki'),   # full-width forms
    (0xFF61, 0xFF9F, 'misaki'),   # half-width katakana
]


def load_unscii(path):
    glyphs = {}
    for line in open(path, encoding='ascii'):
        line = line.strip()
        if ':' not in line:
            continue
        cp, hexrows = line.split(':', 1)
        if len(hexrows) != 16:      # 32 digits = a 16-wide glyph; not 8x8
            continue
        glyphs[int(cp, 16)] = bytes.fromhex(hexrows)
    return glyphs


def load_bdf(path):
    """8x8 cells from a BDF whose box is 8x8 (Misaki: 6 up, 2 down)."""
    glyphs = {}
    ascent = 6
    cp = bbx = rows = None
    for raw in open(path, encoding='latin-1'):
        line = raw.strip()
        if line.startswith('FONT_ASCENT'):
            ascent = int(line.split()[1])
        elif line.startswith('ENCODING'):
            cp = int(line.split()[1])
        elif line.startswith('BBX'):
            bbx = [int(v) for v in line.split()[1:5]]
        elif line == 'BITMAP':
            rows = []
        elif line == 'ENDCHAR':
            if cp is not None and cp >= 0 and bbx is not None and rows is not None:
                w, h, xoff, yoff = bbx
                cell = [0] * 8
                top = ascent - (yoff + h)
                for i, r in enumerate(rows):
                    y = top + i
                    if not 0 <= y < 8:
                        continue
                    bits = int(r, 16)
                    width = len(r) * 4
                    bits = bits >> (width - 8) if width >= 8 else bits << (8 - width)
                    cell[y] = (bits >> xoff) & 0xFF if xoff >= 0 else (bits << -xoff) & 0xFF
                glyphs[cp] = bytes(cell)
            cp = bbx = rows = None
        elif rows is not None:
            rows.append(line)
    return glyphs


# ---------------------------------------------------------------------------
# The style of FONTUS.TIM's 8x8 cells. A glyph is 8 rows of 8 palette indices:
# 0 clear, 1 the full stroke, 2-5 its greys. SHADE is each index's brightness
# relative to index 1 (the red of the sheet's CLUT: 27, 25, 21, 17, 14 of 31).
# ---------------------------------------------------------------------------
SHADE = {1: 255, 2: 236, 3: 198, 4: 161, 5: 132}
SOFT = 4


def parse_rows(text):
    rows = text.split('/')
    if len(rows) > 8 or any(len(r) > 8 or r.strip('.12345') for r in rows):
        raise ValueError('bad glyph: ' + text)
    rows += [''] * (8 - len(rows))
    return [[0 if c == '.' else int(c) for c in r.ljust(8, '.')] for r in rows]


def flip(g, x, y):
    """Mirror about column 4 and / or row 3, the centre of the sheet's capitals."""
    out = [[0] * 8 for _ in range(8)]
    for r in range(8):
        for c in range(8):
            if g[r][c]:
                rr, cc = 6 - r if y else r, 8 - c if x else c
                if not (0 <= rr < 8 and 0 <= cc < 8):
                    raise ValueError('a mirrored glyph leaves its cell')
                out[rr][cc] = g[r][c]
    return out


def load_drawn(path):
    """fontus_style.txt: {name: glyph}; a name is a character or "A5" / "A4"."""
    glyphs = {}
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\r\n')
        if not line or line.startswith('#'):
            continue
        try:
            words = [chr(int(w[2:], 16)) if re.fullmatch('U\\+[0-9A-F]{4}', w) else w
                     for w in line.split(' ')]
            if words[0] in glyphs:
                raise ValueError('drawn twice: ' + words[0])
            if words[1].startswith('=') and len(words) == 3:
                op = words[1]
                glyphs[words[0]] = flip(glyphs[words[2]], op in ('=flipx', '=rot'),
                                        op in ('=flipy', '=rot'))
            else:
                glyphs[words[0]] = parse_rows(words[1])
        except (ValueError, KeyError, IndexError) as e:
            raise SystemExit('%s:%d: %r' % (path, number, e))
    return glyphs


# Accents above: two rows, the second only grey where it would touch the letter.
ABOVE = {
    0x0300: '..11/...44',         # grave
    0x0301: '....11/...44',       # acute
    0x0302: '...11/..4..4',       # circumflex
    0x0303: '..11.1/.4..1',       # tilde
    0x0304: '..1111',             # macron
    0x0306: '..1..1/...44',       # breve
    0x0307: '...11',              # dot
    0x0308: '..1..1',             # diaeresis
    0x030A: '...11/...11',        # ring
    0x030B: '...1..1/..4..4',     # double acute
    0x030C: '..4..4/...11',       # caron
    0x030F: '.1..1/..4..4',       # double grave
    0x0311: '..4114/..1..1',      # inverted breve
}
# The upper / lower accent of a stacked pair, one row each.
STACK = {0x0300: '..11', 0x0301: '....11', 0x0304: '..1111', 0x0307: '...11',
         0x0303: '..11.1', 0x0308: '..1..1', 0x030A: '...11', 0x030C: '..4114'}
# Below the letter, on the descender row.
BELOW = {0x0327: '...41', 0x0328: '....14', 0x0326: '...14'}
DOTLESS = {'i': '\u0131', 'j': '\u0237', '\u0456': '\u0131', '\u0458': '\u0237'}


def ink_centre(g, rows):
    cols = [c for r in rows for c in range(8) if g[r][c]]
    return (min(cols) + max(cols)) / 2.0


def put(g, mark, top, centre):
    """Lay an accent over the glyph, centred on `centre`, kept in the cell."""
    m = parse_rows(mark)
    cols = [c for r in m for c in range(8) if r[c]]
    shift = int(math.floor(centre - (min(cols) + max(cols)) / 2.0 + 0.5))
    shift = max(-min(cols), min(7 - max(cols), shift))
    for r in range(8):
        for c in range(8):
            if m[r][c]:
                g[top + r][c + shift] = m[r][c]


def compose(cp, drawn):
    """Base letter + accents, from the character's canonical decomposition."""
    parts = unicodedata.normalize('NFD', chr(cp))
    if len(parts) < 2:
        return None
    base, marks = parts[0], [ord(c) for c in parts[1:]]
    if base == 'g' and marks == [0x0327]:
        marks = [0x0301]                 # g with cedilla has its comma above
    if 0x0370 <= ord(base) < 0x0400 and base.isupper() and marks == [0x0301]:
        g = [list(r) for r in drawn[base]]
        g[0][0], g[1][0] = 1, SOFT       # a capital's tonos stands before it
        return g
    above = [m for m in marks if m in ABOVE]
    below = [m for m in marks if m in BELOW]
    if len(above) + len(below) != len(marks) or len(above) > 2:
        return None
    name = base
    if above:
        name = DOTLESS.get(base, base)
        look = CONFUSABLE.get(name, name)
        if len(above) == 2:
            name = look + '4'
        elif look in STEMS and '/' in ABOVE[above[0]]:
            name = look + '4'            # a two-row accent would join the stem
        elif look + '5' in drawn:
            name = look + '5'
    if name not in drawn:
        return None
    g = [list(r) for r in drawn[name]]
    if above and any(g[0] + g[1]):
        return None                      # no room: needs an "x5" form
    centre = ink_centre(g, range(2, 7))
    if len(above) == 1:
        mark = ABOVE[above[0]]
        put(g, mark.split('/')[0] if base == 'l' else mark, 0, centre)
    elif above:
        put(g, STACK[above[1]], 0, centre)
        put(g, STACK[above[0]], 1, centre)
    for m in below:
        put(g, BELOW[m], 7, ink_centre(g, [6]) if m != 0x0328 else 5.0)
    return g


STEMS = ('\u0131', '\u03B9', 'I')

# Greek and Cyrillic letters that share a Latin letter's lowered form.
CONFUSABLE = {'\u0399': 'I', '\u03A5': 'Y', '\u0410': 'A', '\u0415': 'E',
              '\u041E': 'O', '\u0406': 'I', '\u0443': 'y'}


# Box drawing: the arms (weight: 1 light, 2 heavy, 3 double) from the
# character's Unicode name, crossing at column 3 / row 3.
WEIGHT = {'LIGHT': 1, 'SINGLE': 1, 'HEAVY': 2, 'DOUBLE': 3}
ARMS = {'UP': 'U', 'DOWN': 'D', 'LEFT': 'L', 'RIGHT': 'R', 'HORIZONTAL': 'LR', 'VERTICAL': 'UD'}


def box(cp):
    words = unicodedata.name(chr(cp), '').split()
    if words[:2] != ['BOX', 'DRAWINGS'] or 'DIAGONAL' in words:
        return None
    words = words[2:]
    g = [[0] * 8 for _ in range(8)]
    if 'DASH' in words:                  # "LIGHT TRIPLE DASH HORIZONTAL"
        on = {'DOUBLE': '111.111.', 'TRIPLE': '11.11.1.', 'QUADRUPLE': '1.1.1.1.'}[words[1]]
        for i in range(8):
            for k in range(WEIGHT[words[0]]):
                if on[i] == '1':
                    if words[3] == 'HORIZONTAL':
                        g[3 + k][i] = 1
                    else:
                        g[i][3 + k] = 1
        return g
    if 'ARC' in words:
        right, down = 'RIGHT' in words, 'DOWN' in words
        for i in (range(5, 8) if right else range(0, 2)):
            g[3][i] = 1
        for i in (range(5, 8) if down else range(0, 2)):
            g[i][3] = 1
        g[3][4 if right else 2] = 1
        g[4 if down else 2][3] = 1
        g[3][3] = SOFT
        return g
    arms = {}
    parts = ' '.join(words).split(' AND ')
    single = [w for w in words if w in WEIGHT]
    for part in parts:
        own = [w for w in part.split() if w in WEIGHT]
        weight = WEIGHT[(own or single)[0]]
        for w in part.split():
            for arm in ARMS.get(w, ''):
                arms[arm] = weight
    pure = set(arms.values()) == {3}
    for arm, weight in arms.items():
        cross = [arms[a] for a in ('LR' if arm in 'UD' else 'UD') if a in arms]
        lines = {1: [3], 2: [3, 4], 3: [2, 3, 4] if pure else [2, 4]}[weight]
        back = arm in 'UL'
        # How far the arm runs: to the crossing, or to a double line it meets.
        near, far = (2, 4) if back else (4, 2)
        end = 3
        if pure:
            end = far
        elif 3 in cross:
            end = near if len(cross) == 2 else far
        elif 2 in cross or weight == 2:
            end = 4 if back else 3
        for i in (range(0, end + 1) if back else range(end, 8)):
            for k in lines:
                if arm in 'UD':
                    g[i][k] = 1
                else:
                    g[k][i] = 1
    if pure:                             # hollow the three-wide bands
        for arm in arms:
            for i in (range(0, 4) if arm in 'UL' else range(3, 8)):
                if arm in 'UD':
                    g[i][3] = 0
                else:
                    g[3][i] = 0
    return g


def soften(bits):
    """A 1-bit 8x8 glyph with the sheet's greys: where a stroke steps
    diagonally, the pixel under its upper end; round a corner, the outside."""
    on = [[bool(bits[y] & (0x80 >> x)) for x in range(8)] for y in range(8)]

    def lit(x, y):
        return 0 <= x < 8 and 0 <= y < 8 and on[y][x]

    def closed(x, y):                    # would fill the eye of a small loop
        return lit(x - 1, y) + lit(x + 1, y) + lit(x, y - 1) + lit(x, y + 1) > 2

    g = [[int(v) for v in row] for row in on]
    for y in range(7):
        for x in range(8):
            for d in (-1, 1):
                if not (lit(x, y) and lit(x + d, y + 1)) or lit(x + d, y) or lit(x, y + 1):
                    continue
                inner, outer = (x, y + 1), (x + d, y)
                if lit(x + d, y + 2) and lit(x - d, y) and not lit(x - d, y + 2):
                    inner, outer = outer, inner      # an upper round corner
                for px, py in (inner, outer):
                    if not closed(px, py):
                        g[py][px] = SOFT
                        break
    return g


def build_glyphs():
    drawn = load_drawn(os.path.join(SRC, 'fontus_style.txt'))
    unscii = load_unscii(os.path.join(SRC, 'unscii-8.hex'))
    misaki = load_bdf(os.path.join(SRC, 'misaki_gothic.bdf'))
    out, left = {}, []
    for first, last, pref in RANGES:
        order = (unscii, misaki) if pref == 'unscii' else (misaki, unscii)
        for cp in range(first, last + 1):
            bits = next((src[cp] for src in order if cp in src and any(src[cp])), None)
            if bits is None:             # the sources also say what is covered
                continue
            if 0xFF01 <= cp <= 0xFF5E:   # a full-width form is its ASCII glyph
                out[cp] = drawn[chr(cp - 0xFEE0)]
                continue
            g = drawn.get(chr(cp)) or compose(cp, drawn) or box(cp)
            if g is None:
                if cp < 0x2500:          # everything up to the arrows is drawn
                    left.append(cp)
                if 0x2580 <= cp <= 0x259F:   # blocks and their dithers stay
                    g = [[int(bool(b & (0x80 >> x))) for x in range(8)] for b in bits]
                else:
                    g = soften(bits)
            out[cp] = g
    if left:
        raise SystemExit('not drawn in fontus_style.txt: '
                         + ' '.join('U+%04X' % c for c in left))
    return out


def check_sheet(path):
    """Compare the ASCII glyphs with a FONTUS.TIM's 8x8 cells, pixel by pixel."""
    data = open(path, 'rb').read()
    off = 8 + (struct.unpack_from('<I', data, 8)[0] if data[4] & 8 else 0)
    stride = struct.unpack_from('<H', data, off + 8)[0] * 2
    drawn = load_drawn(os.path.join(SRC, 'fontus_style.txt'))
    bad = []
    for ch in range(0x21, 0x7F):
        if ch == 0x60:                   # blank in the sheet
            continue
        cell = [[(data[off + 12 + ((ch - 32) // 32 * 8 + y) * stride + (ch % 32 * 8 + x) // 2]
                  >> (4 * (x & 1))) & 15 for x in range(8)] for y in range(8)]
        if drawn[{0x40: '\u00A9', 0x5C: '\u00A5'}.get(ch, chr(ch))] != cell:
            bad.append(chr(ch))
    print('%s: %s' % (path, 'differs in ' + ' '.join(bad) if bad else 'all 8x8 cells match'))
    return 1 if bad else 0


def build():
    out = build_glyphs()
    cps = sorted(out)

    rows_n = (len(cps) + COLUMNS - 1) // COLUMNS
    img = Image.new('RGBA', (COLUMNS * 8, rows_n * 8), (255, 255, 255, 0))
    px = img.load()
    for i, cp in enumerate(cps):
        ox, oy = (i % COLUMNS) * 8, (i // COLUMNS) * 8
        for y in range(8):
            for x in range(8):
                if out[cp][y][x]:
                    v = SHADE[out[cp][y][x]]
                    px[ox + x, oy + y] = (v, v, v, 255)
    buf = io.BytesIO()
    img.save(buf, 'WEBP', lossless=True, quality=100, method=6, exact=True)
    webp = buf.getvalue()

    rows = [''.join(chr(c) for c in cps[r * COLUMNS:(r + 1) * COLUMNS]) for r in range(rows_n)]
    lines = ['{', '  "columns": %d,' % COLUMNS, '  "rows": [']
    for r, text in enumerate(rows):
        lines.append('    ' + json.dumps(text, ensure_ascii=False) + (',' if r + 1 < rows_n else ''))
    lines += ['  ]', '}', '']
    js = '\n'.join(lines).encode('utf-8')
    return webp, js, len(cps)


def c_bytes(name, data):
    out = ['static const unsigned char %s[] = {' % name]
    for i in range(0, len(data), 16):
        out.append('    ' + ', '.join('0x%02X' % b for b in data[i:i + 16]) + ',')
    out.append('};')
    return out


def inc_text(webp, js, count):
    lines = ['// Generated by tools/gen_font8u.py - do not edit. %d glyphs:' % count,
             '// FONT8U.WEBP (%d bytes) and FONT8U.JSON (%d bytes).' % (len(webp), len(js)),
             '// Glyphs in the style of FONTUS.TIM (fonts/font8u/fontus_style.txt); shapes',
             '// from unscii-8 (public domain), kana from Misaki Gothic (free licence,',
             '// fonts/font8u/misaki_LICENSE.txt).']
    lines += c_bytes('kFont8UWebp', webp)
    lines += c_bytes('kFont8UJson', js)
    return '\n'.join(lines) + '\n'


def main():
    if '--sheet' in sys.argv:
        return check_sheet(sys.argv[sys.argv.index('--sheet') + 1])
    webp, js, count = build()
    text = inc_text(webp, js, count)
    if '--check' in sys.argv:
        current = open(INC, encoding='ascii').read() if os.path.exists(INC) else ''
        if current != text:
            print('%s is stale: run tools/gen_font8u.py' % INC)
            return 1
        print('%s is current (%d glyphs)' % (INC, count))
        return 0
    with open(INC, 'w', encoding='ascii', newline='\n') as f:
        f.write(text)
    print('%d glyphs: FONT8U.WEBP %d bytes, FONT8U.JSON %d bytes -> %s'
          % (count, len(webp), len(js), INC))
    if '--out' in sys.argv:
        out = sys.argv[sys.argv.index('--out') + 1]
        os.makedirs(out, exist_ok=True)
        open(os.path.join(out, 'FONT8U.WEBP'), 'wb').write(webp)
        open(os.path.join(out, 'FONT8U.JSON'), 'wb').write(js)
        print('FONT8U.WEBP / FONT8U.JSON -> ' + out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
