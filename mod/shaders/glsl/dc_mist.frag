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

void main() {
    ivec2 ip = ivec2(gl_FragCoord.xy);
    float zc = texelFetch(zTex, ip, 0).r;
    if (zc < 0.0 || air.mist0.w <= 0.0 || sh.vcfg.w < 0.5) { out_color = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec3 oA, dA;
    airRay(vec2(ip) + 0.5, oA, dA);
    float tEnd = (zc > 0.0) ? zc : 20000.0;                   // nothing drawn there - the mist up to 20000 units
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
    out_color = vec4(airVeil(air.mist0.rgb * (1.0 - T), gl_FragCoord.y), T);
}
