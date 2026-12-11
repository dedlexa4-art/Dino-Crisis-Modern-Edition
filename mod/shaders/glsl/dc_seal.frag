#version 460
// 11.12.2026: THE CRACKS BETWEEN THE POLYGONS (gpu_vk_raster.cpp seal_run; player, screens of 11.12.2026: "black pixels near the
// halo" - dotted lines and arcs on the lit walls by the lamps, and grey dashes on the dark ones). A vertex the game worked out
// itself (the middle of an edge it cut in two, a ring of the light's patch) finds no exact PGXP point and comes in whole pixels;
// its neighbour comes with the exact one, and the two polygons part by a fraction of a pixel. In the gap no polygon drew: the
// background pass (dc_bg.frag) shows the 1x picture there, without depth - and the room mist took such a pixel for the far end of
// the room (dark specks on a lit wall, grey dashes on a dark one), the haze and SSAO for nothing at all.
// Here, right after the main pass, a pixel of the background (its alpha 0.25 - dc_bg.frag, bit 23 of the flags) with the 3D on
// both of its sides along a line, the gap at most G pixels wide (a.w: 1 in a frame of 1x, 2 up to 4.5x, 3 above - a crack is a
// fraction of a pixel of the game, so it widens with the frame), takes the 3D's colour between those sides (the nearest gaps;
// equal gaps - their mean) and its mask. The depth of such a pixel - in the z pass of SSAO (dc_ssao_z*.frag, the same
// rule by the depth). Every other pixel stays as it is; the alpha of the background goes back to 1, as it was.
// The alpha out: the mask when a pass after this one reads it (a.x = 1), else 1 - the screen draws the frame with its alpha.
layout(binding = 0) uniform sampler2D src;           // the copy of the frame (bg_copy)
layout(push_constant) uniform PC {
    vec4 a;            // x - 1: keep the mask in the alpha, 0: alpha 1; yz - the frame's width and height (pixels); w - G (1..3)
} pc;
layout(location = 0) out vec4 o;

bool isBg(float al) { return abs(al - 0.25) < 0.06; }   // the background: no opaque polygon drew here
bool isSolid(float al) { return al >= 0.5; }            // an opaque polygon of the 3D (dc_raster.frag aoMaskOut: 1, or 0.5..1)
// a side: the 3D at q, inside the frame's own area (the target can be larger - beyond the area is no side)
bool solidAt(const ivec2 q, const ivec2 hi, out vec4 c) {
    c = vec4(0.0);
    if (any(lessThan(q, ivec2(0))) || any(greaterThan(q, hi))) return false;
    c = texelFetch(src, q, 0);
    return isSolid(c.a);
}

void main() {
    const ivec2 p = ivec2(gl_FragCoord.xy), hi = ivec2(pc.a.yz + 0.5) - 1;
    const vec4 t = texelFetch(src, p, 0);
    const bool keep = pc.a.x > 0.5;
    const int G = clamp(int(pc.a.w + 0.5), 1, 3);
    if (!isBg(t.a)) { o = vec4(t.rgb, keep ? t.a : 1.0); return; }
    // along four lines through the pixel (across, down, two diagonals): the nearest opaque 3D on each side within G steps
    const ivec2 D[4] = ivec2[4](ivec2(1, 0), ivec2(0, 1), ivec2(1, 1), ivec2(1, -1));
    int best = 99;
    vec4 acc = vec4(0.0);
    float n = 0.0;
    for (int k = 0; k < 4; k++) {
        int k1 = 0, k2 = 0;
        vec4 c1 = vec4(0.0), c2 = vec4(0.0);
        for (int s = 1; s <= G; s++) {
            vec4 q;
            if (k1 == 0 && solidAt(p - D[k] * s, hi, q)) { k1 = s; c1 = q; }
            if (k2 == 0 && solidAt(p + D[k] * s, hi, q)) { k2 = s; c2 = q; }
        }
        if (k1 == 0 || k2 == 0 || k1 + k2 > G + 1) continue;
        const vec4 c = (c1 * float(k2) + c2 * float(k1)) / float(k1 + k2);   // between the sides, by the distance
        const int g = k1 + k2;
        if (g < best) { best = g; acc = c; n = 1.0; }
        else if (g == best) { acc += c; n += 1.0; }
    }
    if (n > 0.0) {
        acc /= n;
        o = vec4(acc.rgb, keep ? max(acc.a, 0.5) : 1.0);
    } else {
        o = vec4(t.rgb, 1.0);                          // the background where the 3D does not close around it: as before
    }
}
