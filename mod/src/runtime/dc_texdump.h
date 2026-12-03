// dc_texdump.h - 01.12.2026 (player: "Dino Crisis ME Studio does not start - how do we go on?"): THE GAME'S TEXTURES AS PNG
// WITH THEIR LINES OF index.txt, written by the game itself while it runs (texdump\ next to DinoCrisisME.exe;
// gpu_vk_raster.cpp keeps the files and the thread that writes them). Here is the part without Windows, tested on its own:
//   - the window of a polygon: the texels it can show (the far edge of a polygon is not drawn - as trep_tri takes them);
//   - the windows of a page and palette: the windows of the polygons drawn from them that overlap grow into one - a picture
//     as the game uses it, whole, holding every polygon that drew from it. That is the condition under which the game takes
//     a picture from mods for a polygon (trep_tri): the polygon's UV inside the window of a line, and the key of the
//     window's content the same as the line's;
//   - the content: a window keeps the key of what lies under it, checked again when the VRAM was written (its epoch); when
//     another picture lies there (another room) the window is over - the polygons drawn there next start their own;
//   - the lines: what was written, by this run and before (index.txt read at the start), so nothing is written twice; a
//     window that grew over smaller ones of the same content takes their place (their lines go, the files of this run too).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct DcTdWin { int u0, v0, u1, v1; };          /* texels of a page, both ends in */

static inline bool dc_td_meet(const DcTdWin& a, const DcTdWin& b) {
    return a.u0 <= b.u1 && b.u0 <= a.u1 && a.v0 <= b.v1 && b.v0 <= a.v1;
}
static inline bool dc_td_in(const DcTdWin& a, const DcTdWin& b) {      /* a inside b */
    return b.u0 <= a.u0 && a.u1 <= b.u1 && b.v0 <= a.v0 && a.v1 <= b.v1;
}
static inline bool dc_td_same(const DcTdWin& a, const DcTdWin& b) {
    return a.u0 == b.u0 && a.v0 == b.v0 && a.u1 == b.u1 && a.v1 == b.v1;
}
static inline DcTdWin dc_td_join(const DcTdWin& a, const DcTdWin& b) {
    return { a.u0 < b.u0 ? a.u0 : b.u0, a.v0 < b.v0 ? a.v0 : b.v0, a.u1 > b.u1 ? a.u1 : b.u1, a.v1 > b.v1 ? a.v1 : b.v1 };
}

/* the texels a polygon can show along u (or v) from its vertices: the far edge is not drawn - its texel is the one before
 * (trep_tri lim). A side of 7, 15, 31 ... texels takes the one at the far edge as well: a picture of 8, 16, 32 drawn the
 * PS1 way (0..31 on the vertices) is then written whole, and the window still holds the polygon */
static inline void dc_td_span(float lo, float hi, int* a, int* b) {
    int x = (int)std::floor(lo + 0.01f), y = (int)std::ceil(hi - 0.01f) - 1;
    x = x < 0 ? 0 : x > 255 ? 255 : x;
    y = y < x ? x : y > 255 ? 255 : y;
    if ((y - x + 1) % 8 == 7 && y < 255) y++;
    *a = x; *b = y;
}

/* a window of a texture page as the game shows it, into RGBA (out - its texels, rows from v0): 4 and 8 bits through the
 * palette at (cx, cy), 15 bits as they are (the same addressing as trep_key_vram); 5 bits of a colour to 8 (x << 3 | x >> 2);
 * the texel 0 (no colour, no bit 15) is the hole the game does not draw - alpha 0, the rest 255 */
static inline void dc_td_rgba(const uint16_t* vram, int tp, int cx, int cy, const DcTdWin& w, std::vector<uint8_t>& out) {
    const int px = (tp & 15) * 64, py = ((tp >> 4) & 1) * 256, mode = (tp >> 7) & 3;
    out.resize((size_t)(w.u1 - w.u0 + 1) * (size_t)(w.v1 - w.v0 + 1) * 4);
    uint8_t* o = out.data();
    const uint16_t* pal = vram + (size_t)(cy & 511) * 1024;
    for (int v = w.v0; v <= w.v1; v++) {
        const uint16_t* row = vram + (size_t)((py + v) & 511) * 1024;
        for (int u = w.u0; u <= w.u1; u++, o += 4) {
            uint16_t c;
            if (mode == 0) c = pal[(cx + ((row[(px + (u >> 2)) & 1023] >> ((u & 3) * 4)) & 15)) & 1023];
            else if (mode == 1) c = pal[(cx + ((row[(px + (u >> 1)) & 1023] >> ((u & 1) * 8)) & 0xFF)) & 1023];
            else c = row[(px + u) & 1023];
            const int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
            o[0] = (uint8_t)(r << 3 | r >> 2); o[1] = (uint8_t)(g << 3 | g >> 2); o[2] = (uint8_t)(b << 3 | b >> 2);
            o[3] = c ? 255 : 0;
        }
    }
}

struct DcTdLine {                                 /* a line of index.txt */
    uint64_t page;                                /* tp << 32 | cx << 16 | cy (the page with its colour mode; cx, cy 0 at 15 bits) */
    DcTdWin w;
    uint64_t key;
    std::string rel;                              /* the PNG under textures\, '/' between the parts */
    bool ours;                                    /* written by this run: its file goes when a bigger window takes its place */
    bool alive;                                   /* in index.txt */
    unsigned epoch;                               /* the VRAM epoch its content was last checked at, and the answer */
    bool valid;
};
struct DcTdClu {                                  /* a window of a page growing from the polygons drawn */
    DcTdWin w;
    uint64_t key;                                 /* what lies under it, as at epoch */
    unsigned epoch;
    int line;                                     /* the line that shows exactly this window (-1 - none yet) */
    uint32_t grown;                               /* the frame it last grew */
    bool dirty;                                   /* grew since its line was written */
    std::vector<int> over;                        /* lines of smaller windows it holds: they go when it is written */
};

struct DcTexDump {
    std::vector<DcTdLine> lines;
    std::unordered_map<uint64_t, std::vector<DcTdClu>> clu;
    std::unordered_map<uint64_t, std::vector<int>> by;       /* page -> lines */
    std::unordered_set<std::string> names;                    /* names taken, lower case (lines of any run, files written) */
    std::unordered_set<uint64_t> dirty;                       /* pages with windows not written yet */
    uint32_t settle = 15;                                     /* frames a window stays the same before it is written */

    static uint64_t page_of(int tp, int cx, int cy) {
        tp &= 0x19F;
        const bool clut = ((tp >> 7) & 3) < 2;
        return (uint64_t)tp << 32 | (uint64_t)(clut ? cx & 0xFFFF : 0) << 16 | (uint64_t)(clut ? cy & 0xFFFF : 0);
    }
    static std::string lower(std::string s) {
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        return s;
    }
    static bool fresh(unsigned at, unsigned ep) { return ep != 0 && at == ep; }   /* epoch 0: not known - check again */

    /* lines of an index.txt written before (the format of textures\index.txt of a mod; '#' - a remark) */
    void read_index(const std::string& text) {
        size_t pos = 0;
        while (pos < text.size()) {
            size_t e = text.find('\n', pos);
            if (e == std::string::npos) e = text.size();
            const std::string ln = text.substr(pos, e - pos);
            pos = e + 1;
            if (ln.empty() || ln[0] == '#' || ln[0] == '\r') continue;
            unsigned tp = 0, cx = 0, cy = 0; int u0 = 0, v0 = 0, u1 = 0, v1 = 0; unsigned long long key = 0; int n = 0;
            if (std::sscanf(ln.c_str(), "%x %u %u %d %d %d %d %llx %n", &tp, &cx, &cy, &u0, &v0, &u1, &v1, &key, &n) < 8 || n <= 0)
                continue;
            std::string rel = ln.substr((size_t)n);
            while (!rel.empty() && (rel.back() == '\r' || rel.back() == '\n' || rel.back() == ' ')) rel.pop_back();
            if (rel.empty()) continue;
            DcTdLine l{ page_of((int)tp, (int)cx, (int)cy), { u0, v0, u1, v1 }, key, rel, false, true, 0, false };
            by[l.page].push_back((int)lines.size());
            names.insert(lower(rel));
            lines.push_back(l);
        }
    }

    template <class Key> bool line_valid(DcTdLine& l, unsigned ep, Key& key) {
        if (!fresh(l.epoch, ep)) { l.epoch = ep; l.valid = key(l.page, l.w) == l.key; }
        return l.valid;
    }

    /* a polygon drawn from `page` over the texels t, at VRAM epoch ep, frame `frame`. key(page, window) - the key of what
     * lies under a window now (trep_key_vram) */
    template <class Key> void tri(uint64_t page, DcTdWin t, unsigned ep, uint32_t frame, Key& key) {
        std::vector<DcTdClu>& cl = clu[page];
        for (size_t i = 0; i < cl.size(); i++) {                  /* the usual case: inside a window, the same content */
            DcTdClu& c = cl[i];
            if (!dc_td_in(t, c.w)) continue;
            if (fresh(c.epoch, ep)) return;
            if (key(page, c.w) == c.key) { c.epoch = ep; return; }
            cl.erase(cl.begin() + (long)i);                       /* another picture lies there now: that window is over */
            break;
        }
        /* it grows a window: the windows and lines of this page it meets, of the same content, join it - again while it grows */
        DcTdClu m{ t, 0, ep, -1, frame, true, {} };
        bool joined = false;
        for (bool more = true; more; ) {
            more = false;
            for (size_t i = 0; i < cl.size(); ) {
                DcTdClu& c = cl[i];
                if (!dc_td_meet(c.w, m.w)) { i++; continue; }
                if (!fresh(c.epoch, ep) && key(page, c.w) != c.key) { cl.erase(cl.begin() + (long)i); continue; }
                m.w = dc_td_join(m.w, c.w);
                if (c.line >= 0) m.over.push_back(c.line);
                m.over.insert(m.over.end(), c.over.begin(), c.over.end());
                cl.erase(cl.begin() + (long)i);
                more = joined = true;
            }
            const auto b = by.find(page);
            if (b == by.end()) continue;
            for (int li : b->second) {
                DcTdLine& l = lines[(size_t)li];
                if (!l.alive || !dc_td_meet(l.w, m.w)) continue;
                bool had = false;
                for (int o : m.over) if (o == li) { had = true; break; }
                if (had || !line_valid(l, ep, key)) continue;
                m.w = dc_td_join(m.w, l.w);
                m.over.push_back(li);
                more = joined = true;
            }
        }
        m.key = key(page, m.w);
        if (joined && m.over.size() == 1 && dc_td_same(lines[(size_t)m.over[0]].w, m.w) && lines[(size_t)m.over[0]].key == m.key) {
            m.line = m.over[0];                                   /* the line there already shows it: nothing to write */
            m.over.clear();
            m.dirty = false;
        }
        if (m.dirty) dirty.insert(page);
        cl.push_back(std::move(m));
    }

    /* a name for a new picture: <room>/tpXXXX_cxN_cyN_uA-B_vC-D.png, _2, _3 ... when taken; free(rel) - no such file */
    template <class Free> std::string name(const std::string& room, uint64_t page, const DcTdWin& w, Free& free) {
        char b[96];
        std::snprintf(b, sizeof b, "tp%04X_cx%u_cy%u_u%d-%d_v%d-%d", (unsigned)(page >> 32), (unsigned)(page >> 16) & 0xFFFFu,
                      (unsigned)page & 0xFFFFu, w.u0, w.u1, w.v0, w.v1);
        const std::string base = room + "/" + b;
        for (int n = 1; ; n++) {
            const std::string rel = n == 1 ? base + ".png" : base + "_" + std::to_string(n) + ".png";
            if (!names.count(lower(rel)) && free(rel)) { names.insert(lower(rel)); return rel; }
        }
    }

    /* the windows that did not grow for `settle` frames: a line for each (wrote - the caller writes its PNG), or the line
     * that shows it already; lines of smaller windows they hold go (gone - the caller removes the files of this run).
     * room - the folder of new pictures. Returns whether index.txt changed */
    template <class Key, class Free> bool flush(unsigned ep, uint32_t frame, const std::string& room, Key& key, Free& free,
                                                std::vector<int>& wrote, std::vector<int>& gone) {
        bool changed = false;
        for (auto p = dirty.begin(); p != dirty.end(); ) {
            const uint64_t page = *p;
            std::vector<DcTdClu>& cl = clu[page];
            bool wait = false;
            for (size_t i = 0; i < cl.size(); ) {
                DcTdClu& c = cl[i];
                if (!c.dirty) { i++; continue; }
                if (frame - c.grown < settle) { wait = true; i++; continue; }
                if (!fresh(c.epoch, ep)) {
                    if (key(page, c.w) != c.key) { cl.erase(cl.begin() + (long)i); continue; }   /* went before it settled */
                    c.epoch = ep;
                }
                int at = -1;
                const auto b = by.find(page);
                if (b != by.end())
                    for (int li : b->second) {
                        const DcTdLine& l = lines[(size_t)li];
                        if (l.alive && l.key == c.key && dc_td_same(l.w, c.w)) { at = li; break; }
                    }
                if (at < 0) {
                    at = (int)lines.size();
                    lines.push_back(DcTdLine{ page, c.w, c.key, name(room, page, c.w, free), true, true, ep, true });
                    by[page].push_back(at);
                    wrote.push_back(at);
                    changed = true;
                }
                for (int o : c.over)
                    if (o != at && lines[(size_t)o].alive) { lines[(size_t)o].alive = false; gone.push_back(o); changed = true; }
                c.over.clear();
                c.line = at;
                c.dirty = false;
                i++;
            }
            p = wait ? std::next(p) : dirty.erase(p);
        }
        return changed;
    }

    int alive() const {
        int n = 0;
        for (const DcTdLine& l : lines) n += l.alive ? 1 : 0;
        return n;
    }

    std::string index_text() const {
        std::string s = "# Dino Crisis ME - the textures the game drew (texdump). A line: tp cx cy u0 v0 u1 v1 key path, as in\r\n"
                        "# textures\\index.txt of a mod. Copy this folder to mods\\<your pack>\\textures (the pack with a mod.json), draw\r\n"
                        "# over the PNGs keeping their names, 2, 4 ... times bigger. A picture lies in the folder of the room the game\r\n"
                        "# first drew it in.\r\n";
        char b[128];
        for (const DcTdLine& l : lines) {
            if (!l.alive) continue;
            std::snprintf(b, sizeof b, "%x %u %u %d %d %d %d %016llX ", (unsigned)(l.page >> 32), (unsigned)(l.page >> 16) & 0xFFFFu,
                          (unsigned)l.page & 0xFFFFu, l.w.u0, l.w.v0, l.w.u1, l.w.v1, (unsigned long long)l.key);
            s += b;
            s += l.rel;
            s += "\r\n";
        }
        return s;
    }
};
