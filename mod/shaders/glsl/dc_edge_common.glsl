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
// never narrower than a pixel. Transparent texels (w = 0) are a colour of their own: cut-outs get slanted borders too.

// the difference of two texels: rgb 0..255 in xyz, opacity in w; opaque against transparent - the most there is
float edgeDist(const vec4 a, const vec4 b) {
    return abs(a.w - b.w) > 0.5 ? 765.0 : dot(abs(a.xyz - b.xyz), vec3(1.0));
}
// p: the 4 x 4 texels around the cell, row by row (the cell: p[5], p[6], p[9], p[10]); d: the place in the cell (0..1, not
// squeezed); wd: the old blend's squeeze (1 - none); lmax: texels in a pixel; amount: 0..1 of the new blend. The weights of
// p[5], p[6], p[9], p[10], summing to 1
vec4 edgeWeights(const vec4 p[16], const vec2 d, const float wd, const float lmax, const float amount) {
    const vec2 ds = (wd < 1.0) ? clamp((d - 0.5) / wd + 0.5, 0.0, 1.0) : d;
    const vec4 wb = vec4((1.0 - ds.x) * (1.0 - ds.y), ds.x * (1.0 - ds.y), (1.0 - ds.x) * ds.y, ds.x * ds.y);
    if (amount <= 0.0) return wb;
    float eb = 0.0, es = 0.0;                       // differences along "\" and along "/"
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            const float k = (i == 1 && j == 1) ? 2.0 : 1.0;
            eb += k * edgeDist(p[j * 4 + i], p[(j + 1) * 4 + i + 1]);
            es += k * edgeDist(p[j * 4 + i + 1], p[(j + 1) * 4 + i]);
        }
    const float r = (es - eb) / (es + eb + 96.0);   // > 0: alike along "\" - the cut from p[5] to p[10]
    const float conf = amount * smoothstep(0.15, 0.55, abs(r));
    if (conf <= 0.0) return wb;
    vec4 wt;
    if (r > 0.0) wt = (d.x >= d.y) ? vec4(1.0 - d.x, d.x - d.y, 0.0, d.y) : vec4(1.0 - d.y, 0.0, d.y - d.x, d.x);
    else         wt = (d.x + d.y <= 1.0) ? vec4(1.0 - d.x - d.y, d.x, d.y, 0.0)
                                         : vec4(0.0, 1.0 - d.y, 1.0 - d.x, d.x + d.y - 1.0);
    const float wdE = clamp(max(wd, 1.41421356 * lmax), 0.05, 1.0);
    if (wdE < 1.0) {
        const vec4 c4[4] = vec4[4](p[5], p[6], p[9], p[10]);
        vec4 sq = vec4(0.0);
        for (int a = 0; a < 4; a++) {
            float g = 0.0;                          // the weight of a's colour group
            for (int b = 0; b < 4; b++) g += wt[b] * (1.0 - smoothstep(24.0, 96.0, edgeDist(c4[a], c4[b])));
            sq[a] = (g > 1e-4) ? wt[a] * clamp((g - 0.5) / wdE + 0.5, 0.0, 1.0) / g : 0.0;
        }
        const float tot = sq.x + sq.y + sq.z + sq.w;
        if (tot > 1e-4) wt = sq / tot;
    }
    return mix(wb, wt, conf);
}
