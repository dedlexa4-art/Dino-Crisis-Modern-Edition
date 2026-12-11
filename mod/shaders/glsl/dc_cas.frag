#version 460
// 30.11.2026: CONTRAST ADAPTIVE SHARPENING of the 3D picture (gfx.sharpen in dc_user.cfg; gpu_vk_raster.cpp cas_run). An own
// writing of the idea of AMD FidelityFX CAS: each pixel is pushed away from its four neighbours in the cross by a weight that
// shrinks where the 3x3 neighbourhood already comes near black or white, so edges do not ring and flat areas stay quiet. It
// gives back the crispness the texture filter, MSAA and the AA filters take. After the AA filter, before SSAO, glow and haze:
// only the picture of the textures and the geometry is sharpened.
// The interface, text and flat screens stay as they are: their mask in alpha (dc_raster.frag aoMaskOut) is < 0.25 - at the
// pixel or at a neighbour in the cross the pixel is not written (discard: the pass loads the frame target, as FXAA's).
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 rt;     // the active area w, h; 1 / texture width, 1 / texture height
    vec4 par;    // x - 1: the centre's alpha stays (SSAO and haze need the mask), 0: alpha = 1; y - strength 0..1
} pc;
layout(location = 0) out vec4 o;

ivec2 g_lim;
vec4 px(ivec2 q) { return texelFetch(src, clamp(q, ivec2(0), g_lim), 0); }

void main() {
    g_lim = ivec2(pc.rt.xy) - 1;
    const ivec2 p = ivec2(gl_FragCoord.xy);
    const vec4 e4 = px(p);
    const vec4 b4 = px(p + ivec2(0, -1)), d4 = px(p + ivec2(-1, 0)), f4 = px(p + ivec2(1, 0)), h4 = px(p + ivec2(0, 1));
    if (min(min(e4.a, b4.a), min(min(d4.a, f4.a), h4.a)) < 0.25) {     // the interface here or next to it: as it is
        if (pc.par.x > 0.5 || e4.a > 0.999) discard;
        o = vec4(e4.rgb, 1.0);
        return;
    }
    const vec3 a = px(p + ivec2(-1, -1)).rgb, c = px(p + ivec2(1, -1)).rgb;
    const vec3 g = px(p + ivec2(-1, 1)).rgb, i = px(p + ivec2(1, 1)).rgb;
    const vec3 b = b4.rgb, d = d4.rgb, e = e4.rgb, f = f4.rgb, h = h4.rgb;
    // soft minimum and maximum: of the cross, plus of the whole 3x3 (so the range is 0..2)
    vec3 mn = min(min(min(d, e), min(f, b)), h);
    vec3 mx = max(max(max(d, e), max(f, b)), h);
    const vec3 lo = mn, hi = mx;                        // the cross's own range (the limit of the result, below)
    mn += min(mn, min(min(a, c), min(g, i)));
    mx += max(mx, max(max(a, c), max(g, i)));
    // room to black and to white, against the brightest: near either limit - little or no sharpening
    const vec3 amp = sqrt(clamp(min(mn, 2.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0));
    const vec3 w = amp * (-1.0 / mix(8.0, 5.0, clamp(pc.par.y, 0.0, 1.0)));   // negative: the cross is taken away
    // 07.12.2026 (player: "the halo still has black dots"): THE RESULT STAYS WITHIN ITS CROSS. A pixel a little darker than its
    // four neighbours on a lit field (a lamp's light on a wall, a thin dark line of a texture, a seam) went below 0 - pure black
    // after the clamp: at 0.35 a pixel of 0.2 among four of 0.7 became 0. Near the lamps, where the halo then lay over it, it
    // showed as a black dot. Now the pixel is pushed at most to the darkest / the brightest of the cross (as FidelityFX RCAS
    // limits it): a soft edge is made steep as before, only the overshoot past the neighbours (the dark and light rings) is gone
    o = vec4(clamp(((b + d + f + h) * w + e) / (1.0 + 4.0 * w), lo, hi), pc.par.x > 0.5 ? e4.a : 1.0);
}
