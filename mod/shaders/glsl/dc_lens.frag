#version 460
// 11.12.2026: THE LENS (gpu_vk_raster.cpp lens_run; player: "add even more from the remakes"). The camera of the RE Engine
// games bends and splits its picture a little, as a real lens does:
//  * a barrel distortion: the middle of the 3D picture comes up to 1 + k times closer and the bend eases off towards the
//    edges, so the corners stay where they were - nothing of the frame is lost or stretched past its edge;
//  * chromatic aberration: towards the edges the red part of the picture lies a little further out and the blue a little
//    further in, more the further from the middle (none at the middle).
// After every other pass of the 3D (SSAO, the glow, the haze and the smoke), before the VHS: the copy of the frame -> the
// frame's target, alpha 1 (the screen). Only the 3D: the interface and text (the mask of SSAO's pass 1, dc_ssao_z*.frag) keep
// their place and colour, and a colour that would be taken from where the interface lies is the pixel's own - no piece of a
// text box is dragged into the room. The middle is the middle of the frame, where the crosshair stands: what lies under it
// stays under it.
layout(binding = 0) uniform sampler2D src;     // the copy of the frame (bg_copy)
layout(binding = 1) uniform sampler2D zTex;    // SSAO's pass 1: +w - 3D, -w - flat over it (-0 too: flat over no geometry)
layout(binding = 2) uniform sampler2D mTex;    // the frame's own mask (R8: the alpha the main pass wrote) - or zTex again
layout(push_constant) uniform PC {
    vec4 a;   // xy - the frame's size (pixels), zw - 1 / the copy's size
    vec4 b;   // x - the barrel: the middle 1 + x times closer; y - the aberration: pixels in the corners at 1080 lines;
              // z - 1: mTex is the mask (flat below 0.5), 0: the sign of the depth tells
} pc;
layout(location = 0) out vec4 o;

bool flatAt(vec2 p) {
    ivec2 ip = clamp(ivec2(p), ivec2(0), ivec2(pc.a.xy) - 1);
    if (pc.b.z > 0.5) return texelFetch(mTex, ip, 0).r < 0.5;
    return (floatBitsToUint(texelFetch(zTex, ip, 0).r) & 0x80000000u) != 0u;
}

void main() {
    vec2 fc = gl_FragCoord.xy;
    vec3 own = texelFetch(src, ivec2(fc), 0).rgb;
    if (flatAt(fc)) { o = vec4(own, 1.0); return; }
    vec2 hs = 0.5 * pc.a.xy;
    vec2 d = fc - hs;                                       // from the middle, pixels
    float r2 = dot(d, d) / dot(hs, hs);                     // 1 in the corners: round on the screen, whatever its shape
    float k = pc.b.x;
    vec2 pg = hs + d * ((1.0 + k * r2) / (1.0 + k));        // where this pixel's colour lies (the corners: in place)
    float dl = length(d);
    vec2 dir = dl > 0.001 ? d / dl : vec2(0.0);
    float ca = pc.b.y * (pc.a.y / 1080.0) * r2;             // pixels of this frame
    vec2 lo = vec2(0.5), hi = pc.a.xy - 0.5;
    // red is read from nearer the middle, so a thing's red lies further out; blue from further out, so it lies further in
    vec2 pr = clamp(pg - dir * ca, lo, hi), pb = clamp(pg + dir * ca, lo, hi);
    pg = clamp(pg, lo, hi);
    float cr = flatAt(pr) ? own.r : textureLod(src, pr * pc.a.zw, 0.0).r;
    float cg = flatAt(pg) ? own.g : textureLod(src, pg * pc.a.zw, 0.0).g;
    float cb = flatAt(pb) ? own.b : textureLod(src, pb * pc.a.zw, 0.0).b;
    o = vec4(cr, cg, cb, 1.0);
}
