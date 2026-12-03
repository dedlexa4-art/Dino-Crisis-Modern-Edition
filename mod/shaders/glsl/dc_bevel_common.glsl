// 07.12.2026: ROOM VOLUME (3) - EDGE BEVELS (player: "make the rooms and the doors more voluminous"; gfx.bevel - par2.w of the
// SSAO pass). dc_ssao_comp.frag and dc_ssao_comp2.frag (both steps) share it.
// The game's rooms are flat polygons meeting at hard creases, and a crease is lit exactly like the faces on its two sides: the
// outer edge of a crate, a door frame, a step, a pillar's corner do not catch the light as a real edge does. Here the depth of
// the finished frame finds the creases: on a plane 1/w is linear across the screen, so its second difference across a pixel
// (w0/wa + w0/wb - 2, along x and along y) is zero on every plane and on every seam between two polygons of one plane, and it
// is not zero only where the surface bends. Divided by the step's size in the picture it is the bend itself (-2 tan(p) for a
// right-angled ridge whose faces are tilted by p, 45 degrees seen face on): a ridge (the middle nearer than its neighbours)
// catches a thin light, a groove gets a thin shade. The step is a few units of the room (DC_BEVEL_SIZE, 16), at least 1 and at
// most 6 pixels - a far edge is a hairline, a near one a few pixels, as a real chamfer. Soft bends (the facets of a low-poly
// creature, under ~35 degrees) are left alone, and so are silhouettes and steps of depth (bvAxis).
// Returns the multiplier of the pixel's colour, 1 - nothing. Needs zTex (binding 3, r = +w for the 3D world), wp, view, rt.

float bvW(ivec2 p) {
    p = clamp(p, ivec2(0), ivec2(pc.rt.xy) - 1);
    return texelFetch(zTex, p, 0).r;
}
// One axis: the profile of w0 / w over 2P + 1 pixels (P = the largest step + 1), and the bend at three steps (the full one, 0.6
// and 0.3 of it: a pixel nearer the crease is seen by more of them, so the light falls off from the edge as on a rounded
// chamfer, not a flat stripe). Nothing where the profile leaves the world, or has a STEP: one jump between two neighbouring
// pixels that stands out from the slopes on both its sides. The game's decals, blood and shadows lie on our surfaces with
// their own depth, and the room's body is drawn a hair further back than what stands on it (pt_renderer.c, DC_ROOM_ZBIAS): at
// a few pixels such a step measures like a bend, and without this the edge of every shadow would be outlined. A crease has
// one change of slope, never a lone jump.
void bvAxis(ivec2 ip, ivec2 dir, float r, float n1, float w0, inout float ridge, inout float groove) {
    int S = int(clamp(floor(r + 0.5), 1.0, 6.0)), P = S + 1;
    float q[15];                                           // w0 / w at -P..P, index i + 7
    for (int i = -P; i <= P; i++) {
        float w = bvW(ip + dir * i);
        if (w <= 0.0) return;                              // the empty, the interface: no edge of the room
        q[i + 7] = w0 / w;
    }
    for (int i = -P + 1; i <= P - 2; i++) {                // slopes before, at and after each pair of pixels
        float gm = q[i + 7] - q[i + 6], g0 = q[i + 8] - q[i + 7], gp = q[i + 9] - q[i + 8];
        float a = (g0 - gm) / n1, b = (g0 - gp) / n1;
        if (a * b > 0.0 && min(abs(a), abs(b)) > 0.5) return;
    }
    for (int k = 0; k < 3; k++) {
        float f = (k == 0) ? 1.0 : (k == 1) ? 0.6 : 0.3;
        int s = int(clamp(floor(r * f + 0.5), 1.0, float(S)));
        float c = (q[7 - s] + q[7 + s] - 2.0) / (float(s) * n1);
        c *= 1.0 - smoothstep(8.0, 14.0, abs(c));          // a silhouette: the depth jumps - not a crease
        // a ridge: c < 0; a groove: c > 0. From ~35 degrees (|c| 0.6) to a right angle (|c| 2) - full
        ridge  += smoothstep(0.6, 1.8, -c);
        groove += smoothstep(0.6, 1.8, c);
    }
}
float bevelMul(ivec2 ip, float w0, float k, float size) {
    if (k <= 0.0 || w0 <= 0.0) return 1.0;
    // pixels per draw unit, and the step: `size` units of the room at depth w0
    float pxX = pc.rt.x / pc.view.z, pxY = pc.rt.y / pc.view.w;
    float rx = size * pc.wp.w * pxX / w0, ry = size * pc.wp.z * pxY / w0;
    float fade = clamp(min(rx, ry) * 1.5, 0.0, 1.0);      // under a pixel: fades out, no flicker of far hairlines
    if (fade <= 0.0) return 1.0;
    float rX = 0.0, gX = 0.0, rY = 0.0, gY = 0.0;
    bvAxis(ip, ivec2(1, 0), rx, 1.0 / pxX / pc.wp.w, w0, rX, gX);   // one pixel in the picture over H, per axis
    bvAxis(ip, ivec2(0, 1), ry, 1.0 / pxY / pc.wp.z, w0, rY, gY);
    float ridge = max(rX, rY), groove = max(gX, gY);
    return 1.0 + k * fade * (0.45 * ridge - 0.30 * groove) * (1.0 / 3.0);
}
