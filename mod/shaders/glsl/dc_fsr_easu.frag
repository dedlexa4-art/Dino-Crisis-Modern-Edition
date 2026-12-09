#version 460
// 09.12.2026: FSR 1.0 - EASU, the Edge Adaptive Spatial Upsampling of AMD FidelityFX Super Resolution 1.0 (ffx_fsr1.h,
// Copyright (c) 2021 Advanced Micro Devices, Inc., MIT license - THIRD-PARTY.txt). gpu_vk_raster.cpp fsr_run: the finished
// frame of the raster (w x h, the top-left of its target) is upscaled to its place on the screen in pixels, which main.cpp
// draws 1:1 - in place of the bilinear stretch of SDL. A port of FsrEasuF (the 32-bit path) with texelFetch in place of the
// gathers: the frame's target is bigger than the frame, so its edge is clamped by hand (as CLAMP_TO_EDGE at the frame's own
// edge). The 12 taps around the output pixel's place in the frame:
//      b c
//    e f g h
//    i j k l
//      n o
// a direction and a length of the edge from the luma of the 2x2 nearest (f g j k, each with its cross), an anisotropic
// lanczos-like kernel turned along the edge, the result kept within the 2x2's own minimum and maximum (no rings).
// Alpha (1 on a finished frame) - bilinear of the four nearest.
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 con0;   // xy - frame / output size; zw - 0.5 * frame / output - 0.5 (an output pixel -> its place among the frame's texels)
    vec4 lim;    // xy - the frame's last texel (w - 1, h - 1)
} pc;
layout(location = 0) out vec4 o;

ivec2 g_lim;
vec4 tx(ivec2 q) { return texelFetch(src, clamp(q, ivec2(0), g_lim), 0); }

// the approximations of ffx_a.h, as FSR has them (its weights are tuned with them)
float rcpLo(float a) { return uintBitsToFloat(0x7ef07ebbu - floatBitsToUint(a)); }
float rsqLo(float a) { return uintBitsToFloat(0x5f347d74u - (floatBitsToUint(a) >> 1u)); }
float luma2(vec3 c) { return c.b * 0.5 + (c.r * 0.5 + c.g); }   // the luma times 2, in 2 FMA

// FsrEasuSetF: the direction ('+' differences around c) and the length (a reversal of the gradient -> 0), with the bilinear
// weight w of this one of the 2x2
//      a
//    b c d
//      e
void easuSet(inout vec2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE) {
    float dc = lD - lC, cb = lC - lB;
    float lenX = rcpLo(max(abs(dc), abs(cb)));
    float dirX = lD - lB;
    dir.x += dirX * w;
    lenX = clamp(abs(dirX) * lenX, 0.0, 1.0);
    lenX *= lenX;
    len += lenX * w;
    float ec = lE - lC, ca = lC - lA;
    float lenY = rcpLo(max(abs(ec), abs(ca)));
    float dirY = lE - lA;
    dir.y += dirY * w;
    lenY = clamp(abs(dirY) * lenY, 0.0, 1.0);
    lenY *= lenY;
    len += lenY * w;
}

// FsrEasuTapF: one tap - its offset turned along the edge and stretched, then the lanczos(2) approximation
//   (25/16 * (2/5 * x^2 - 1)^2 - (25/16 - 1)) * (lob * x^2 - 1)^2, without sin, rcp or sqrt
void easuTap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c) {
    vec2 v;
    v.x = off.x * dir.x + off.y * dir.y;
    v.y = off.x * (-dir.y) + off.y * dir.x;
    v *= len;
    float d2 = min(v.x * v.x + v.y * v.y, clp);   // at a corner 2 taps can be outside the window
    float wB = (2.0 / 5.0) * d2 - 1.0;
    float wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    wB = (25.0 / 16.0) * wB - (25.0 / 16.0 - 1.0);
    float w = wB * wA;
    aC += c * w;
    aW += w;
}

void main() {
    g_lim = ivec2(pc.lim.xy);
    vec2 pp = floor(gl_FragCoord.xy) * pc.con0.xy + pc.con0.zw;   // the place of the output pixel's centre in the frame
    vec2 fp = floor(pp);
    pp -= fp;
    ivec2 f0 = ivec2(fp);
    vec4 B = tx(f0 + ivec2(0, -1)), C = tx(f0 + ivec2(1, -1));
    vec4 E = tx(f0 + ivec2(-1, 0)), F = tx(f0), G = tx(f0 + ivec2(1, 0)), H = tx(f0 + ivec2(2, 0));
    vec4 I = tx(f0 + ivec2(-1, 1)), J = tx(f0 + ivec2(0, 1)), K = tx(f0 + ivec2(1, 1)), L = tx(f0 + ivec2(2, 1));
    vec4 N = tx(f0 + ivec2(0, 2)), O = tx(f0 + ivec2(1, 2));
    float bL = luma2(B.rgb), cL = luma2(C.rgb), eL = luma2(E.rgb), fL = luma2(F.rgb), gL = luma2(G.rgb), hL = luma2(H.rgb);
    float iL = luma2(I.rgb), jL = luma2(J.rgb), kL = luma2(K.rgb), lL = luma2(L.rgb), nL = luma2(N.rgb), oL = luma2(O.rgb);
    // the direction and the length, bilinear over the 2x2
    vec2 dir = vec2(0.0);
    float len = 0.0;
    easuSet(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    easuSet(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    easuSet(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    easuSet(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);
    // normalize the direction (approximately), none - along x
    vec2 dir2 = dir * dir;
    float dirR = dir2.x + dir2.y;
    bool zro = dirR < (1.0 / 32768.0);
    dirR = rsqLo(dirR);
    dirR = zro ? 1.0 : dirR;
    dir.x = zro ? 1.0 : dir.x;
    dir *= vec2(dirR);
    // the length from {0 to 2} to {0 to 1}, shaped with a square
    len = len * 0.5;
    len *= len;
    // the kernel stretched: 1 along the axes, up to sqrt(2) on a diagonal
    float stretch = (dir.x * dir.x + dir.y * dir.y) * rcpLo(max(abs(dir.x), abs(dir.y)));
    // anisotropy after the turn: x - 1 towards the stretch on edges, y - 1 towards 0.5 on edges
    vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    // the negative lobe: the window from +/- sqrt(2) to a little past 2 by the amount of edge
    float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    float clp = rcpLo(lob);   // the end of the window (distance^2)
    // the 2x2's minimum and maximum - the result stays within them
    vec3 min4 = min(min(F.rgb, G.rgb), min(J.rgb, K.rgb));
    vec3 max4 = max(max(F.rgb, G.rgb), max(J.rgb, K.rgb));
    vec3 aC = vec3(0.0);
    float aW = 0.0;
    easuTap(aC, aW, vec2( 0.0, -1.0) - pp, dir, len2, lob, clp, B.rgb);
    easuTap(aC, aW, vec2( 1.0, -1.0) - pp, dir, len2, lob, clp, C.rgb);
    easuTap(aC, aW, vec2(-1.0,  1.0) - pp, dir, len2, lob, clp, I.rgb);
    easuTap(aC, aW, vec2( 0.0,  1.0) - pp, dir, len2, lob, clp, J.rgb);
    easuTap(aC, aW, vec2( 0.0,  0.0) - pp, dir, len2, lob, clp, F.rgb);
    easuTap(aC, aW, vec2(-1.0,  0.0) - pp, dir, len2, lob, clp, E.rgb);
    easuTap(aC, aW, vec2( 1.0,  1.0) - pp, dir, len2, lob, clp, K.rgb);
    easuTap(aC, aW, vec2( 2.0,  1.0) - pp, dir, len2, lob, clp, L.rgb);
    easuTap(aC, aW, vec2( 2.0,  0.0) - pp, dir, len2, lob, clp, H.rgb);
    easuTap(aC, aW, vec2( 1.0,  0.0) - pp, dir, len2, lob, clp, G.rgb);
    easuTap(aC, aW, vec2( 1.0,  2.0) - pp, dir, len2, lob, clp, O.rgb);
    easuTap(aC, aW, vec2( 0.0,  2.0) - pp, dir, len2, lob, clp, N.rgb);
    vec3 c = min(max4, max(min4, aC * (1.0 / aW)));
    float a = mix(mix(F.a, G.a, pp.x), mix(J.a, K.a, pp.x), pp.y);
    o = vec4(c, a);
}
