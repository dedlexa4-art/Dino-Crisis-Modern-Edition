// 03.12.2026: SMOOTH OUTLINES - THE BLEND OF A CELL OF TEXELS ALONG THE PICTURE'S DIAGONALS (player: "steps on lines, letters
// and outlines become straight lines, with no packs"; gfx.texedge - params.w bit 22). dc_raster.frag (the game's textures and
// the 2D screens it draws) and dc_bg.frag (the screen's background) share it.
// The plain blend of four texels makes every slanted line of the picture a row of steps once a texel covers many pixels. Here
// the 4 x 4 texels around the cell say along which diagonal the picture is alike (the sums of differences along "\" and "/",
// the middle pair twice): the cell is cut along that diagonal, linear in each half, so a slanted line stays a slope. Where
// no diagonal wins clearly (a flat place, noise, a straight edge, a corner of a box, a lone dot) the blend is the old one -
// the confidence goes from 0 to 1 between 15 % and 55 % of difference. The crispness (gfx.texsharp / gfx.screensharp)
// squeezes the slope too, but in the weights: each corner's colour group (the corners like it) as a whole, so the border
// between two colours narrows and stays straight (squeezing the place, as the old blend does, would bring the steps back),
// never narrower than a pixel. Transparent texels (the game's texel 0) are a colour of their own: cut-outs get slanted
// borders too.

// 04.12.2026 (player: "more frames on the Steam Deck"): THE WINDOW COMES A CORNER AT A TIME. The 4 x 4 held 16 texels at once
// (and the compiler kept the colours of the cell's four, decoded once, through all of it) on top of everything the raster's
// shader holds: 168 vector registers on RDNA2 (the Steam Deck's GPU) - 6 waves on a SIMD, where there were 12 before the
// outlines. Now the cell's four stay (raw); the twelve around them come in four groups of three - a corner of the window and
// its two neighbours on the cross (edgeGroup) - each gives its part of the diagonals' differences and is gone; the difference of
// two texels is a few integer operations on their 5-bit channels (edgeD): no colours to keep. The picture is the same.
//
// a texel's channels in lanes - r, g, b at bits 0, 10, 20
uint edgeL(const uint t) { return (t & 31u) | ((t & 0x3E0u) << 5) | ((t & 0x7C00u) << 10); }
// the difference of two raw texels: their colours' (0..248) differences summed; with alpha0 the game's texel 0 is transparent
// (textures) and against an opaque one the difference is the most there is (765); without - every texel is opaque (screens:
// there 0 is black)
float edgeD(const uint a, const uint b, const bool alpha0) {
    const uint v = (edgeL(a) | 0x20080200u) - edgeL(b);       // each lane: a - b + 512 (no borrow between the lanes)
    const float s = 8.0 * float(abs(int(v & 1023u) - 512) + abs(int((v >> 10) & 1023u) - 512) + abs(int(v >> 20) - 512));
    return (alpha0 && ((a == 0u) != (b == 0u))) ? 765.0 : s;  // a select, not a branch per pair
}
// the most the cell's four texels (t5 t6 / t9 t10) differ: a flat or merely noisy cell keeps the old blend
float edgeSpread(const uint t5, const uint t6, const uint t9, const uint t10, const bool alpha0) {
    return max(max(max(edgeD(t5, t6, alpha0), edgeD(t9, t10, alpha0)), max(edgeD(t5, t9, alpha0), edgeD(t6, t10, alpha0))),
               max(edgeD(t5, t10, alpha0), edgeD(t6, t9, alpha0)));
}
// The diagonals' differences: eb along "\", es along "/" - of every pair of neighbours along them in the 4 x 4 (rows of 4 from
// 0; the cell: 5 6 / 9 10), the cell's own pair twice: eb = 2 * edgeD(t5, t10), es = 2 * edgeD(t6, t9); then the window's four
// corners - edgeGroup with the corner texel c, its neighbour a in the corner's row and b in its column, each against the cell's
// texel next to it along the diagonal (cn, an, bn); back - the top-left and the bottom-right corners (those pairs lie along
// "\", the pair a - b along "/"; at the other two corners the other way round):
//   top-left     c = 0,  a = 1,  b = 4:   cn = 5,  an = 6,  bn = 9,  back
//   top-right    c = 3,  a = 2,  b = 7:   cn = 6,  an = 5,  bn = 10
//   bottom-left  c = 12, a = 13, b = 8:   cn = 9,  an = 10, bn = 5
//   bottom-right c = 15, a = 14, b = 11:  cn = 10, an = 9,  bn = 6,  back
void edgeGroup(const uint c, const uint a, const uint b, const uint cn, const uint an, const uint bn, const bool back,
               const bool alpha0, inout float eb, inout float es) {
    const float m = edgeD(c, cn, alpha0) + edgeD(a, an, alpha0) + edgeD(b, bn, alpha0), x = edgeD(a, b, alpha0);
    if (back) { eb += m; es += x; } else { es += m; eb += x; }
}
// The weights of t5, t6, t9, t10 (summing to 1) from the diagonals' differences eb, es; d: the place in the cell (0..1, not
// squeezed); wd: the old blend's squeeze (1 - none); lmax: texels in a pixel; amount: 0..1 of the new blend
vec4 edgeWeights(const float eb, const float es, const uint t5, const uint t6, const uint t9, const uint t10, const bool alpha0,
                 const vec2 d, const float wd, const float lmax, const float amount) {
    const vec2 ds = (wd < 1.0) ? clamp((d - 0.5) / wd + 0.5, 0.0, 1.0) : d;
    const vec4 wb = vec4((1.0 - ds.x) * (1.0 - ds.y), ds.x * (1.0 - ds.y), (1.0 - ds.x) * ds.y, ds.x * ds.y);
    if (amount <= 0.0) return wb;
    const float r = (es - eb) / (es + eb + 96.0);   // > 0: alike along "\" - the cut from t5 to t10
    const float conf = amount * smoothstep(0.15, 0.55, abs(r));
    if (conf <= 0.0) return wb;
    vec4 wt;
    if (r > 0.0) wt = (d.x >= d.y) ? vec4(1.0 - d.x, d.x - d.y, 0.0, d.y) : vec4(1.0 - d.y, 0.0, d.y - d.x, d.x);
    else         wt = (d.x + d.y <= 1.0) ? vec4(1.0 - d.x - d.y, d.x, d.y, 0.0)
                                         : vec4(0.0, 1.0 - d.y, 1.0 - d.x, d.x + d.y - 1.0);
    const float wdE = clamp(max(wd, 1.41421356 * lmax), 0.05, 1.0);
    if (wdE < 1.0) {
        // the likeness of two corners (1 - one colour, 0 - other), each pair once; the texels in the other order than in
        // edgeSpread, so the compiler takes them anew here and keeps nothing of edgeSpread through the window (registers)
        const float s01 = 1.0 - smoothstep(24.0, 96.0, edgeD(t6, t5, alpha0));
        const float s02 = 1.0 - smoothstep(24.0, 96.0, edgeD(t9, t5, alpha0));
        const float s03 = 1.0 - smoothstep(24.0, 96.0, edgeD(t10, t5, alpha0));
        const float s12 = 1.0 - smoothstep(24.0, 96.0, edgeD(t9, t6, alpha0));
        const float s13 = 1.0 - smoothstep(24.0, 96.0, edgeD(t10, t6, alpha0));
        const float s23 = 1.0 - smoothstep(24.0, 96.0, edgeD(t10, t9, alpha0));
        const vec4 g = wt + vec4(wt.y * s01 + wt.z * s02 + wt.w * s03, wt.x * s01 + wt.z * s12 + wt.w * s13,   // the weight of
                                 wt.x * s02 + wt.y * s12 + wt.w * s23, wt.x * s03 + wt.y * s13 + wt.z * s23);  // each colour group
        vec4 sq = vec4(0.0);
        for (int a = 0; a < 4; a++) sq[a] = (g[a] > 1e-4) ? wt[a] * clamp((g[a] - 0.5) / wdE + 0.5, 0.0, 1.0) / g[a] : 0.0;
        const float tot = sq.x + sq.y + sq.z + sq.w;
        if (tot > 1e-4) wt = sq / tot;
    }
    return mix(wb, wt, conf);
}
