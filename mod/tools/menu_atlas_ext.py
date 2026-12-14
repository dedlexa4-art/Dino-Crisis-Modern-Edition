"""Bake the fork's menu strings into the author's menu atlas (ui_menu_<lang>.png + dc_menu_atlas.h).

The author's atlas is made by his design/controls_layout/render/render.py (a browser page, not in the repo). The fork's
rows (Hard Mode, the picture settings on GRAPHICS, Ammo Counter...) were missing from it, so they could not be drawn as
his rows. This tool draws them with the same fonts, sizes and letter spacing as his atlas (measured from it: labels and
hints IBM Plex Sans 21 px; headers Barlow Condensed SemiBold 24 px +0.06em; values 22 px +0.08em, in capitals; the
fallbacks of the other scripts as his atlas has them), appends them under his strings and appends their keys and frames
to dc_menu_atlas.h. His part stays byte for byte as it was: running the tool again first cuts the previous extension off.

    python mod/tools/menu_atlas_ext.py            (from the root of the repository)

The strings are listed in mod/tools/menu_atlas_fork.txt (kind TAB English); their translations come from s_tr8 in
mod/src/runtime/dc_settings.c (no translation - the English string). Fonts (SIL OFL / Apache) are downloaded once from
github.com/google/fonts into mod/tools/.fonts. Needs Pillow with libraqm (Arabic).
"""
import os, re, sys, urllib.request
from PIL import Image, ImageDraw, ImageFont, features

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
RT = os.path.join(ROOT, 'mod', 'src', 'runtime')
EMB = os.path.join(ROOT, 'mod', 'assets', 'embed')
HDR_PATH = os.path.join(RT, 'dc_menu_atlas.h')
LIST = os.path.join(ROOT, 'mod', 'tools', 'menu_atlas_fork.txt')
FONTS = os.path.join(ROOT, 'mod', 'tools', '.fonts')
LANGS = ['en', 'ru', 'de', 'es', 'fr', 'pt', 'ja', 'zh', 'it', 'ar']   # the order of k_mt_rect and of s_tr8
CATS = ['TAB', 'LBL', 'HDR', 'VAL', 'DIG', 'HINT', 'NOTE', 'CHEV_L', 'CHEV_R']
GF = 'https://raw.githubusercontent.com/google/fonts/main/'
FONT_URLS = {
    'plex': 'ofl/ibmplexsans/IBMPlexSans%5Bwdth%2Cwght%5D.ttf',
    'barlow': 'ofl/barlowcondensed/BarlowCondensed-SemiBold.ttf',
    'arimo': 'apache/arimo/Arimo%5Bwght%5D.ttf',
    'plexjp': 'ofl/ibmplexsansjp/IBMPlexSansJP-Regular.ttf',
    'notojp': 'ofl/notosansjp/NotoSansJP%5Bwght%5D.ttf',
    'notosc': 'ofl/notosanssc/NotoSansSC%5Bwght%5D.ttf',
    'plexar': 'ofl/ibmplexsansarabic/IBMPlexSansArabic-Regular.ttf',
    'plexar_sb': 'ofl/ibmplexsansarabic/IBMPlexSansArabic-SemiBold.ttf',
}
FONT_FALLBACK_URLS = {'arimo': 'ofl/arimo/Arimo%5Bwght%5D.ttf'}
HINT_W, HINT_LH = 684, 28
MARK = '/* --- fork (mod/tools/menu_atlas_ext.py)'
FORK_TAG = '/* fork: mod/tools/menu_atlas_ext.py */'


def font_file(key):
    os.makedirs(FONTS, exist_ok=True)
    p = os.path.join(FONTS, key + '.ttf')
    if not os.path.exists(p):
        for url in (FONT_URLS[key], FONT_FALLBACK_URLS.get(key)):
            if not url:
                continue
            try:
                with urllib.request.urlopen(GF + url) as r:
                    data = r.read()
                open(p, 'wb').write(data)
                break
            except Exception as e:                       # noqa: BLE001 - try the next address
                print('font', key, url, e)
        if not os.path.exists(p):
            sys.exit('no font ' + key)
    return p


_fc = {}
def F(key, px, wght=None):
    k = (key, px, wght)
    if k not in _fc:
        f = ImageFont.truetype(font_file(key), px)
        if wght is not None:
            axes = f.get_variation_axes()
            f.set_variation_by_axes([wght if a['name'] in (b'Weight', 'Weight') else a['default'] for a in axes])
        _fc[k] = f
    return _fc[k]


def has(f, ch):
    return ch == ' ' or f.getmask(ch).getbbox() is not None or f.getlength(ch) > 0 and not f.getmask('￿').getbbox() == f.getmask(ch).getbbox()


def cyr(ch): return 'Ѐ' <= ch <= 'ӿ'
def cjk(ch): return '⺀' <= ch <= '鿿' or '＀' <= ch <= '￯' or '　' <= ch <= '〿'
def arab(ch): return '؀' <= ch <= 'ۿ' or 'ݐ' <= ch <= 'ݿ' or 'ﭐ' <= ch <= '﻿'


def style(L, cat, ch):
    """(font, letter spacing) of one character - the author's CSS and its fallbacks, as measured from his atlas"""
    body = cat in ('LBL', 'HINT', 'NOTE')
    if body:
        if L == 'ja' and cjk(ch): return F('plexjp', 21), 0.0
        if L == 'zh' and cjk(ch): return F('notosc', 21, 400), 0.0
        if arab(ch): return F('plexar', 23), 0.0
        return F('plex', 21, 400), 0.0
    px, ls = (24, 1.44) if cat == 'HDR' else (22, 1.76)        # VAL
    if cyr(ch): return (F('arimo', 24.5, 700), 0.96) if cat == 'HDR' else (F('arimo', 23.5, 700), 0.64)
    if L == 'ja' and cjk(ch): return F('notojp', px, 700), ls
    if L == 'zh' and cjk(ch): return F('notosc', px, 700), ls
    if arab(ch): return F('plexar_sb', 25 if cat == 'HDR' else 23), 0.0
    return F('barlow', px), ls


# line height and baseline of each kind, as the author's atlas has them: his own font, or the fallback of the language when
# a character of the string needs it (the browser's line grows with the fallback font)
BOX = {'LBL': (28, 22), 'HINT': (28, 22), 'NOTE': (28, 22), 'HDR': (29, 24), 'VAL': (26, 22)}
BOX_FB = {
    'ru': {'HDR': (30, 24), 'VAL': (28, 22)},
    'ja': {'LBL': (34, 24), 'HINT': (34, 24), 'NOTE': (34, 24), 'HDR': (39, 28), 'VAL': (36, 25)},
    'zh': {'LBL': (28, 22), 'HINT': (28, 22), 'NOTE': (28, 22), 'HDR': (31, 26), 'VAL': (29, 24)},
    'ar': {'LBL': (29, 23), 'HINT': (29, 23), 'NOTE': (29, 23), 'HDR': (32, 26), 'VAL': (30, 24)},
}


def fallback(L, cat, text):
    if cat in ('LBL', 'HINT', 'NOTE'):
        return any((L in ('ja', 'zh') and cjk(c)) or arab(c) for c in text)
    return any(cyr(c) or (L in ('ja', 'zh') and cjk(c)) or arab(c) for c in text)


def line_box(L, cat, text=''):
    if fallback(L, cat, text) and cat in BOX_FB.get(L, {}): return BOX_FB[L][cat]
    return BOX[cat]


def runs(L, cat, text):
    """the text in runs of one font: [(text, font, ls)]"""
    out = []
    for ch in text:
        f, ls = style(L, cat, ch)
        if ch == ' ' and out:
            f, ls = out[-1][1], out[-1][2]
        if out and out[-1][1] is f and out[-1][2] == ls:
            out[-1][0] += ch
        else:
            out.append([ch, f, ls])
    return out


def width(L, cat, text):
    w = 0.0
    for t, f, ls in runs(L, cat, text):
        w += f.getlength(t, direction='rtl' if L == 'ar' else None) + ls * len(t)
    return w


def draw_line(d, L, cat, text, x, base, rtl):
    if rtl:                                              # Arabic: one shaped run from the right edge
        rs = runs(L, cat, text)
        xr = x + width(L, cat, text)
        for t, f, ls in rs:
            w = f.getlength(t, direction='rtl') + ls * len(t)
            d.text((xr, base), t, font=f, fill=255, anchor='rs', direction='rtl')
            xr -= w
        return
    for t, f, ls in runs(L, cat, text):
        if ls == 0.0:
            d.text((x, base), t, font=f, fill=255, anchor='ls')
            x += f.getlength(t)
        else:
            for ch in t:
                d.text((x, base), ch, font=f, fill=255, anchor='ls')
                x += f.getlength(ch) + ls


def wrap(L, text):
    """the hint in lines of at most HINT_W: by words, Chinese and Japanese also between their characters"""
    toks = re.findall(r'[⺀-鿿＀-￯　-〿][、。，：；）」]*|[^\s⺀-鿿＀-￯　-〿]+|\s+', text)
    lines, cur = [], ''
    for t in toks:
        if t.isspace():
            if cur: cur += ' '
            continue
        cand = cur + t
        if cur and width(L, 'HINT', cand.rstrip()) > HINT_W:
            lines.append(cur.rstrip()); cur = t
        else:
            cur = cand
    if cur.strip(): lines.append(cur.rstrip())
    return lines or ['']


def load_tr():
    s = open(os.path.join(RT, 'dc_settings.c'), encoding='utf-8').read()
    i = s.find('s_tr8[][DC_LANG_COUNT]'); j = s.find('\n};', i)
    tr = {}
    for row in re.findall(r'\{((?:\s*(?:"(?:[^"\\]|\\.)*"|NULL)\s*,?)+)\}', s[i:j]):
        t = [None if x == 'NULL' else x[1:-1].replace('\\"', '"') for x in re.findall(r'"(?:[^"\\]|\\.)*"|NULL', row)]
        if len(t) == 10: tr[t[0]] = t
    return tr


def main():
    if not features.check('raqm'): sys.exit('Pillow without libraqm: Arabic would not be shaped')
    src = open(HDR_PATH, encoding='utf-8').read()
    heights = None
    if MARK in src:                                       # cut the previous extension off: the author's part again
        m = re.search(r'DC_MT_AUTHOR_N (\d+)', src); base_n = int(m.group(1))
        heights = dict(re.findall(r'DC_MT_AUTHOR_H_(\w\w) (\d+)', src))
        src = strip_fork(src)
        src = re.sub(r'#define DC_MT_N \d+', '#define DC_MT_N %d' % base_n, src)
    base_n = int(re.search(r'#define DC_MT_N (\d+)', src).group(1))
    keys = re.findall(r'\{ DC_MT_(\w+), "((?:[^"\\]|\\.)*)" \}', src)[:base_n]
    body = src[src.find('k_mt_rect'):]
    parts = re.split(r'/\* (\w\w) \*/', body)[1:]
    rects = {}
    for k in range(0, len(parts), 2):
        q = re.findall(r'\{ (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f \}', parts[k + 1])
        rects[parts[k]] = q[:base_n]
    have = set((c, k) for c, k in keys)
    tr = load_tr()
    want = []
    for line in open(LIST, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line.strip() or line.startswith('#'): continue
        cat, en = line.split('\t', 1)
        if cat not in CATS: sys.exit('bad kind ' + cat)
        if (cat, en) not in have and (cat, en) not in want: want.append((cat, en))
    miss = sorted(set(en for _, en in want if en not in tr))
    if miss: print('no translation (English in every language):', *miss, sep='\n  ')

    new_rects = {}
    author_h = {}
    for li, L in enumerate(LANGS):
        p = os.path.join(EMB, 'ui_menu_%s.png' % L)
        im = Image.open(p).convert('RGBA')
        H0 = int(heights[L]) if heights else im.size[1]
        author_h[L] = H0
        im = im.crop((0, 0, im.size[0], H0))
        Wt = im.size[0]
        items = []
        for cat, en in want:
            t = (tr.get(en) or [en] * 10)[li] or en
            if cat in ('HDR', 'VAL', 'TAB'): t = t.upper()
            lh, bl = line_box(L, cat, t)
            if cat == 'HINT':
                ls_ = wrap(L, t); w, h = HINT_W, lh * len(ls_)
            else:
                ls_ = [t]; w, h = width(L, cat, t), lh
            items.append((cat, ls_, w, h, bl, lh))
        # shelf packing under the author's strings
        x, y, shelf = 8, H0 + 8, 0
        place = []
        for cat, ls_, w, h, bl, lh in items:
            if x + w + 8 > Wt: x, y, shelf = 8, y + shelf + 8, 0
            place.append((x, y)); x += int(w) + 1 + 8; shelf = max(shelf, h)
        H1 = y + shelf + 8
        out = Image.new('RGBA', (Wt, H1), (255, 255, 255, 0))
        out.paste(im, (0, 0))
        cov = Image.new('L', (Wt, H1), 0)
        d = ImageDraw.Draw(cov)
        rr = []
        for (cat, ls_, w, h, bl, lh_), (px, py) in zip(items, place):
            for n, line in enumerate(ls_):
                if L == 'ar' and cat == 'HINT':
                    lx = px + HINT_W - width(L, cat, line)
                else:
                    lx = px
                draw_line(d, L, cat, line, lx, py + n * lh_ + bl, L == 'ar')
            rr.append((float(px), float(py), round(w, 2), float(h)))
        ours = Image.merge('RGBA', (Image.new('L', cov.size, 255),) * 3 + (cov,)).crop((0, H0, Wt, H1))
        out.paste(ours, (0, H0))
        out.save(p, optimize=True)
        new_rects[L] = rr
        print(L, 'author', H0, '-> ', H1, 'px,', len(rr), 'strings')

    # the header: the author's text as it was, then ours (between the FORK_TAG lines, cut off on the next run)
    out = src
    out = re.sub(r'#define DC_MT_N \d+', '#define DC_MT_N %d' % (base_n + len(want)), out)
    note = (MARK + ': the fork\'s strings, drawn in the author\'s fonts and sizes and appended under his own;\n'
            ' * his part of each PNG ends at DC_MT_AUTHOR_H_<lang>, his keys at DC_MT_AUTHOR_N */\n'
            '#define DC_MT_AUTHOR_N %d\n' % base_n + ''.join('#define DC_MT_AUTHOR_H_%s %d\n' % (L, author_h[L]) for L in LANGS))
    out = out.replace('#define DC_MT_N', note + '#define DC_MT_N', 1)
    def esc(t): return t.replace('\\', '\\\\').replace('"', '\\"')
    ki = out.index('static const DcMtKey k_mt_key'); ke = out.index('\n};', ki)
    out = out[:ke] + '\n    ' + FORK_TAG + '\n' + '\n'.join('    { DC_MT_%s, "%s" },' % (c, esc(k)) for c, k in want) + out[ke:]
    for L in LANGS:
        bi = out.index('/* %s */' % L, out.index('k_mt_rect')); be = out.index('\n    },', bi)
        rs = ['{ %.2ff, %.2ff, %.2ff, %.2ff }' % r for r in new_rects[L]]
        add = ',\n        ' + FORK_TAG + '\n' + ',\n'.join('        ' + ', '.join(rs[k:k + 4]) for k in range(0, len(rs), 4))
        out = out[:be] + add + out[be:]
    open(HDR_PATH, 'w', encoding='utf-8', newline='\n').write(out)
    print('dc_menu_atlas.h: %d + %d strings' % (base_n, len(want)))


def strip_fork(src):
    """the header without a previous run's additions"""
    src = re.sub(r'/\* --- fork \(mod/tools/menu_atlas_ext\.py\).*?\*/\n(#define DC_MT_AUTHOR_\w+ \d+\n)*', '', src, flags=re.S)
    src = re.sub(r'\n    ' + re.escape(FORK_TAG) + r'\n.*?(?=\n};)', '', src, flags=re.S)
    src = re.sub(r',\n        ' + re.escape(FORK_TAG) + r'\n.*?(?=\n    },)', '', src, flags=re.S)
    return src


if __name__ == '__main__':
    main()
