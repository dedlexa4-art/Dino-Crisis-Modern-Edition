#version 460
// 06.12.2026: THE VHS FILTER (gpu_vk_raster.cpp vhs_run; player: "can you add a VHS filter?"). The finished frame (a copy,
// s_bgImg, made after every other pass) -> the frame's target: the whole picture - the world, the interface, text and videos,
// as a videotape played on an old TV shows all of it. GRAPHICS > Experimental: VHS Filter (gfx.vhs, 0..1; DC_VHS wins).
// 03.12.2026 (player: "more randomness in the waves and in the noise" - all ten of the list): what happens by chance - when, how
// big, how long - is decided once a frame by the director (gpu_vk_raster.cpp vhs_direct, VHS Chaos and VHS Tape) and comes here
// in the push constants c..h; this draws it. The waves are smooth noise now, not two sines, and the tracking error no longer
// comes every 23 s.
// What a tape does to a picture, each part as strong as the setting:
//  * brightness and colour go separately (YIQ, as the TV signal carries them). Brightness: softer along the line, with
//    the light ringing of a VCR's sharpness circuit at edges; colour: much softer (the tape keeps a tenth of its detail), a
//    little late (shifted to the right), a little paler, with slow blotches of colour noise; each line's hue flickers a little;
//  * the lines waver: each line of the tape a fraction of a line to the side, the whole picture bends in irregular waves that
//    come in gusts, and the top lines are bent to the side (the flagging of a VCR);
//  * at the bottom the band of the heads' switching - the last lines torn to the side, in noise;
//  * now and then (the director): a tracking error (one or two bands of torn, noisy lines, rolling, standing or sliding), a
//    jump or a roll of the picture with the black bar of the blanking, snow, a clogged head, a crease of the tape, a turn of
//    the hue, a dip of the brightness;
//  * the tape's noise: fine streaks along the lines, breathing stronger and weaker; now and then a white dropout; the black
//    lifted and the white a little dim;
//  * on a tall picture (a line of the tape 2.5 pixels or more) faint scanlines.
// Sizes are in lines of the tape (480 to the frame's height), so the look is the same at 720p and at 4K. The noise changes 60
// times a second (the fields of a tape), at any frame rate.
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC {
    vec4 a;   // xy - the frame in pixels (w, h); zw - 1 / the copy's size (texels)
    vec4 b;   // x - strength 0..1; y - a line of the tape in pixels (h / 480); z - the field (an integer, wraps); w - seconds (wraps)
    vec4 c;   // x - the wavering (lines, with its gusts); y - the bend of the top lines (lines, signed); z - the jitter of the lines
              // (x); w - the noise (x, breathing)
    vec4 d;   // x - the softness (x); y - the ring of the sharpening (x); z - the colour paler (0..1); w - the dropouts (x)
    vec4 e;   // x - the signal moved down (lines: a jump, a roll); y - the colour later (x); z - the tracking band's middle (0 the
              // top, 1 the bottom; -10 none); w - its half height
    vec4 f;   // x - the tracking band's strength; y - a second band's middle (-10 none); z - a crease's middle; w - its strength
    vec4 g;   // x - a clogged head 0..1; y - the snow (the share of specks); z - the hue turned (radians); w - the saturation (x)
    vec4 h;   // x - the hue flicker of the lines (radians); y - the brightness (x, the TV's gain); z - the heads' switching (x)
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
// smooth noise of one coordinate (down the picture, in time): 0..1
float vnoise(const float u, const uint salt) {
    const float fl = floor(u), f = u - fl;
    const uint i = uint(int(fl) + 1048576);
    return mix(h01(i, salt, 7u), h01(i + 1u, salt, 7u), f * f * (3.0 - 2.0 * f));
}
vec3 yiq(const vec3 c) {
    return vec3(dot(c, vec3(0.299, 0.587, 0.114)), dot(c, vec3(0.596, -0.274, -0.322)), dot(c, vec3(0.211, -0.523, 0.312)));
}
vec3 rgbOf(const vec3 q) {
    return vec3(q.x + 0.956 * q.y + 0.621 * q.z, q.x - 0.272 * q.y - 0.647 * q.z, q.x - 1.106 * q.y + 1.703 * q.z);
}
vec3 tapAt(const vec2 q) { return texture(src, clamp(q, vec2(0.5), pc.a.xy - 0.5) * pc.a.zw).rgb; }

void main() {
    const float k = clamp(pc.b.x, 0.0, 1.0);
    const float lh = max(pc.b.y, 0.5);               // a line of the tape, pixels
    const float W = pc.a.x, H = pc.a.y;
    const uint field = uint(pc.b.z);
    const float t = pc.b.w;

    // ---- a jump or a roll: the signal moves down; between the end of one picture and the start of the next the TV shows the
    // blanking - a black bar (4.5 % of the frame, the lines a tape does not show)
    const float hp = H * 1.045;
    const float py = mod(gl_FragCoord.y - pc.e.x * lh, hp);
    if (py >= H) {
        const float sync = h01(uint(gl_FragCoord.x / (4.0 * lh)), uint(py / lh), field ^ 71u);
        o = vec4(vec3(0.015 + 0.03 * sync), 1.0);
        return;
    }
    const vec2 p = vec2(gl_FragCoord.x, py);         // the place in the picture, from its top left
    const float yy = py / H;                          // 0 at the top, 1 at the bottom
    const uint line = uint(floor(py / lh));

    // ---- where along the line this pixel takes the picture from
    float dx = (h01(line, field, 1u) - 0.5) * 0.5 * lh * k * pc.c.z;                   // each line a little to the side
    dx += (h01(field, 77u, 2u) - 0.5) * 0.35 * lh * k * pc.c.z;                        // the whole field jumps a little
    // the picture bends in irregular waves: two kinds of smooth noise down the picture drifting in time; how much - the gusts
    const float wv = (vnoise(yy * 6.0 + t * 0.55, 3u) - 0.5) + 0.6 * (vnoise(yy * 17.0 - t * 1.7, 5u) - 0.5);
    dx += wv * 1.8 * lh * pc.c.x;
    // the flagging: the top lines bent to the side, the most at the very top
    const float fz = 1.0 - smoothstep(0.0, 0.07, yy);
    dx += fz * fz * pc.c.y * lh * (1.0 + 0.25 * (h01(line, field, 6u) - 0.5));
    // the heads' switching: the last lines torn to the side, more towards the bottom
    const float hs = k * pc.h.z * smoothstep(1.0 - 0.02, 1.0, yy);
    dx += hs * (5.0 + 9.0 * h01(line, field, 3u)) * lh;
    // a tracking error: one or two bands of torn lines
    const float bw = max(pc.e.w, 0.005);
    float band = pc.f.x * (1.0 - smoothstep(0.0, bw, abs(yy - pc.e.z)));
    band = max(band, pc.f.x * (1.0 - smoothstep(0.0, bw, abs(yy - pc.f.y))));
    dx += band * (h01(line, field, 4u) - 0.5) * 16.0 * lh;
    // a crease of the tape: a narrow band, its lines thrown far to one side
    const float cz = pc.f.w * (1.0 - smoothstep(0.0, 0.03, abs(yy - pc.f.z)));
    dx += cz * (14.0 + 22.0 * h01(line, field, 8u)) * lh;
    // a clogged head: every line torn
    const float clog = pc.g.x;
    dx += clog * (h01(line, field, 10u) - 0.5) * 30.0 * lh;
    const float x = p.x - dx;

    // ---- brightness: soft along the line (about 240 lines of a tape's detail), with the ring of the VCR's sharpening at edges
    const float sl = 0.7 * lh * k * pc.d.x;
    float yt[7];
    for (int i = 0; i < 7; i++) yt[i] = dot(tapAt(vec2(x + sl * float(i - 3), p.y)), vec3(0.299, 0.587, 0.114));
    const float yN = (yt[1] + 4.0 * yt[2] + 6.0 * yt[3] + 4.0 * yt[4] + yt[5]) * (1.0 / 16.0);                        // narrow
    const float yW = (yt[0] + 6.0 * yt[1] + 15.0 * yt[2] + 20.0 * yt[3] + 15.0 * yt[4] + 6.0 * yt[5] + yt[6]) * (1.0 / 64.0);   // wide
    float Y = yN + 1.2 * k * pc.d.y * (yN - yW);

    // ---- colour: much softer and a little late (to the right), a little paler. The taps stand far apart on a big picture:
    // each pixel moves them by its own random fraction of a step - no stairs at the edges of colour, only the tape's noise
    const float sc = 2.2 * lh * k * pc.d.x, cd = 4.0 * lh * k * pc.e.y;
    const float cj = (h01(uint(int(floor(p.x)) + 65536), line, field ^ 41u) - 0.5) * sc;
    vec2 C = vec2(0.0);
    float cw = 0.0;
    for (int i = -4; i <= 4; i++) {
        const float w = 5.0 - abs(float(i));
        C += yiq(tapAt(vec2(x - cd + cj + sc * float(i), p.y))).yz * w;
        cw += w;
    }
    C *= (1.0 - pc.d.z * k) / cw;
    // blotches of colour noise along the line
    C += (vec2(lineNoise(x, 18.0 * lh, line, field, 11u), lineNoise(x, 18.0 * lh, line, field, 23u)) - 0.5) * 0.06 * k * pc.c.w;
    // the hue: each line's own flicker and the director's turn; the saturation
    {
        const float an = pc.g.z + (h01(line, field, 43u) - 0.5) * 2.0 * pc.h.x;
        const float cs = cos(an), sn = sin(an);
        C = vec2(C.x * cs - C.y * sn, C.x * sn + C.y * cs) * pc.g.w;
    }

    // ---- the tape's noise, breathing
    const float nm = pc.c.w;
    float n = (lineNoise(x, 1.3 * lh, line, field, 5u) - 0.5) * 0.07 * k * nm;            // fine streaks along the line
    n += (h01(uint(int(floor(p.x)) + 65536), line, field ^ 31u) - 0.5) * 0.025 * k * nm;    // and a grain of the pixel
    const float torn = min(band + hs + cz, 1.5);
    n += torn * (lineNoise(x, 2.0 * lh, line, field, 9u) - 0.5) * 0.6;                   // the torn lines are noisy
    Y += n + band * 0.06 + cz * 0.25;
    // a clogged head: the picture drowns in streaks, and the TV kills the colour of a signal that bad
    if (clog > 0.0) {
        const float st = 0.5 + (lineNoise(x, 1.5 * lh, line, field, 61u) - 0.5) * 1.4 + (h01(line, field, 63u) - 0.5) * 0.5;
        Y = mix(Y, st, 0.8 * clog);
        C *= 1.0 - 0.85 * clog;
    }
    // snow: white and black specks, each a short streak along its line
    if (pc.g.y > 0.0) {
        const float sw = 3.0 * lh;
        const uint cx = uint(int(floor(x / sw)) + 65536);
        if (h01(cx, line, field ^ 51u) < pc.g.y) {
            const float white = step(0.35, h01(cx, line, field ^ 53u));
            Y = mix(Y, white, 0.75 * sin(3.1415926 * fract(x / sw)));
        }
    }
    // a white dropout now and then: a short streak on one line (a few a second at full strength on a rental copy)
    if (h01(line, field, 13u) < 0.00012 * pc.d.w) {
        const float x0 = h01(line, field, 17u) * W, len = (20.0 + 60.0 * h01(line, field, 19u)) * lh;
        const float s = (p.x - x0) / len;
        if (s >= 0.0 && s < 1.0) Y = mix(Y, 0.95, (1.0 - s) * 0.85);
    }
    // the black lifted, the white a little dim; the TV's gain
    Y = (Y * (1.0 - 0.07 * k) + 0.035 * k) * pc.h.y;

    vec3 c = rgbOf(vec3(Y, C));
    // faint scanlines - only where a line of the tape is big enough not to beat with the pixels
    const float sc2 = k * 0.07 * smoothstep(2.0, 3.0, lh);
    c *= 1.0 - sc2 * (0.5 + 0.5 * cos(6.2831853 * (p.y / lh)));
    o = vec4(clamp(c, 0.0, 1.0), 1.0);
}
