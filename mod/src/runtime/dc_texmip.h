/* dc_texmip.h - the mip levels of a picture from mods, made by the thread that decodes it (30.11.2026).
 *
 * Before, the GPU blitted each level from the one above (gpu_vk_raster.cpp trep_frame_upload) in an R8G8B8A8_UNORM image:
 *   - the average of the stored sRGB numbers, not of the light: fine bright detail went darker with distance;
 *   - the average of the alpha as it is: the shader keeps a texel of a picture from mods at alpha >= 0.5, so bars, nets and
 *     leaves thinned out level by level and were gone far away;
 *   - the colour of transparent texels (black, as a PNG usually keeps them) went into the levels and into the edge.
 * Now the whole chain is made here on the CPU and the GPU only copies it:
 *   - the average is taken in linear light (sRGB -> linear -> average -> sRGB);
 *   - a picture whose alpha is a mask (`cut`: the game's textures, the pictures of models; not screens - they draw without
 *     alpha): the colour is weighted by alpha; fully transparent texels take the colour of their neighbours, so the bilinear
 *     filter does not mix a dark fringe into the edge; each level keeps the share of kept texels (alpha >= 0.5) of level 0
 *     (I. Castano, "Computing Alpha Mipmaps", 2010);
 *   - any size: a texel of the next level averages exactly the area it covers (odd sides too).
 * Levels lie one after another, 4 bytes a pixel, the sides halved and rounded down to 1 as Vulkan counts them; dropping
 * level 0 leaves the chain of the picture twice smaller (trep_halve). */
#ifndef DC_TEXMIP_H
#define DC_TEXMIP_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <vector>

/* levels of a w x h picture, down to 1 x 1 */
static inline int dc_mip_levels(int w, int h) {
    int n = 1;
    for (int d = w > h ? w : h; d > 1; d >>= 1) n++;
    return n;
}

/* bytes of the whole chain */
static inline size_t dc_mip_bytes(int w, int h) {
    size_t n = 0;
    for (int m = dc_mip_levels(w, h); m > 0; m--) {
        n += (size_t)w * (size_t)h * 4;
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    return n;
}

struct DcMipLut {
    float lin[256];             /* sRGB byte -> linear light */
    uint8_t enc[65536];         /* linear light in 1/65535 steps -> sRGB byte, rounded */
    DcMipLut() {
        for (int i = 0; i < 256; i++) {
            const double c = i / 255.0;
            lin[i] = (float)(c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4));
        }
        for (int i = 0; i < 65536; i++) {
            const double x = i / 65535.0, s = x <= 0.0031308 ? x * 12.92 : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
            enc[i] = (uint8_t)(s * 255.0 + 0.5);
        }
    }
};
static inline const DcMipLut& dc_mip_lut(void) { static const DcMipLut t; return t; }   /* made once, on first use */
static inline uint8_t dc_mip_enc(const DcMipLut& L, float x) {
    x = x > 0.f ? (x < 1.f ? x : 1.f) : 0.f;
    return L.enc[(int)(x * 65535.f + 0.5f)];
}

/* the texels of one side that a texel of the next level covers: from i0, n of them, each with the share of its area */
struct DcMipTap { int i0, n; float w[4]; };
static inline void dc_mip_taps(int src, int dst, std::vector<DcMipTap>& t) {
    t.resize((size_t)dst);
    const double s = (double)src / (double)dst;          /* 2 .. 3: the side is halved and rounded down */
    for (int x = 0; x < dst; x++) {
        const double a = x * s, b = (x + 1) * s;
        DcMipTap& p = t[(size_t)x];
        p.i0 = (int)a; p.n = 0;
        for (int i = p.i0; i < src && i < b && p.n < 4; i++) {
            const double lo = i > a ? i : a, hi = i + 1 < b ? i + 1 : b;
            p.w[p.n++] = (float)((hi - lo) / s);
        }
    }
}

/* fully transparent texels (alpha 0) take the colour of their eight neighbours weighted by alpha, in linear light. px - RGBA,
 * al - alpha of texel i at al[i * as]. In place: only the colour of texels at alpha 0 changes, and only that of texels above
 * 0 is read. */
static inline void dc_mip_fill(uint8_t* px, const uint8_t* al, int as, int w, int h, const DcMipLut& L) {
    for (int y = 0; y < h; y++) {
        const bool midY = y > 0 && y + 1 < h;
        for (int x = 0; x < w; x++) {
            const size_t i = (size_t)y * w + x;
            if (al[i * as]) continue;
            if (midY && x > 0 && x + 1 < w) {                  /* inside: all eight are there - transparent around, nothing to do */
                const size_t u = i - (size_t)w, d = i + (size_t)w;
                if (!(al[(u - 1) * as] | al[u * as] | al[(u + 1) * as] | al[(i - 1) * as] | al[(i + 1) * as] |
                      al[(d - 1) * as] | al[d * as] | al[(d + 1) * as])) continue;
            }
            float r = 0.f, g = 0.f, b = 0.f, s = 0.f;
            for (int dy = -1; dy <= 1; dy++) {
                const int yy = y + dy;
                if (yy < 0 || yy >= h) continue;
                for (int dx = -1; dx <= 1; dx++) {
                    const int xx = x + dx;
                    if ((dx == 0 && dy == 0) || xx < 0 || xx >= w) continue;
                    const size_t j = (size_t)yy * w + xx;
                    const float a = (float)al[j * as];
                    if (a <= 0.f) continue;
                    const uint8_t* q = px + j * 4;
                    r += a * L.lin[q[0]]; g += a * L.lin[q[1]]; b += a * L.lin[q[2]]; s += a;
                }
            }
            if (s <= 0.f) continue;
            uint8_t* o = px + i * 4;
            o[0] = dc_mip_enc(L, r / s); o[1] = dc_mip_enc(L, g / s); o[2] = dc_mip_enc(L, b / s);
        }
    }
}

/* the next level: src(x, y, c) gives a texel of the level above (c[0..2] linear colour, c[3] alpha 0..1); dst - RGBA of the
 * new level, ua - its alpha as averaged (the next level is made from it; dst alpha may be scaled after) */
template <class Src>
static void dc_mip_level(const Src& src, int mw, int mh, int nw, int nh, bool cut, const DcMipLut& L, uint8_t* dst,
                         uint8_t* ua, std::vector<DcMipTap>& tx, std::vector<DcMipTap>& ty) {
    dc_mip_taps(mw, nw, tx);
    dc_mip_taps(mh, nh, ty);
    float c[4];
    for (int y = 0; y < nh; y++) {
        const DcMipTap& Y = ty[(size_t)y];
        for (int x = 0; x < nw; x++) {
            const DcMipTap& X = tx[(size_t)x];
            float pr = 0.f, pg = 0.f, pb = 0.f, a = 0.f, ur = 0.f, ug = 0.f, ub = 0.f;
            for (int j = 0; j < Y.n; j++)
                for (int i = 0; i < X.n; i++) {
                    src(X.i0 + i, Y.i0 + j, c);
                    const float w = Y.w[j] * X.w[i], wa = w * c[3];
                    pr += wa * c[0]; pg += wa * c[1]; pb += wa * c[2]; a += wa;
                    ur += w * c[0]; ug += w * c[1]; ub += w * c[2];
                }
            if (cut && a > 0.f) { ur = pr / a; ug = pg / a; ub = pb / a; }
            const size_t k = (size_t)y * nw + x;
            uint8_t* d = dst + k * 4;
            d[0] = dc_mip_enc(L, ur); d[1] = dc_mip_enc(L, ug); d[2] = dc_mip_enc(L, ub);
            const int a8 = (int)(a * 255.f + 0.5f);
            d[3] = ua[k] = (uint8_t)(a8 < 0 ? 0 : a8 > 255 ? 255 : a8);
        }
    }
}

/* COVERAGE - the share of a level's area the shader keeps (alpha >= 0.5) as the GPU filters it, bilinearly: 4 x 4 points in
 * each cell between four texel centres (Castano). A count of texels is not enough: a bar one texel wide on level 0 is half
 * as strong on level 1 and a quarter on level 2 - kept on every second texel or on none, never as thin as it is.
 * The points of one cell (corners a b / c d, alpha 0..1) that are kept, of 16. */
static inline int dc_mip_cov_cell(float a, float b, float c, float d) {
    const float lo = fminf(fminf(a, b), fminf(c, d)), hi = fmaxf(fmaxf(a, b), fmaxf(c, d));
    if (lo >= 0.5f) return 16;
    if (hi < 0.5f) return 0;
    static const float F[4] = { 0.125f, 0.375f, 0.625f, 0.875f };
    int n = 0;
    for (int j = 0; j < 4; j++) {
        const float l = a + (c - a) * F[j], r = b + (d - b) * F[j];
        for (int i = 0; i < 4; i++) n += l + (r - l) * F[i] >= 0.5f;
    }
    return n;
}
/* the corners of the cell at texel (x, y): it and its right, lower and lower right neighbours (clamped, as the sampler) */
static inline uint32_t dc_mip_cov_corners(const uint8_t* al, int as, int w, int h, int x, int y) {
    const size_t i = (size_t)y * w + x, dx = x + 1 < w ? 1 : 0, dy = y + 1 < h ? (size_t)w : 0;
    return (uint32_t)al[i * as] | (uint32_t)al[(i + dx) * as] << 8 | (uint32_t)al[(i + dy) * as] << 16 |
           (uint32_t)al[(i + dy + dx) * as] << 24;
}
/* the coverage of an alpha (texel i at al[i * as]) stored times s - rounded to a byte, 255 at most, as dc_mip_cover writes
 * it. Cells with four equal corners (most of a picture) are counted at once by their alpha; of the others, in a level of
 * more than DC_MIP_COV_CELLS cells, a fixed spread of that many cells is looked at (noisy alpha: milliseconds, not a second) */
#define DC_MIP_COV_CELLS 65536
struct DcMipCov {
    double uni[256];                    /* cells with four corners of this alpha */
    std::vector<uint32_t> mix;          /* corners of the other cells looked at */
    double mixW, cells;                 /* how many cells each of them stands for; all cells */
    DcMipCov(const uint8_t* al, int as, int w, int h) : mixW(1.0), cells((double)w * (double)h) {
        for (int a = 0; a < 256; a++) uni[a] = 0.0;
        const bool all = cells <= DC_MIP_COV_CELLS;
        const uint32_t cut = all ? 0xFFFFFFFFu : (uint32_t)(4294967295.0 * DC_MIP_COV_CELLS / cells);
        if (!all) mixW = cells / DC_MIP_COV_CELLS;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const uint32_t q = dc_mip_cov_corners(al, as, w, h, x, y);
                if (q == (q & 255) * 0x01010101u) { uni[q & 255] += 1.0; continue; }
                if (!all && ((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u) * 2654435761u > cut) continue;
                mix.push_back(q);
            }
    }
    static float stored(uint32_t a, float s) {          /* alpha 0..1 as stored after the scale */
        const float v = floorf((float)a * s + 0.5f);
        return (v < 255.f ? v : 255.f) * (1.f / 255.f);
    }
    double at(float s) const {
        float t[256];
        double k = 0.0;
        for (int a = 0; a < 256; a++) {
            t[a] = stored((uint32_t)a, s);
            if (uni[a] > 0.0 && t[a] >= 0.5f) k += uni[a] * 16.0;
        }
        long km = 0;
        for (uint32_t q : mix) km += dc_mip_cov_cell(t[q & 255], t[q >> 8 & 255], t[q >> 16 & 255], t[q >> 24]);
        return (k + (double)km * mixW) / (16.0 * cells);
    }
};
/* coverage of a picture's alpha as it is (level 0: the share every level keeps) */
static inline double dc_mip_cov0(const uint8_t* al, int as, int w, int h) { return DcMipCov(al, as, w, h).at(1.f); }
/* the alpha of a level times the scale that gives it the coverage `want` of level 0 (bisection, 1/16 .. 16, to 0.2 % - finer
 * than a step of a byte at 0.5) */
static inline void dc_mip_cover(uint8_t* dst, const uint8_t* ua, int w, int h, double want) {
    const DcMipCov C(ua, 1, w, h);
    float lo = -4.f, hi = 4.f;                           /* log2 of the scale */
    if (C.at(1.f) == want) return;
    for (int it = 0; it < 12; it++) {
        const float mid = 0.5f * (lo + hi);
        if (C.at(exp2f(mid)) < want) lo = mid; else hi = mid;
    }
    /* coverage steps (a small level: a few cells): the side of the step nearer to `want` */
    const float s = want - C.at(exp2f(lo)) < C.at(exp2f(hi)) - want ? exp2f(lo) : exp2f(hi);
    const size_t n = (size_t)w * (size_t)h;
    for (size_t i = 0; i < n; i++) dst[i * 4 + 3] = (uint8_t)(DcMipCov::stored(ua[i], s) * 255.f + 0.5f);
}

/* rgba: a w x h picture, RGBA8, sRGB colour, alpha not premultiplied. On return - the whole chain, level 0 first (its fully
 * transparent texels coloured from their neighbours when cut); the number of levels, 0 - not a picture of that size. */
static inline int dc_mip_chain(std::vector<uint8_t>& rgba, int w, int h, bool cut) {
    if (w <= 0 || h <= 0 || rgba.size() != (size_t)w * (size_t)h * 4) return 0;
    const DcMipLut& L = dc_mip_lut();
    const int levels = dc_mip_levels(w, h);
    const size_t n0 = (size_t)w * (size_t)h;
    rgba.resize(dc_mip_bytes(w, h));                      /* the decode thread reserved the room: no copy */
    uint8_t* const base = rgba.data();
    double want = -1.0;                                   /* coverage of level 0; < 0 - its alpha is not a mask */
    if (cut) {
        size_t keep = 0, solid = 0;
        for (size_t i = 0; i < n0; i++) { const uint8_t a = base[i * 4 + 3]; keep += a >= 128; solid += a == 255; }
        if (solid < n0) dc_mip_fill(base, base + 3, 4, w, h, L);
        if (keep > 0 && solid < n0) want = dc_mip_cov0(base + 3, 4, w, h);
    }
    std::vector<uint8_t> uaUp, ua;
    std::vector<DcMipTap> tx, ty;
    size_t off = 0;
    int mw = w, mh = h;
    for (int m = 1; m < levels; m++) {
        const int nw = mw > 1 ? mw / 2 : 1, nh = mh > 1 ? mh / 2 : 1;
        const size_t next = off + (size_t)mw * (size_t)mh * 4, n = (size_t)nw * (size_t)nh;
        const uint8_t* sp = base + off;
        const uint8_t* sa = m == 1 ? sp + 3 : uaUp.data();   /* level 0 - its own alpha; below - the alpha as averaged */
        const int as = m == 1 ? 4 : 1, sw = mw;
        ua.resize(n);
        dc_mip_level([&](int x, int y, float* c) {
                         const size_t i = (size_t)y * sw + x;
                         const uint8_t* q = sp + i * 4;
                         c[0] = L.lin[q[0]]; c[1] = L.lin[q[1]]; c[2] = L.lin[q[2]]; c[3] = sa[i * as] * (1.f / 255.f);
                     }, mw, mh, nw, nh, cut, L, base + next, ua.data(), tx, ty);
        if (cut) {
            dc_mip_fill(base + next, ua.data(), 1, nw, nh, L);
            if (want > 0.0) dc_mip_cover(base + next, ua.data(), nw, nh, want);
        }
        uaUp.swap(ua);
        off = next; mw = nw; mh = nh;
    }
    return levels;
}

/* 02.12.2026: a picture of data, not of colour - the normal map of a pack (_n.png): its levels average the stored numbers as
 * they are, the area each texel covers as above, no light and no alpha weighting (the shader normalizes the averaged normal).
 * The chain as dc_mip_chain lays it; the number of levels, 0 - not a picture of that size. */
static inline int dc_mip_chain_raw(std::vector<uint8_t>& rgba, int w, int h) {
    if (w <= 0 || h <= 0 || rgba.size() != (size_t)w * (size_t)h * 4) return 0;
    const int levels = dc_mip_levels(w, h);
    rgba.resize(dc_mip_bytes(w, h));
    uint8_t* const base = rgba.data();
    std::vector<DcMipTap> tx, ty;
    size_t off = 0;
    int mw = w, mh = h;
    for (int m = 1; m < levels; m++) {
        const int nw = mw > 1 ? mw / 2 : 1, nh = mh > 1 ? mh / 2 : 1;
        const size_t next = off + (size_t)mw * (size_t)mh * 4;
        const uint8_t* sp = base + off;
        dc_mip_taps(mw, nw, tx);
        dc_mip_taps(mh, nh, ty);
        for (int y = 0; y < nh; y++) {
            const DcMipTap& Y = ty[(size_t)y];
            for (int x = 0; x < nw; x++) {
                const DcMipTap& X = tx[(size_t)x];
                float c[4] = { 0.f, 0.f, 0.f, 0.f };
                for (int j = 0; j < Y.n; j++)
                    for (int i = 0; i < X.n; i++) {
                        const uint8_t* q = sp + ((size_t)(Y.i0 + j) * (size_t)mw + (size_t)(X.i0 + i)) * 4;
                        const float wgt = Y.w[j] * X.w[i];
                        c[0] += wgt * q[0]; c[1] += wgt * q[1]; c[2] += wgt * q[2]; c[3] += wgt * q[3];
                    }
                uint8_t* d = base + next + ((size_t)y * (size_t)nw + (size_t)x) * 4;
                for (int k = 0; k < 4; k++) { const int v = (int)(c[k] + 0.5f); d[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
            }
        }
        off = next; mw = nw; mh = nh;
    }
    return levels;
}

#endif /* DC_TEXMIP_H */
