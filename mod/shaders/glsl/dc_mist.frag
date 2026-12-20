#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — THE ROOM MIST (09.12.2026, player: "1, 2 and 3" - a mist in the rooms: thicker near the floor, thinner higher up,
// with slowly drifting wisps; its colour from the room's own light; under the sky a low night ground mist in the moon's tint,
// indoors barely there; its strength by a slider; cheap on the Steam Deck). In the haze's addition pass, before the haze: every
// pixel once, no target of its own and no steps along the ray. The density falls as exp(-h / H) with the height h above the floor
// (gpu_vk_raster.cpp air_fill: mist1.x, mist1.y); below the floor it stays as at the floor (a pit fills with mist). The optical depth
// from the camera to the surface (zTex) is exact for that: the ray is straight, its height changes linearly. The wisps - noise
// drifting in the room's coordinates at two points of the ray where most of its mist lies; a long way through the mist averages
// them out. Output: rgb - the mist's own light (its colour x (1 - T)), a - its transmittance T; the pipeline makes the frame x T +
// rgb (gpu_vk_raster.cpp v_mkPipe, blend 2). Over the interface and text (zTex < 0) - nothing.
// 20.12.2026 (player: "try to implement the flashlight"): THE FLASHLIGHT'S BEAM - the light of Regina's flashlight that the dust in
// the air and the room mist scatter back to the eye (torchBeam below); it goes with this pass, with the mist off too.
#define DC_AIR_FLL
#include "dc_vol_common.glsl"
#include "dc_air_common.glsl"
layout(binding = 0) uniform sampler2D zTex;
layout(location = 0) out vec4 out_color;

// the mean of exp(-max(h, 0)) along a straight piece whose height (in units of H) goes from ha to hb
float mistAvg(float ha, float hb) {
    float lo = min(ha, hb), hi = max(ha, hb);
    if (hi <= 0.0) return 1.0;                                // all of it at the floor or below
    float below = (lo < 0.0) ? -lo / (hi - lo) : 0.0;         // its share below the floor - the density there as at the floor
    float a = max(lo, 0.0), k = hi - a;
    float m = (k < 1e-3) ? exp(-a) * (1.0 - 0.5 * k) : (exp(-a) - exp(-hi)) / k;
    return below + (1.0 - below) * m;
}
// where along a piece (0..1) the share q of its mist ends, the density along it as exp(-k s): k - its rise in units of H
float mistQ(float q, float k) {
    float kk = abs(k);
    if (kk < 1e-3) return q;
    float s = -log(1.0 - (k > 0.0 ? q : 1.0 - q) * (1.0 - exp(-kk))) / kk;
    return (k > 0.0) ? s : 1.0 - s;
}
// the wisps at the point r of the room, 0..1: a layer of noise drifting over the floor, its pattern shifted with the height (the
// layers slide over each other)
float wisp(vec3 r, float sc, vec2 off) {
    vec2 p = (r.xz - air.mist2.xy * pc.par2.y + vec2(1.3, 0.8) * r.y) * sc + off;
    return airNoise(p);
}

// ===== 20.12.2026: THE FLASHLIGHT'S BEAM =====
// The piece [lo, hi] of the ray o + d s (|d| = 1) inside the cone - apex P, axis a, c the cosine of its edge - on the cone's own
// side (not its mirror through the apex). A cone narrower than a half-space is convex: a straight line is in it along one piece.
bool torchSpan(vec3 o, vec3 d, vec3 P, vec3 a, float c, inout float lo, inout float hi) {
    vec3 w = o - P;
    float da = dot(d, a), wa = dot(w, a), c2 = c * c;
    float A = da * da - c2, B = 2.0 * (da * wa - c2 * dot(d, w)), C = wa * wa - c2 * dot(w, w);
    if (abs(da) < 1e-6) { if (wa < 0.0) return false; }       // its own side: wa + da s >= 0
    else if (da > 0.0) lo = max(lo, -wa / da);
    else hi = min(hi, -wa / da);
    if (hi <= lo) return false;
    if (abs(A) < 1e-6) {                                       // along the cone's edge: B s + C >= 0
        if (abs(B) < 1e-9) return C >= 0.0;
        if (B > 0.0) lo = max(lo, -C / B); else hi = min(hi, -C / B);
        return hi > lo;
    }
    float disc = B * B - 4.0 * A * C;
    if (A < 0.0) {                                             // flatter than the cone: in it between the roots
        if (disc <= 0.0) return false;
        float sq = sqrt(disc), r1 = (-B + sq) / (2.0 * A), r2 = (-B - sq) / (2.0 * A);
        lo = max(lo, min(r1, r2)); hi = min(hi, max(r1, r2));
        return hi > lo;
    }
    if (disc <= 0.0) return true;                              // steeper: outside the roots - one piece is the mirror's, cut above
    float sq = sqrt(disc), r1 = (-B - sq) / (2.0 * A), r2 = (-B + sq) / (2.0 * A);
    float aHi = min(hi, r1), bLo = max(lo, r2);
    bool okA = aHi > lo && wa + da * 0.5 * (lo + aHi) >= 0.0, okB = hi > bLo && wa + da * 0.5 * (bLo + hi) >= 0.0;
    if (okA && (!okB || aHi - lo >= hi - bLo)) { hi = aHi; return true; }
    if (okB) { lo = bLo; return true; }
    return false;
}
// The light the air scatters to the eye along the ray from oA along dA (the view of frame A) up to the depth tEnd: inside the cone
// and its reach only (torchSpan), a few samples on that piece with a step shifted by the pixel (interleaved noise). At each the
// light as on a surface - the cone's bright core and soft spill, the inverse square ending at its reach - times what scatters it:
// the dust (fla[3].y a unit) and the room mist there (its density at that height, by fla[3].z), times how much of it turns back
// to the eye (Henyey-Greenstein, slightly forward). No shadow, as the light on the surfaces.
vec3 torchBeam(vec3 oA, vec3 dA, float tEnd, vec2 fc, bool mistOn) {
    const vec4 F0 = air.fla[0], F1 = air.fla[1], F2 = air.fla[2], F3 = air.fla[3];
    float len = length(dA);
    vec3 d = dA / max(len, 1e-6);
    vec3 w = oA - F0.xyz;
    float b = dot(w, d), h = b * b - (dot(w, w) - F0.w * F0.w);
    if (h <= 0.0) return vec3(0.0);
    h = sqrt(h);
    float lo = max(0.0, -b - h), hi = min(tEnd * len, -b + h);   // in its reach, before the surface
    if (hi <= lo || !torchSpan(oA, d, F0.xyz, F1.xyz, F1.w, lo, hi)) return vec3(0.0);
    int n = int(F3.w + 0.5);
    float jit = fract(52.9829189 * fract(dot(fc, vec2(0.06711056, 0.00583715))));
    float ds = (hi - lo) / float(max(n, 1));
    float iH = 1.0 / max(air.mist1.y, 1.0), iR2 = 1.0 / (F0.w * F0.w), iH2 = 1.0 / max(F3.x * F3.x, 1.0);
    const float g = 0.25;
    float acc = 0.0;
    for (int i = 0; i < 24; i++) {
        if (i >= n) break;
        vec3 x = oA + d * (lo + (float(i) + jit) * ds);
        vec3 v = x - F0.xyz;
        float r2 = max(dot(v, v), 1.0);
        vec3 l = v * inversesqrt(r2);
        float sp = clamp((dot(l, F1.xyz) - F1.w) / max(F2.w - F1.w, 1e-4), 0.0, 1.0);
        float prof = 0.3 * smoothstep(0.0, 0.55, sp) + 0.7 * sp * sp * (3.0 - 2.0 * sp);
        float fw = max(1.0 - r2 * iR2, 0.0);
        float att = fw * fw / (1.0 + r2 * iH2);
        float sig = F3.y;
        if (mistOn) sig += F3.z * air.mist0.w * 0.001 * exp(-max((air.mist1.x - roomOf(x).y) * iH, 0.0));
        float ct = dot(l, -d);                                    // the cosine by which it turns back to the eye
        acc += sig * prof * att * (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * ct, 1.5);
    }
    return F2.rgb * (acc * ds);
}

void main() {
    ivec2 ip = ivec2(gl_FragCoord.xy);
    float zc = texelFetch(zTex, ip, 0).r;
    bool mistOn = air.mist0.w > 0.0 && sh.vcfg.w > 0.5, torchOn = air.fla[0].w > 0.0;   // 20.12.2026: or the flashlight's beam alone
    if (zc < 0.0 || !(mistOn || torchOn)) { out_color = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec3 oA, dA;
    airRay(vec2(ip) + 0.5, oA, dA);
    float tEnd = (zc > 0.0) ? zc : 20000.0;                   // nothing drawn there - the mist up to 20000 units
    vec3 beam = torchOn ? torchBeam(oA, dA, tEnd, gl_FragCoord.xy, mistOn) : vec3(0.0);
    if (!mistOn) { out_color = vec4(airVeil(beam, gl_FragCoord.y), 1.0); return; }
    vec3 rA = roomOf(oA), rB = roomOf(oA + dA * tEnd);
    float L = length(rB - rA);
    float iH = 1.0 / max(air.mist1.y, 1.0);
    float hA = (air.mist1.x - rA.y) * iH, hB = (air.mist1.x - rB.y) * iH;   // the heights above the floor (Y of the room points down)
    float tau = air.mist0.w * 0.001 * L * mistAvg(hA, hB);
    if (air.mist1.z > 0.0 && tau > 1e-4) {
        float k = max(hB, 0.0) - max(hA, 0.0);
        vec3 P1 = mix(rA, rB, mistQ(1.0 / 3.0, k)), P2 = mix(rA, rB, mistQ(2.0 / 3.0, k));
        float n = 0.6 * wisp(P1, air.mist2.z, vec2(0.0)) + 0.4 * wisp(P2, air.mist2.z * 2.1, vec2(17.3, 5.9));
        n = smoothstep(0.15, 0.85, n);
        float Lm = L * min(1.0, 2.0 / max(abs(hB - hA), 1e-3));          // the way through its dense part (about 2H of height)
        float amp = air.mist1.z / sqrt(1.0 + 0.5 * Lm * air.mist2.z);
        tau *= clamp(1.0 + amp * (2.0 * n - 1.0) * 1.6, 0.15, 2.5);
    }
    tau = min(tau, air.mist1.w);
    float T = exp(-tau);
    out_color = vec4(airVeil(air.mist0.rgb * (1.0 - T) + beam, gl_FragCoord.y), T);
}
