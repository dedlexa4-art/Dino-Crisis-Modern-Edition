// 11.12.2026: THE CRACKS BETWEEN THE POLYGONS - their depth (dc_ssao_z.frag, dc_ssao_z2.frag; dc_seal.frag tells the cause).
// pc.par2.w = G, the widest gap in pixels (1..3, as the seal pass's), 0 - off (gpu_vk_raster.cpp seal_gap, DC_SEAL=0). A pixel
// without depth (d = 0: no polygon drew here) that is not flat on top (m >= 0.5: the background, or a crack the seal pass
// filled with the colour of the 3D) takes the depth between the 3D on its two sides along a line, the gap at most G pixels
// wide (the nearest gaps; equal gaps - their mean).
// d = 128 / w goes linearly along the screen within a polygon, so the mean by the distance is the plane between the two sides.
// The 3D here is d > 0 with m >= 0.5: the very pixels the seal pass took for the 3D (their alpha >= 0.5; the cracks it filled
// have no depth and do not count here, as they did not count there), so the depth goes exactly where the colour went. Where
// the seal pass did not run (MSAA, its pipeline lost) the depth alone: the mist, the haze and SSAO see the wall there, not the
// far end of the room. Only inside the frame's own area (rt.xy - the targets can be larger): a side beyond it is no side.
bool zsSolid(const ivec2 q, const ivec2 hi, out float d) {
    d = 0.0;
    if (any(lessThan(q, ivec2(0))) || any(greaterThan(q, hi))) return false;
    d = texelFetch(depthTex, q, 0).r;
    return d > 0.0 && texelFetch(colorTex, q, 0).a >= 0.5;
}
float zsFill(const ivec2 p, const int G) {
    const ivec2 hi = ivec2(pc.rt.xy + 0.5) - 1;
    const ivec2 D[4] = ivec2[4](ivec2(1, 0), ivec2(0, 1), ivec2(1, 1), ivec2(1, -1));
    int best = 99;
    float acc = 0.0, n = 0.0;
    for (int k = 0; k < 4; k++) {
        int k1 = 0, k2 = 0;
        float d1 = 0.0, d2 = 0.0;
        for (int s = 1; s <= G; s++) {
            float dq;
            if (k1 == 0 && zsSolid(p - D[k] * s, hi, dq)) { k1 = s; d1 = dq; }
            if (k2 == 0 && zsSolid(p + D[k] * s, hi, dq)) { k2 = s; d2 = dq; }
        }
        if (k1 == 0 || k2 == 0 || k1 + k2 > G + 1) continue;
        const float dl = (d1 * float(k2) + d2 * float(k1)) / float(k1 + k2);   // between the sides, by the distance
        const int g = k1 + k2;
        if (g < best) { best = g; acc = dl; n = 1.0; }
        else if (g == best) { acc += dl; n += 1.0; }
    }
    return n > 0.0 ? acc / n : 0.0;
}
