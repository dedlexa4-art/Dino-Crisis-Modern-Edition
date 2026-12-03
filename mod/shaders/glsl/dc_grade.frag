#version 460
// 02.12.2026: THE COLOUR OF THE PICTURE, FILM GRAIN AND VIGNETTE (gpu_vk_raster.cpp grade_run; player: "colour presets - as is,
// cinematic, cold horror - with a light film grain and a vignette if wanted"). The finished frame (a copy made before SSAO: its
// alpha still holds the mask "3D / flat on top", dc_raster.frag aoMaskOut) -> the frame's target. Only what the 3D geometry
// drew: the interface, text and 2D screens stay as they are. The alpha: the mask unchanged when SSAO or the haze come next
// (they read it), else 1 (ex.x) - the screen draws the frame with its alpha.
// The preset (CPU, grade_params): a colour matrix (saturation, white balance) and exposure, a contrast curve around a pivot,
// tints of the shadows and of the highlights (multipliers: black stays black), a lift of the black (faded film).
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 m0, m1, m2;   // rows of the colour matrix (xyz); w: exposure, contrast, pivot of the curve
    vec4 sh;           // xyz - the tint of the shadows, w - the lift of the black
    vec4 hi;           // xyz - the tint of the highlights, w - 1: the preset is on
    vec4 vg;           // the vignette: xy - the centre of the game's picture (pixels), zw - 1 / its half size
    vec4 gr;           // x - the vignette's strength, y - the grain's strength, z - the grain's seed, w - its cell (pixels)
    vec4 ex;           // x - 1: keep the mask in the alpha, 0: alpha 1
} pc;
layout(location = 0) out vec4 o;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
// value noise: at a high resolution the grain is as large as on a 720p picture, not a dust of single pixels
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1.0, 0.0)), f.x),
               mix(hash12(i + vec2(0.0, 1.0)), hash12(i + vec2(1.0, 1.0)), f.x), f.y);
}
// contrast around the pivot p: slope k there, 0 and 1 stay where they are
float curve(float x, float k, float p) {
    x = clamp(x, 0.0, 1.0);
    return x < p ? p * pow(x / p, k) : 1.0 - (1.0 - p) * pow((1.0 - x) / (1.0 - p), k);
}
void main() {
    vec4 t = texelFetch(src, ivec2(gl_FragCoord.xy), 0);
    float m = clamp((t.a - 0.25) * 4.0, 0.0, 1.0);   // the share of 3D: the mask 0 - interface, 0.5..1 - 3D
    float a = pc.ex.x > 0.5 ? t.a : 1.0;
    if (m <= 0.0) { o = vec4(t.rgb, a); return; }
    vec3 c = t.rgb;
    if (pc.hi.w > 0.5) {
        vec3 g = vec3(dot(pc.m0.xyz, c), dot(pc.m1.xyz, c), dot(pc.m2.xyz, c)) * pc.m0.w;
        g = vec3(curve(g.r, pc.m1.w, pc.m2.w), curve(g.g, pc.m1.w, pc.m2.w), curve(g.b, pc.m1.w, pc.m2.w));
        float l = clamp(dot(g, vec3(0.2126, 0.7152, 0.0722)), 0.0, 1.0);
        g *= mix(vec3(1.0), pc.sh.xyz, (1.0 - l) * (1.0 - l)) * mix(vec3(1.0), pc.hi.xyz, l * l);
        c = pc.sh.w + clamp(g, 0.0, 1.0) * (1.0 - pc.sh.w);
    }
    if (pc.gr.x > 0.0) {                              // darker towards the corners of the game's picture
        float r = length((gl_FragCoord.xy - pc.vg.xy) * pc.vg.zw) * 0.70710678;
        c *= 1.0 - 0.75 * pc.gr.x * smoothstep(0.35, 1.05, r);
    }
    if (pc.gr.y > 0.0) {                              // grain, most of it in the middle tones, as on film
        vec2 q = gl_FragCoord.xy / pc.gr.w + vec2(13.0, 7.0) * pc.gr.z;
        float n = vnoise(q) + vnoise(q * 1.73 + 31.7) - 1.0;
        float l = dot(c, vec3(0.299, 0.587, 0.114));
        c += n * pc.gr.y * 0.13 * (0.3 + 2.8 * l * (1.0 - l));
    }
    o = vec4(mix(t.rgb, clamp(c, 0.0, 1.0), m), a);
}
