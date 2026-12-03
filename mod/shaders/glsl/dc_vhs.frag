#version 460
// 06.12.2026: THE VHS FILTER (gpu_vk_raster.cpp vhs_run; player: "can you add a VHS filter?"). The finished frame (a copy,
// s_bgImg, made after every other pass) -> the frame's target: the whole picture - the world, the interface, text and videos,
// as a videotape played on an old TV shows all of it. GRAPHICS > Experimental: VHS Filter (gfx.vhs, 0..1; DC_VHS wins).
// What a tape does to a picture, each part as strong as the setting:
//  * brightness and colour go separately (YIQ, as the TV signal carries them). Brightness: softer along the line, with
//    the light ringing of a VCR's sharpness circuit at edges; colour: much softer (the tape keeps a tenth of its detail), a
//    little late (shifted to the right), a little paler, with slow blotches of colour noise;
//  * the lines waver: each line of the tape a fraction of a line to the side, the whole picture slowly bends;
//  * at the bottom the band of the heads' switching - the last lines torn to the side, in noise;
//  * about every 23 seconds a tracking error rolls down the screen for a few seconds: a band of torn, noisy lines;
//  * the tape's noise: fine streaks along the lines, now and then a white dropout; the black lifted and the white a little dim;
//  * on a tall picture (a line of the tape 2.5 pixels or more) faint scanlines.
// Sizes are in lines of the tape (480 to the frame's height), so the look is the same at 720p and at 4K. The noise changes 60
// times a second (the fields of a tape), at any frame rate.
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 a;   // xy - the frame in pixels (w, h); zw - 1 / the copy's size (texels)
    vec4 b;   // x - strength 0..1; y - a line of the tape in pixels (h / 480); z - the field (an integer, wraps); w - seconds (wraps)
} pc;
layout(location = 0) out vec4 o;

uint hsh(uint x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
float h01(const uint a, const uint b, const uint c) { return float(hsh(a ^ hsh(b ^ hsh(c + 0x9e3779b9u)))) * (1.0 / 4294967296.0); }
// smooth noise along a line: cells of `cell` pixels, one value a cell, blended
float lineNoise(const float x, const float cell, const uint line, const uint field, const uint salt) {
    const float u = x / cell, f = fract(u);
    const uint i = uint(int(floor(u)) + 65536);
    return mix(h01(i, line, field ^ salt), h01(i + 1u, line, field ^ salt), f * f * (3.0 - 2.0 * f));
}
vec3 yiq(const vec3 c) {
    return vec3(dot(c, vec3(0.299, 0.587, 0.114)), dot(c, vec3(0.596, -0.274, -0.322)), dot(c, vec3(0.211, -0.523, 0.312)));
}
vec3 rgbOf(const vec3 q) {
    return vec3(q.x + 0.956 * q.y + 0.621 * q.z, q.x - 0.272 * q.y - 0.647 * q.z, q.x - 1.106 * q.y + 1.703 * q.z);
}
vec3 tapAt(const vec2 q) { return texture(src, clamp(q, vec2(0.5), pc.a.xy - 0.5) * pc.a.zw).rgb; }

void main() {
    const vec2 p = gl_FragCoord.xy;                  // pixels of the frame, from its top left
    const float k = clamp(pc.b.x, 0.0, 1.0);
    const float lh = max(pc.b.y, 0.5);               // a line of the tape, pixels
    const float h = pc.a.y, yy = p.y / h;            // yy: 0 at the top, 1 at the bottom
    const uint field = uint(pc.b.z);
    const float t = pc.b.w;
    const uint line = uint(floor(p.y / lh));

    // ---- where along the line this pixel takes the picture from
    float dx = (h01(line, field, 1u) - 0.5) * 0.5 * lh * k;                          // each line a little to the side
    dx += sin(yy * 9.0 + t * 1.7) * sin(yy * 2.3 - t * 0.6) * 0.9 * lh * k;          // the picture bends slowly
    dx += (h01(field, 77u, 2u) - 0.5) * 0.35 * lh * k;                               // the whole field jumps a little
    // the heads' switching: the last lines torn to the side, more towards the bottom
    const float hs = k * smoothstep(1.0 - 0.02, 1.0, yy);
    dx += hs * (5.0 + 9.0 * h01(line, field, 3u)) * lh;
    // a tracking error: for ~6 s of every 23 a band of torn lines rolls from the top to the bottom
    const float ph = fract(t / 23.0);
    const float on = smoothstep(0.0, 0.03, ph) * (1.0 - smoothstep(0.24, 0.27, ph));
    const float band = on * k * (1.0 - smoothstep(0.0, 0.05, abs(yy - mix(-0.1, 1.1, ph / 0.27))));
    dx += band * (h01(line, field, 4u) - 0.5) * 16.0 * lh;
    const float x = p.x - dx;

    // ---- brightness: soft along the line (about 240 lines of a tape's detail), with the ring of the VCR's sharpening at edges
    const float sl = 0.7 * lh * k;
    float yt[7];
    for (int i = 0; i < 7; i++) yt[i] = dot(tapAt(vec2(x + sl * float(i - 3), p.y)), vec3(0.299, 0.587, 0.114));
    const float yN = (yt[1] + 4.0 * yt[2] + 6.0 * yt[3] + 4.0 * yt[4] + yt[5]) * (1.0 / 16.0);                        // narrow
    const float yW = (yt[0] + 6.0 * yt[1] + 15.0 * yt[2] + 20.0 * yt[3] + 15.0 * yt[4] + 6.0 * yt[5] + yt[6]) * (1.0 / 64.0);   // wide
    float Y = yN + 1.2 * k * (yN - yW);

    // ---- colour: much softer and a little late (to the right), a little paler. The taps stand far apart on a big picture:
    // each pixel moves them by its own random fraction of a step - no stairs at the edges of colour, only the tape's noise
    const float sc = 2.2 * lh * k, cd = 4.0 * lh * k;
    const float cj = (h01(uint(int(floor(p.x)) + 65536), line, field ^ 41u) - 0.5) * sc;
    vec2 C = vec2(0.0);
    float cw = 0.0;
    for (int i = -4; i <= 4; i++) {
        const float w = 5.0 - abs(float(i));
        C += yiq(tapAt(vec2(x - cd + cj + sc * float(i), p.y))).yz * w;
        cw += w;
    }
    C *= (1.0 - 0.18 * k) / cw;
    // blotches of colour noise along the line
    C += (vec2(lineNoise(x, 18.0 * lh, line, field, 11u), lineNoise(x, 18.0 * lh, line, field, 23u)) - 0.5) * 0.06 * k;

    // ---- the tape's noise
    float n = (lineNoise(x, 1.3 * lh, line, field, 5u) - 0.5) * 0.07 * k;               // fine streaks along the line
    n += (h01(uint(int(floor(p.x)) + 65536), line, field ^ 31u) - 0.5) * 0.025 * k;       // and a grain of the pixel
    n += (band + hs) * (lineNoise(x, 2.0 * lh, line, field, 9u) - 0.5) * 0.6;          // the torn lines are noisy
    Y += n + band * 0.06;
    // a white dropout now and then: a short streak on one line (a few a second at full strength)
    if (h01(line, field, 13u) < 0.00012 * k) {
        const float x0 = h01(line, field, 17u) * pc.a.x, len = (20.0 + 60.0 * h01(line, field, 19u)) * lh;
        const float s = (p.x - x0) / len;
        if (s >= 0.0 && s < 1.0) Y = mix(Y, 0.95, (1.0 - s) * 0.85);
    }
    // the black lifted, the white a little dim
    Y = Y * (1.0 - 0.07 * k) + 0.035 * k;

    vec3 c = rgbOf(vec3(Y, C));
    // faint scanlines - only where a line of the tape is big enough not to beat with the pixels
    const float sc2 = k * 0.07 * smoothstep(2.0, 3.0, lh);
    c *= 1.0 - sc2 * (0.5 + 0.5 * cos(6.2831853 * (p.y / lh)));
    o = vec4(clamp(c, 0.0, 1.0), 1.0);
}
