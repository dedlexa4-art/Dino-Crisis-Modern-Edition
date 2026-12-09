#version 460
// 09.12.2026: FSR 1.0 - RCAS, the Robust Contrast Adaptive Sharpening of AMD FidelityFX Super Resolution 1.0 (ffx_fsr1.h,
// Copyright (c) 2021 Advanced Micro Devices, Inc., MIT license - THIRD-PARTY.txt), after EASU (dc_fsr_easu.frag) on the
// upscaled picture (gpu_vk_raster.cpp fsr_run). A port of FsrRcasF (the 32-bit path) with its noise detection
// (FSR_RCAS_DENOISE) and the alpha passed through. The cross around the pixel
//      b
//    d e f
//      h
// is taken away with the negative weight 'lobe': the most it can be before the result would leave 0..1 (solved per channel
// against 4x the minimum and 4x the maximum of the ring), at most FSR_RCAS_LIMIT, times the sharpness (exp2(-stops)). The
// noise detection (a high-pass against the local contrast) halves it on what looks like grain or dither, not an edge.
// The two limiters are kept from 0 / 0 where the ring is all black or all white (there is nothing to sharpen there).
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 con0;   // (EASU's; not read)
    vec4 lim;    // xy - the last texel of the upscaled picture (tw - 1, th - 1); z - the sharpness exp2(-stops); w - 1: denoise
} pc;
layout(location = 0) out vec4 o;

#define FSR_RCAS_LIMIT (0.25 - (1.0 / 16.0))

ivec2 g_lim;
vec4 tx(ivec2 q) { return texelFetch(src, clamp(q, ivec2(0), g_lim), 0); }
// ffx_a.h APrxMedRcpF1: one Newton step after the bit trick ("to avoid visible tonality changes")
float rcpMed(float a) { float b = uintBitsToFloat(0x7ef19fffu - floatBitsToUint(a)); return b * (-b * a + 2.0); }
float luma2(vec3 c) { return c.b * 0.5 + (c.r * 0.5 + c.g); }

void main() {
    g_lim = ivec2(pc.lim.xy);
    ivec2 sp = ivec2(gl_FragCoord.xy);
    vec3 b = tx(sp + ivec2(0, -1)).rgb;
    vec3 d = tx(sp + ivec2(-1, 0)).rgb;
    vec4 ee = tx(sp);
    vec3 e = ee.rgb;
    vec3 f = tx(sp + ivec2(1, 0)).rgb;
    vec3 h = tx(sp + ivec2(0, 1)).rgb;
    float bL = luma2(b), dL = luma2(d), eL = luma2(e), fL = luma2(f), hL = luma2(h);
    // noise detection
    float nz = 0.25 * bL + 0.25 * dL + 0.25 * fL + 0.25 * hL - eL;
    nz = clamp(abs(nz) * rcpMed(max(max(max(bL, dL), eL), max(fL, hL)) - min(min(min(bL, dL), eL), min(fL, hL))), 0.0, 1.0);
    nz = -0.5 * nz + 1.0;
    // the ring's minimum and maximum
    vec3 mn4 = min(min(b, d), min(f, h));
    vec3 mx4 = max(max(b, d), max(f, h));
    // the limiters (exact reciprocals)
    vec3 hitMin = min(mn4, e) / max(4.0 * mx4, vec3(1e-6));
    vec3 hitMax = (1.0 - max(mx4, e)) / min(4.0 * mn4 - 4.0, vec3(-1e-6));
    vec3 lobeC = max(-hitMin, hitMax);
    float lobe = max(-FSR_RCAS_LIMIT, min(max(max(lobeC.r, lobeC.g), lobeC.b), 0.0)) * pc.lim.z;
    if (pc.lim.w > 0.5) lobe *= nz;
    float rcpL = rcpMed(4.0 * lobe + 1.0);
    vec3 c = (lobe * b + lobe * d + lobe * h + lobe * f + e) * rcpL;
    o = vec4(c, ee.a);
}
