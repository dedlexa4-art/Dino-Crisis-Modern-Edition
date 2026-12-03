#!/usr/bin/env python3
"""texpack_check.py - a review of an HD texture pack for Dino Crisis ME (01.12.2026).

The game (gpu_vk_raster.cpp TEXREP) reads <pack>\\textures\\index.txt, a line a texture:
    tp cx cy u0 v0 u1 v1 key path
tp (hex) - the texture page and its colour mode; cx cy - where its palette lies; u0..u1, v0..v1 - the window on the page,
both ends in; key (hex) - the content of the window and its palette; path - the PNG, under textures\\. The PNG is stretched
over the window, its alpha keeps a texel at 0.5 and more. A line that does not read as those fields the game skips without
a word, and nothing tells how well a picture fits the game. This tool says it:

  errors      lines the game skips, PNGs that are missing or do not decode, a PNG smaller than its window
  scale       the PNG against its window: a whole factor, the same across and down, the same as most of the pack, at most
              2048 a side (a bigger one the game halves to fit the video memory)
  alpha       soft alpha (a soft edge moves where the game cuts at 0.5); with the originals - texels the game shows that
              the PNG cuts away, and the other way round
  colour      with the originals - the PNG averaged back to the size of its window against the game's texels: deltaE*ab
              (mean, 95th percentile) and the shift of lightness and tint, so a picture that drifted from the game shows
  duplicates  the same key - the same texture of the game - drawn by different pictures: the same wall, different rooms
  coverage    with the originals - exported textures no line of the pack replaces yet
  maps        name_n.png (normal map) and name_e.png (glow map) beside a picture: they decode, over the same place,
              a normal map looks like one (mostly 128,128,255)
  screens     screens\\index.txt (width height key path): the PNG is there, decodes, keeps the screen's proportions

    python texpack_check.py PACK [PACK ...] [--originals DIR] [--csv FILE] [--all] [--strict]

PACK - a folder with textures\\index.txt and / or screens\\index.txt (the game's mods folder, a package in it,
data\\mods_view), an index.txt itself, or a mods folder whose packages (subfolders with mod.json) are checked one by one.
--originals - the textures exported from the game: texdump\\textures, which the game writes itself (Modern Options >
Graphics > Experimental > Export Game Textures), or source\\textures of Dino Crisis ME Studio. A PNG of the pack is matched to its original by
the same path under that folder, else by the same file name where it is unique. Pillow is used when it
is installed (pip install pillow - many times faster), else the PNGs are decoded here. Exit code 1 on errors (--strict:
on warnings too).
"""

import argparse
import csv
import hashlib
import os
import struct
import sys
import zlib
from itertools import accumulate

try:
    from PIL import Image          # optional - only faster
except ImportError:
    Image = None

MAX_SIDE = 2048                    # a picture over this a side the game may halve (VRAM budget, trep_halve)
SOFT_ALPHA = 0.02                  # share of soft-alpha pixels worth a word
ALPHA_MISS = 0.005                 # share of texels whose keeping differs from the game's
DE_MEAN, DE_P95 = 3.0, 10.0        # deltaE*ab: mean and 95th percentile past which a picture drifted
SHIFT = 3.0                        # L*, a*, b*: a mean shift worth a word

# ---------------------------------------------------------------------------------------------------- reading PNG ----

PNG_SIG = b'\x89PNG\r\n\x1a\n'
_AND255 = (255).__and__
_MASKS = {}


def _masks(n):
    m = _MASKS.get(n)
    if m is None:
        m = _MASKS[n] = (int.from_bytes(b'\x7f' * n, 'little'), int.from_bytes(b'\x80' * n, 'little'))
    return m


def _unfilter(raw, h, stride, bpp):
    """the rows of the image from the inflated data: each row is filtered against the row before it"""
    rows, prior, pos = [], bytes(stride), 0
    for _ in range(h):
        if pos + 1 + stride > len(raw):
            raise ValueError('the image data is cut short')
        ft, row = raw[pos], raw[pos + 1:pos + 1 + stride]
        pos += 1 + stride
        if ft == 0:
            cur = bytes(row)
        elif ft == 1:                                   # Sub: running sums along each byte of a pixel
            out = bytearray(stride)
            for c in range(bpp):
                out[c::bpp] = bytes(map(_AND255, accumulate(row[c::bpp])))
            cur = bytes(out)
        elif ft == 2:                                   # Up: sums byte by byte, the whole row at once (no carries)
            m7, m8 = _masks(stride)
            a, b = int.from_bytes(row, 'little'), int.from_bytes(prior, 'little')
            cur = (((a & m7) + (b & m7)) ^ ((a ^ b) & m8)).to_bytes(stride, 'little')
        elif ft == 3:                                   # Average
            out = bytearray(row)
            for i in range(min(bpp, stride)):
                out[i] = (out[i] + (prior[i] >> 1)) & 255
            for i in range(bpp, stride):
                out[i] = (out[i] + ((out[i - bpp] + prior[i]) >> 1)) & 255
            cur = bytes(out)
        elif ft == 4:                                   # Paeth
            out = bytearray(row)
            for i in range(min(bpp, stride)):
                out[i] = (out[i] + prior[i]) & 255     # no left neighbour: the predictor is the byte above
            for i in range(bpp, stride):
                a, b, c = out[i - bpp], prior[i], prior[i - bpp]
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                out[i] = (out[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
            cur = bytes(out)
        else:
            raise ValueError('unknown PNG filter %d' % ft)
        rows.append(cur)
        prior = cur
    return rows


def _unpack_bits(row, depth, w):
    """samples of 1, 2 or 4 bits - one byte each"""
    per, mask = 8 // depth, (1 << depth) - 1
    return bytes((row[x // per] >> (8 - depth * (x % per + 1))) & mask for x in range(w))


def _png_pure(data):
    if data[:8] != PNG_SIG:
        raise ValueError('not a PNG')
    pos, ihdr, plte, trns, idat = 8, None, None, None, []
    while pos + 8 <= len(data):
        n, typ = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if typ == b'IHDR':
            ihdr = struct.unpack('>IIBBBBB', body[:13])
        elif typ == b'PLTE':
            plte = body
        elif typ == b'tRNS':
            trns = body
        elif typ == b'IDAT':
            idat.append(body)
        elif typ == b'IEND':
            break
    if not ihdr:
        raise ValueError('no IHDR')
    w, h, depth, ctype, _, _, interlace = ihdr
    if interlace:
        raise ValueError('an interlaced PNG - this tool reads plain ones only (the game reads both; or install Pillow)')
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ctype)
    if ch is None or depth not in (1, 2, 4, 8, 16) or (ctype in (2, 4, 6) and depth < 8) or (ctype == 3 and depth > 8):
        raise ValueError('an unusual PNG (colour type %d, %d bits)' % (ctype, depth))
    stride = (w * ch * depth + 7) // 8
    rows = _unfilter(zlib.decompress(b''.join(idat)), h, stride, max(1, ch * depth // 8))
    if ctype == 3:
        if plte is None:
            raise ValueError('a palette PNG without its palette')
        n = len(plte) // 3
        lut = [bytes(plte[i * 3 + k] if i < n else 0 for i in range(256)) for k in range(3)]
        lut.append(bytes(trns[i] if trns and i < len(trns) else 255 for i in range(256)))
    key = None                                          # tRNS of a grey or RGB image: this colour is transparent
    if trns and ctype in (0, 2) and depth == 8:
        key = bytes(trns[1::2][:1 if ctype == 0 else 3])
    out = []
    for row in rows:
        if depth == 16:
            row = row[0::2]                             # the high byte of each sample
        elif depth < 8:
            row = _unpack_bits(row, depth, w)
            if ctype == 0:
                row = bytes(v * 255 // ((1 << depth) - 1) for v in row)
        px = bytearray(w * 4)
        if ctype == 6:
            px[:] = row
        elif ctype == 2:
            px[0::4], px[1::4], px[2::4], px[3::4] = row[0::3], row[1::3], row[2::3], b'\xff' * w
        elif ctype == 4:
            px[0::4] = px[1::4] = px[2::4] = row[0::2]
            px[3::4] = row[1::2]
        elif ctype == 0:
            px[0::4] = px[1::4] = px[2::4] = row
            px[3::4] = b'\xff' * w
        else:
            for k in range(4):
                px[k::4] = row.translate(lut[k])
        if key is not None:
            step = len(key)
            for x in range(w):
                if row[x * step:x * step + step] == key:
                    px[x * 4 + 3] = 0
        out.append(bytes(px))
    return w, h, out


def read_png(path):
    """(width, height, rows of RGBA bytes)"""
    if Image is not None:
        with Image.open(path) as im:
            im = im.convert('RGBA')
            w, h = im.size
            data = im.tobytes()
        return w, h, [data[y * w * 4:(y + 1) * w * 4] for y in range(h)]
    with open(path, 'rb') as f:
        return _png_pure(f.read())


# -------------------------------------------------------------------------------------------------------- colour ----

def _lin(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def _f(t):
    return t ** (1.0 / 3.0) if t > 0.008856 else 7.787 * t + 16.0 / 116.0


def lab(r, g, b):
    """sRGB 0..255 -> CIELAB (D65)"""
    R, G, B = _lin(r), _lin(g), _lin(b)
    fx = _f((0.4124 * R + 0.3576 * G + 0.1805 * B) / 0.95047)
    fy = _f(0.2126 * R + 0.7152 * G + 0.0722 * B)
    fz = _f((0.0193 * R + 0.1192 * G + 0.9505 * B) / 1.08883)
    return 116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)


# ------------------------------------------------------------------------------------------------------ analysis ----

_KEEP = bytes(1 if v >= 128 else 0 for v in range(256))     # the game keeps a texel at alpha >= 0.5
_SOFT = bytes(1 if 0 < v < 255 else 0 for v in range(256))


def soft_share(rows):
    return sum(sum(r[3::4].translate(_SOFT)) for r in rows) / float(max(1, sum(len(r) for r in rows) // 4))


def blocks(rows, s, tw, th):
    """the PNG over the window's texels (s x s pixels each): pixels kept, the sum of their colour"""
    keep, sr, sg, sb = [0] * (tw * th), [0] * (tw * th), [0] * (tw * th), [0] * (tw * th)
    for y in range(th * s):
        row = rows[y]
        r, g, b, k = row[0::4], row[1::4], row[2::4], row[3::4].translate(_KEEP)
        base = (y // s) * tw
        for tx in range(tw):
            lo, hi = tx * s, tx * s + s
            n = sum(k[lo:hi])
            if not n:
                continue
            i = base + tx
            keep[i] += n
            if n == s:
                sr[i] += sum(r[lo:hi]); sg[i] += sum(g[lo:hi]); sb[i] += sum(b[lo:hi])
            else:
                for x in range(lo, hi):
                    if k[x]:
                        sr[i] += r[x]; sg[i] += g[x]; sb[i] += b[x]
    return keep, sr, sg, sb


def compare(orig, bl, s):
    """the game's texels against the PNG averaged back to them: alpha agreement and colour"""
    ow, oh, orows = orig
    keep, sr, sg, sb = bl
    half = s * s / 2.0
    has_alpha = any(min(r[3::4]) < 255 for r in orows)
    lost = extra = 0
    des, dl, da, db = [], 0.0, 0.0, 0.0
    for y in range(oh):
        row = orows[y]
        for x in range(ow):
            i = y * ow + x
            o_keep = row[x * 4 + 3] >= 128
            h_keep = keep[i] >= half
            if has_alpha and o_keep != h_keep:
                if o_keep:
                    lost += 1
                else:
                    extra += 1
            if o_keep and h_keep:
                n = float(keep[i])
                a = lab(row[x * 4], row[x * 4 + 1], row[x * 4 + 2])
                b = lab(sr[i] / n, sg[i] / n, sb[i] / n)
                des.append(((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2) ** 0.5)
                dl += b[0] - a[0]; da += b[1] - a[1]; db += b[2] - a[2]
    res = {'texels': ow * oh, 'alpha_compared': has_alpha, 'lost': lost, 'extra': extra}
    if des:
        des.sort()
        n = len(des)
        res.update(de_mean=sum(des) / n, de_p95=des[min(n - 1, int(n * 0.95))], de_max=des[-1],
                   dl=dl / n, da=da / n, db=db / n)
    return res


# ------------------------------------------------------------------------------------------------------- the pack ----

def parse_index(path):
    """lines of textures\\index.txt as the game reads them (sscanf "%x %u %u %d %d %d %d %llx %n" + the rest - the path)"""
    entries, bad = [], []
    with open(path, 'r', encoding='utf-8-sig', errors='replace') as f:
        for no, line in enumerate(f, 1):
            if not line.strip() or line[0] in '#\r\n':
                continue
            parts = line.split(None, 8)
            try:
                if len(parts) < 9:
                    raise ValueError
                tp = int(parts[0], 16)
                cx, cy = int(parts[1]), int(parts[2])
                u0, v0, u1, v1 = (int(t) for t in parts[3:7])
                key = int(parts[7], 16)
                if cx < 0 or cy < 0 or key < 0 or key >= 1 << 64:
                    raise ValueError
            except ValueError:
                bad.append((no, line.rstrip('\r\n')))
                continue
            rel = parts[8].rstrip('\r\n ').replace('/', '\\')
            entries.append({'line': no, 'tp': tp & 0x19F, 'cx': cx, 'cy': cy, 'u0': u0, 'v0': v0, 'u1': u1, 'v1': v1,
                            'key': key, 'rel': rel})
    return entries, bad


def parse_screens(path):
    """lines of screens\\index.txt: width height key path"""
    entries, bad = [], []
    with open(path, 'r', encoding='utf-8-sig', errors='replace') as f:
        for no, line in enumerate(f, 1):
            if not line.strip() or line[0] in '#\r\n':
                continue
            parts = line.split(None, 3)
            try:
                if len(parts) < 4:
                    raise ValueError
                w, h, key = int(parts[0]), int(parts[1]), int(parts[2], 16)
                if not (0 < w <= 1024 and 0 < h <= 512):
                    raise ValueError
            except ValueError:
                bad.append((no, line.rstrip('\r\n')))
                continue
            entries.append({'line': no, 'w': w, 'h': h, 'key': key, 'rel': parts[3].rstrip('\r\n ').replace('/', '\\')})
    return entries, bad


def packs_of(path):
    """(name, textures\\index.txt or None, screens\\index.txt or None) of each pack under path"""
    if os.path.isfile(path):
        if os.path.basename(os.path.dirname(os.path.abspath(path))).casefold() == 'screens':
            return [(path, None, path)]
        return [(path, path, None)]
    out = []
    tex, scr = os.path.join(path, 'textures', 'index.txt'), os.path.join(path, 'screens', 'index.txt')
    if os.path.isfile(tex) or os.path.isfile(scr):
        out.append((path, tex if os.path.isfile(tex) else None, scr if os.path.isfile(scr) else None))
    if os.path.isdir(path):
        for name in sorted(os.listdir(path), key=str.casefold):
            sub = os.path.join(path, name)
            if os.path.isdir(sub) and os.path.isfile(os.path.join(sub, 'mod.json')):
                out.extend(packs_of(sub))
    return out


def native(rel):
    return rel.replace('\\', os.sep)


class Originals:
    """the exported textures: by path under the folder, and by file name where it is unique"""

    def __init__(self, root):
        self.root, self.by_name, self.all, self.used = root, {}, set(), set()
        for d, _, files in os.walk(root):
            for name in files:
                if name.lower().endswith('.png'):
                    full = os.path.join(d, name)
                    self.all.add(full)
                    self.by_name.setdefault(name.casefold(), []).append(full)
        self.cache = {}

    def find(self, rel):
        full = os.path.join(self.root, native(rel))
        if os.path.isfile(full):
            return full
        hits = self.by_name.get(os.path.basename(native(rel)).casefold(), [])
        return hits[0] if len(hits) == 1 else None

    def image(self, full):
        if full not in self.cache:
            if len(self.cache) >= 256:                  # a few pictures of a pack share an original - keep the memory small
                self.cache.clear()
            self.cache[full] = read_png(full)
        self.used.add(full)
        return self.cache[full]


def check_textures(pack, index, origs, report):
    entries, bad = parse_index(index)
    tex_dir = os.path.dirname(index)
    for no, line in bad:
        report.error(pack, 'index.txt line %d: the game skips it - it does not read as "tp cx cy u0 v0 u1 v1 key path": %s'
                     % (no, line[:120]))
    seen, by_key, done = {}, {}, {}
    for e in entries:
        fields = (e['tp'], e['cx'], e['cy'], e['u0'], e['v0'], e['u1'], e['v1'], e['key'])
        if fields in seen:
            report.warn(pack, 'duplicates', 'index.txt line %d: the same texture and window as line %d%s' % (
                e['line'], seen[fields][0], ' - the same picture' if seen[fields][1] == e['rel'].casefold()
                else ' - the game takes one of them, the other is never shown'))
        else:
            seen[fields] = (e['line'], e['rel'].casefold())
    total = len(entries)
    for n, e in enumerate(entries, 1):
        if n % 25 == 0:
            print('  %s: %d / %d' % (os.path.basename(os.path.normpath(pack)), n, total), file=sys.stderr)
        row = {'pack': pack, 'line': e['line'], 'path': e['rel'], 'key': '%016X' % e['key'],
               'window': '%dx%d' % (e['u1'] - e['u0'] + 1, e['v1'] - e['v0'] + 1)}
        report.rows.append(row)
        ww, wh = e['u1'] - e['u0'] + 1, e['v1'] - e['v0'] + 1
        if ww <= 0 or wh <= 0:
            report.error(pack, 'index.txt line %d: the window %d..%d x %d..%d is empty' % (e['line'], e['u0'], e['u1'],
                                                                                           e['v0'], e['v1']))
            continue
        if not (0 <= e['u0'] and e['u1'] <= 255 and 0 <= e['v0'] and e['v1'] <= 255):
            report.warn(pack, 'index', 'index.txt line %d: the window goes past a texture page (0..255)' % e['line'])
        full = os.path.join(tex_dir, native(e['rel']))
        if not os.path.isfile(full):
            report.error(pack, 'index.txt line %d: no file %s' % (e['line'], e['rel']))
            row['notes'] = 'missing'
            continue
        memo = (full.casefold(), ww, wh)
        if memo not in done:
            done[memo] = analyse(full, e, ww, wh, origs)
        res = done[memo]
        row.update(res['row'])
        for kind, text in res['errors']:
            report.error(pack, 'index.txt line %d (%s): %s' % (e['line'], e['rel'], text))
        for kind, text in res['warns']:
            report.warn(pack, kind, 'index.txt line %d (%s): %s' % (e['line'], e['rel'], text))
        if res.get('scale'):
            report.scales[res['scale']] = report.scales.get(res['scale'], 0) + 1
        if res.get('hash'):
            by_key.setdefault(e['key'], {}).setdefault(res['hash'], []).append(e)
        for k in res.get('maps', []):
            report.maps[k] += 1
    for key, pics in by_key.items():
        if len(pics) > 1:
            lines = '; '.join('%s (line %d)' % (es[0]['rel'], es[0]['line']) for es in pics.values())
            report.warn(pack, 'duplicates', 'the texture %016X is drawn by %d different pictures: %s' % (key, len(pics), lines))
    return total


MAPS = (('_n.png', 'n', 'normal'), ('_e.png', 'e', 'glow'))


def check_maps(full, w, h, res):
    """02.12.2026: the maps of a picture beside it (the game reads them with it, dc_raster.frag): name_n.png - its normal map
    (tangent space, OpenGL: green - up), name_e.png - what shines by itself. Over the same place as the picture: a different
    shape is stretched, a smaller one is coarser"""
    stem = os.path.splitext(full)[0]
    found = []
    for tail, key, what in MAPS:
        mp = stem + tail
        if not os.path.isfile(mp):
            continue
        name = os.path.basename(mp)
        try:
            mw, mh, mrows = read_png(mp)
        except Exception as ex:                         # any decoding failure is the map's
            res['errors'].append(('maps', 'its %s map %s does not decode: %s' % (what, name, ex)))
            continue
        found.append(key)
        if mw * h != mh * w:
            res['warns'].append(('maps', 'its %s map %s is %dx%d, the picture %dx%d - stretched over it' % (what, name, mw, mh, w, h)))
        elif mw < w:
            res['warns'].append(('maps', 'its %s map %s is %dx%d, smaller than the picture %dx%d - coarser' % (what, name, mw, mh, w, h)))
        if key == 'n':
            blue = sum(sum(r[2::4]) for r in mrows) / float(max(1, mw * mh))
            if blue < 160:
                res['warns'].append(('maps', 'its normal map %s is not bluish (blue %.0f on average): a normal map in tangent '
                                     'space is mostly 128,128,255 - a height map or a photo?' % (name, blue)))
    res['row']['maps'] = ''.join(found)
    res['maps'] = found


def analyse(full, e, ww, wh, origs):
    res = {'errors': [], 'warns': [], 'row': {}}
    try:
        w, h, rows = read_png(full)
    except Exception as ex:                             # any decoding failure is the picture's
        res['errors'].append(('png', 'the PNG does not decode: %s' % ex))
        res['row']['notes'] = 'does not decode'
        return res
    res['hash'] = hashlib.sha1(b''.join(rows)).hexdigest()
    row = res['row']
    row['png'] = '%dx%d' % (w, h)
    if w < ww or h < wh:
        res['errors'].append(('scale', 'the PNG %dx%d is smaller than its window %dx%d' % (w, h, ww, wh)))
    whole = w % ww == 0 and h % wh == 0 and w // ww == h // wh
    if whole:
        s = w // ww
        res['scale'] = 'x%d' % s
        row['scale'] = s
    else:
        row['scale'] = '%.3gx%.3g' % (w / float(ww), h / float(wh))
        res['warns'].append(('scale', 'the PNG %dx%d is not a whole multiple of its window %dx%d the same across and down '
                             '(x%.3g, x%.3g): the edges of the game\'s texels (semi-transparency, faces) fall between '
                             'its pixels' % (w, h, ww, wh, w / float(ww), h / float(wh))))
    if max(w, h) > MAX_SIDE:
        res['warns'].append(('scale', 'the PNG is %dx%d - over %d a side the game may halve it to fit the video memory'
                             % (w, h, MAX_SIDE)))
    soft = soft_share(rows)
    row['soft_alpha_%'] = round(soft * 100.0, 2)
    if soft > SOFT_ALPHA:
        res['warns'].append(('alpha', '%.1f %% of the pixels have soft alpha - the game keeps a pixel at 0.5 and more, a soft '
                             'edge moves the cut' % (soft * 100.0)))
    check_maps(full, w, h, res)
    if origs is None:
        return res
    ofull = origs.find(e['rel'])
    if ofull is None:
        row['original'] = ''
        res['warns'].append(('original', 'no original found to compare with'))
        return res
    row['original'] = os.path.relpath(ofull, origs.root)
    try:
        orig = origs.image(ofull)
    except Exception as ex:
        res['warns'].append(('original', 'the original does not decode: %s' % ex))
        return res
    if (orig[0], orig[1]) != (ww, wh):
        res['warns'].append(('original', 'the original is %dx%d, the window %dx%d - not the same texture?'
                             % (orig[0], orig[1], ww, wh)))
        return res
    if not whole:
        return res
    c = compare(orig, blocks(rows, w // ww, ww, wh), w // ww)
    row.update(lost=c['lost'], extra=c['extra'])
    if c['alpha_compared'] and (c['lost'] + c['extra']) > max(2, ALPHA_MISS * c['texels']):
        res['warns'].append(('alpha', '%d texels the game shows are cut away in the PNG, %d it keeps transparent are '
                             'drawn (of %d)' % (c['lost'], c['extra'], c['texels'])))
    if 'de_mean' in c:
        row.update(dE_mean=round(c['de_mean'], 2), dE_p95=round(c['de_p95'], 2), dE_max=round(c['de_max'], 2),
                   dL=round(c['dl'], 2), da=round(c['da'], 2), db=round(c['db'], 2))
        res['de'] = c['de_mean']
        if c['de_mean'] > DE_MEAN or c['de_p95'] > DE_P95:
            how = []
            if abs(c['dl']) > SHIFT:
                how.append('%s by %.1f L*' % ('lighter' if c['dl'] > 0 else 'darker', abs(c['dl'])))
            if abs(c['da']) > SHIFT:
                how.append('%s by %.1f a*' % ('redder' if c['da'] > 0 else 'greener', abs(c['da'])))
            if abs(c['db']) > SHIFT:
                how.append('%s by %.1f b*' % ('yellower' if c['db'] > 0 else 'bluer', abs(c['db'])))
            res['warns'].append(('colour', 'averaged back to the game\'s size it drifts from the original: deltaE mean %.1f, '
                                 '95%% %.1f%s' % (c['de_mean'], c['de_p95'], (' - ' + ', '.join(how)) if how else '')))
    return res


def check_screens(pack, index, report):
    entries, bad = parse_screens(index)
    scr_dir = os.path.dirname(index)
    for no, line in bad:
        report.error(pack, 'screens\\index.txt line %d: the game skips it - it does not read as "width height key path": %s'
                     % (no, line[:120]))
    for e in entries:
        full = os.path.join(scr_dir, native(e['rel']))
        if not os.path.isfile(full):
            report.error(pack, 'screens\\index.txt line %d: no file %s' % (e['line'], e['rel']))
            continue
        try:
            w, h, _ = read_png(full)
        except Exception as ex:
            report.error(pack, 'screens\\index.txt line %d (%s): the PNG does not decode: %s' % (e['line'], e['rel'], ex))
            continue
        if abs(w * e['h'] - h * e['w']) > 0.02 * h * e['w']:
            report.warn(pack, 'screens', 'screens\\index.txt line %d (%s): %dx%d for a screen of %dx%d - stretched'
                        % (e['line'], e['rel'], w, h, e['w'], e['h']))
        elif w < e['w']:
            report.warn(pack, 'screens', 'screens\\index.txt line %d (%s): %dx%d is smaller than the screen %dx%d'
                        % (e['line'], e['rel'], w, h, e['w'], e['h']))
    return len(entries)


class Report:
    def __init__(self):
        self.errors, self.warns, self.rows, self.scales = [], [], [], {}
        self.maps = {'n': 0, 'e': 0}                     # 02.12.2026: lines whose picture has a normal / glow map

    def error(self, pack, text):
        self.errors.append((pack, text))

    def warn(self, pack, kind, text):
        self.warns.append((pack, kind, text))


KINDS = (('index', 'index lines'), ('duplicates', 'duplicates'), ('scale', 'scale'), ('alpha', 'alpha'),
         ('colour', 'colour against the game'), ('original', 'originals'), ('maps', 'maps of packs'), ('screens', 'screens'))


def main(argv):
    ap = argparse.ArgumentParser(description='A review of an HD texture pack for Dino Crisis ME (see the top of the file).')
    ap.add_argument('packs', nargs='+', help='a pack folder, a mods folder with packages, or an index.txt')
    ap.add_argument('--originals', help='the textures exported from the game: texdump\\textures (the game writes '
                                        'them) or source\\textures of Dino Crisis ME Studio')
    ap.add_argument('--csv', help='write a line per texture here')
    ap.add_argument('--all', action='store_true', help='every warning, not the first 20 of a kind')
    ap.add_argument('--strict', action='store_true', help='exit code 1 on warnings too')
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(errors='replace')
        except Exception:
            pass
    origs = None
    if a.originals:
        if not os.path.isdir(a.originals):
            sys.exit('texpack_check: no folder %s' % a.originals)
        origs = Originals(a.originals)
    print('texpack_check: PNGs read by %s%s' % ('Pillow' if Image else 'this script (pip install pillow - much faster)',
                                               ', %d originals' % len(origs.all) if origs else ', no originals given'))
    report, found, ntex, nscr = Report(), 0, 0, 0
    for p in a.packs:
        for pack, tex, scr in packs_of(p):
            found += 1
            if tex:
                ntex += check_textures(pack, tex, origs, report)
            if scr:
                nscr += check_screens(pack, scr, report)
    if not found:
        sys.exit('texpack_check: no textures\\index.txt or screens\\index.txt under %s' % ', '.join(a.packs))
    print('\n%d pack(s): %d texture lines, %d screen lines' % (found, ntex, nscr))
    if report.scales:
        common = max(report.scales, key=report.scales.get)
        print('scale: %s' % ', '.join('%s - %d' % kv for kv in sorted(report.scales.items(), key=lambda kv: -kv[1])))
        odd = sum(n for s, n in report.scales.items() if s != common)
        if odd:
            report.warn('', 'scale', '%d picture(s) of another scale than most of the pack (%s): a texel of the game is '
                        'not as fine everywhere' % (odd, common))
    if report.maps['n'] or report.maps['e']:
        print('maps of packs: %d normal (_n.png), %d glow (_e.png)' % (report.maps['n'], report.maps['e']))
    des = sorted((r for r in report.rows if 'dE_mean' in r), key=lambda r: -r['dE_mean'])
    if des:
        print('colour against the game: %d compared, mean deltaE %.2f; the farthest: %s' % (
            len(des), sum(r['dE_mean'] for r in des) / len(des),
            ', '.join('%s %.1f' % (r['path'], r['dE_mean']) for r in des[:5])))
    if origs:
        rest = sorted(origs.all - origs.used)           # no line of the pack came to them
        print('originals no line replaces yet: %d of %d' % (len(rest), len(origs.all)))
        for full in rest[:10]:
            print('    %s' % os.path.relpath(full, origs.root))
        if len(rest) > 10:
            print('    ... (%d more%s)' % (len(rest) - 10, ' - all of them in --csv' if a.csv else ''))
        if a.csv:
            for full in rest:
                report.rows.append({'path': '', 'original': os.path.relpath(full, origs.root), 'notes': 'not replaced'})
    if report.errors:
        print('\nERRORS (%d):' % len(report.errors))
        for pack, text in report.errors:
            print('  %s' % text)
    for kind, title in KINDS:
        items = [t for p, k, t in report.warns if k == kind]
        if not items:
            continue
        print('\n%s - %d:' % (title, len(items)))
        for t in items if a.all else items[:20]:
            print('  %s' % t)
        if not a.all and len(items) > 20:
            print('  ... %d more (--all)' % (len(items) - 20))
    if a.csv:
        cols = ['pack', 'line', 'path', 'key', 'window', 'png', 'scale', 'soft_alpha_%', 'lost', 'extra', 'dE_mean',
                'dE_p95', 'dE_max', 'dL', 'da', 'db', 'original', 'maps', 'notes']
        with open(a.csv, 'w', newline='', encoding='utf-8-sig') as f:
            wr = csv.DictWriter(f, fieldnames=cols, extrasaction='ignore')
            wr.writeheader()
            wr.writerows(report.rows)
        print('\nwritten: %s' % a.csv)
    print('\n%s: %d error(s), %d warning(s)' % ('FAILED' if report.errors else 'done', len(report.errors), len(report.warns)))
    return 1 if report.errors or (a.strict and report.warns) else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
