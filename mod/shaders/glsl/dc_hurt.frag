#version 460
// 05.12.2026: WOUNDS ON THE SCREEN (gpu_vk_raster.cpp hurt_run; player: "at low health - darker edges and a red mask that
// pulses at the edges; or as you see fit, in the style of the Resident Evil remakes"). The frame after the colour (a copy made
// before SSAO: its alpha still holds the mask "3D / flat on top", dc_raster.frag aoMaskOut) -> the frame's target, only on
// 3D: the interface, text and 2D screens stay as they are. The alpha: the mask unchanged when SSAO or the haze come next
// (they read it), else 1. What to draw comes from hurt_direct (CPU): her HP, the beat of her heart, her blows and bleeding.
//  * the edges darken: a band along all four sides, deeper in the corners, its inner edge uneven, as blood creeps in;
//  * a red mask in that band swells with each beat of her heart (lub-dub) and reaches further in;
//  * a blow flashes red from the edges;
//  * Remake (c): the colour drains from the picture and it dims a little on each beat, veins darken at the edges and swell
//    on the beat, the edges smear towards the middle and their colours split on the beat.
// Sizes are shares of the picture's height, so the look is the same at any resolution and shape of the screen.
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 a;   // xy - the frame's size (pixels), zw - 1 / the copy's size
    vec4 b;   // x - the edges' darkness, y - the red mask (the beat is in it), z - the beat (0..1), w - a blow's flash
    vec4 c;   // Remake: x - the colour drained, y - the veins, z - the smear on the beat, w - the split of the colours
              // (z, w - pixels at 1080 lines)
    vec4 d;   // x - the darkness's reach, y - the red's reach (shares of the height), z - time (s), w - 1: keep the mask
} pc;
layout(location = 0) out vec4 o;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1.0, 0.0)), f.x),
               mix(hash12(i + vec2(0.0, 1.0)), hash12(i + vec2(1.0, 1.0)), f.x), f.y);
}

void main() {
    vec2 fc = gl_FragCoord.xy;
    vec4 t = texelFetch(src, ivec2(fc), 0);
    float m = clamp((t.a - 0.25) * 4.0, 0.0, 1.0);   // the share of 3D: the mask 0 - interface, 0.5..1 - 3D
    float al = pc.d.w > 0.5 ? t.a : 1.0;
    if (m <= 0.0) { o = vec4(t.rgb, al); return; }
    vec2 res = pc.a.xy;
    float H = res.y;
    // the distance to the nearest edge in shares of the height, a soft minimum of the sides' and the top's and bottom's:
    // 0 at an edge, less than 0 in the corners (they lie deeper in the band), about 0.5 in the middle
    float dx = min(fc.x, res.x - fc.x) / H, dy = min(fc.y, res.y - fc.y) / H;
    const float K = 0.07;
    float dist = -K * log(exp(-dx / K) + exp(-dy / K));
    // the band's inner edge is uneven and drifts slowly - blood, not a lens
    vec2 sp = fc / H;
    float wob = (vnoise(sp * 4.0 + vec2(0.0, pc.d.z * 0.05)) - 0.5) * 0.08
              + (vnoise(sp * 9.0 - vec2(pc.d.z * 0.03, 0.0)) - 0.5) * 0.035;
    float dk = 1.0 - smoothstep(0.0, pc.d.x, dist + wob * 0.6);            // the darkness's band: 1 at the edge
    float rr = 1.0 - smoothstep(-0.02, pc.d.y, dist + wob);                 // the red's band, thickest at the edge
    rr *= sqrt(rr);
    // the middle of the picture, beyond every band (the veins reach furthest), without a blow and without the drained colour
    if (dist > max(pc.d.x, pc.d.y * 1.7) + 0.06 && pc.b.w <= 0.0 && pc.c.x <= 0.0) { o = vec4(t.rgb, al); return; }

    vec3 c = t.rgb;
    // Remake: on the beat the edges smear towards the middle and their colours split (red outwards, blue inwards)
    float edge = 1.0 - smoothstep(0.0, pc.d.y * 1.6, dist);
    float sm = pc.c.z * (H / 1080.0) * edge, sl = pc.c.w * (H / 1080.0) * edge;
    if (sm > 0.3 || sl > 0.3) {
        vec2 toC = res * 0.5 - fc;
        float lc = length(toC);
        vec2 dir = lc > 1.0 ? toC / lc : vec2(0.0);
        vec2 uv0 = fc * pc.a.zw, st = dir * pc.a.zw;
        vec3 acc = c;
        float ws = 1.0;
        for (int i = 1; i <= 4; i++) {
            float wi = 1.0 - 0.18 * float(i);
            acc += texture(src, uv0 + st * (sm * 0.25 * float(i))).rgb * wi;
            ws += wi;
        }
        c = acc / ws;
        if (sl > 0.3) {
            c.r = mix(c.r, texture(src, uv0 - st * sl).r, 0.8);
            c.b = mix(c.b, texture(src, uv0 + st * sl).b, 0.8);
        }
    }
    // Remake: the colour drains, most at the edges, and the picture dims a little on each beat
    if (pc.c.x > 0.0) {
        float l = dot(c, vec3(0.299, 0.587, 0.114));
        c = mix(c, vec3(l), pc.c.x * (0.55 + 0.45 * dk));
        c *= 1.0 - 0.12 * pc.c.x * pc.b.z;
    }
    // the darkness of the edges
    c *= 1.0 - 0.85 * pc.b.x * dk;
    // the red mask: the picture under it turns a deep red, and blood shows even where it is dark; never quite opaque
    float R = clamp(pc.b.y * rr, 0.0, 1.0) * 0.85;
    c = mix(c, c * vec3(0.62, 0.10, 0.09) + vec3(0.17, 0.004, 0.003), R);
    // Remake: veins at the edges - the bent ridges of noise, thicker on the beat, a little further in than the red, over it
    if (pc.c.y > 0.0) {
        float vb = 1.0 - smoothstep(0.0, pc.d.y * 1.7, dist + wob);
        if (vb > 0.0) {
            vec2 vp = sp * 6.0;
            vp += vec2(vnoise(vp * 0.5 + 3.1), vnoise(vp * 0.5 + 9.7)) * 1.6;
            float r1 = 1.0 - abs(vnoise(vp) * 2.0 - 1.0);
            float r2 = 1.0 - abs(vnoise(vp * 2.2 + 5.3) * 2.0 - 1.0);
            float th = mix(8.0, 5.0, pc.b.z);
            float vein = pow(r1, th * 1.4) + 0.6 * pow(r2, th * 2.0);
            float V = clamp(vein, 0.0, 1.0) * vb * pc.c.y;
            // dark crimson: darker than the red mask over it, redder than the darkened picture beyond it
            vec3 vc = vec3(max(c.r * 0.45, 0.13), c.g * 0.05, c.b * 0.05);
            c = mix(c, vc, V * 0.9);
        }
    }
    // a blow: a brighter red from the edges, reaching further in
    if (pc.b.w > 0.0) {
        float fr = 1.0 - smoothstep(-0.02, 0.22 + 0.18 * pc.b.w, dist + wob * 1.3);
        c = mix(c, c * vec3(0.90, 0.16, 0.13) + vec3(0.30, 0.012, 0.008), clamp(pc.b.w * fr, 0.0, 1.0) * 0.8);
    }
    o = vec4(mix(t.rgb, clamp(c, 0.0, 1.0), m), al);
}
