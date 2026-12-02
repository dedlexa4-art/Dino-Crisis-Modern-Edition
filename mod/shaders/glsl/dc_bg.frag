#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — background fragment: sample the VRAM display region
// (dispX,dispY,dispW,dispH in pc.view) as the base image, 15bpp direct.
layout(binding = 0) uniform usampler2D vramTex;
layout(location = 0) in vec2 v_uv;
layout(push_constant) uniform PC { vec4 view; vec4 params; } pc;
layout(location = 0) out vec4 out_color;
vec3 px(int x, int y) {
    uint t = texelFetch(vramTex, ivec2(x & 1023, y & 511), 0).r;
    return vec3(float(t & 31u), float((t >> 5) & 31u), float((t >> 10) & 31u)) / 31.0;
}
#include "dc_edge_common.glsl"
void main() {
    // 30.11.2026: the VRAM point of this pixel and how many VRAM pixels a pixel covers - here, before the discard below
    const vec2 p = pc.view.xy + v_uv * pc.view.zw;
    const float tpp = max(length(dFdx(p)), length(dFdy(p)));
    // outside the display region (only reachable when the vertex stage
    // squeezes the triangle): leave the cleared black — the side bars
    if (v_uv.x > 1.0 || v_uv.y > 1.0) discard;
    const int pw = int(pc.params.w + 0.5);
    vec3 c;
    if ((pw & 32768) != 0) {
        // 30.11.2026: SMOOTH 2D (gfx.screenfilter, the flags of the raster - params.w bit 32768): bilinear inside the display
        // region, the blend squeezed towards the pixel border (gfx.screensharp, bits 16..19) - as the screens drawn by the
        // raster (dc_raster.frag F_TWIN); a PS1 pixel at 4K is no longer a square of 9 x 9
        const vec2 f = p - 0.5;
        const ivec2 i0 = ivec2(floor(f));
        vec2 d = fract(f);
        const float wd = clamp(max(1.0 - 0.85 * float((pw >> 16) & 15) / 15.0, tpp), 0.05, 1.0);
        const ivec2 lo = ivec2(pc.view.xy), hi = ivec2(pc.view.xy + pc.view.zw) - 1;
        // 03.12.2026: SMOOTH OUTLINES (bit 22, gfx.texedge) - the letters and lines of the screens along their diagonals
        // (dc_edge_common.glsl), in full from a VRAM pixel of 2 pixels of the screen
        const float eAmt = (pw & 4194304) != 0 ? 1.0 - smoothstep(0.5, 1.0, tpp) : 0.0;
        if (eAmt > 0.0) {
            vec4 q[16];
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++)
                    q[j * 4 + i] = vec4(px(clamp(i0.x - 1 + i, lo.x, hi.x), clamp(i0.y - 1 + j, lo.y, hi.y)) * 255.0, 1.0);
            const vec4 w = edgeWeights(q, d, wd, tpp, eAmt);
            c = (q[5].xyz * w.x + q[6].xyz * w.y + q[9].xyz * w.z + q[10].xyz * w.w) / 255.0;
        } else {
            if (wd < 1.0) d = clamp((d - 0.5) / wd + 0.5, 0.0, 1.0);
            const ivec2 a = clamp(i0, lo, hi), b = clamp(i0 + 1, lo, hi);
            c = mix(mix(px(a.x, a.y), px(b.x, a.y), d.x), mix(px(a.x, b.y), px(b.x, b.y), d.x), d.y);
        }
    } else {
        int x = int(pc.view.x + v_uv.x * pc.view.z);
        int y = int(pc.view.y + v_uv.y * pc.view.w);
        c = px(x, y);
    }
    out_color = vec4(c, 1.0);
}
