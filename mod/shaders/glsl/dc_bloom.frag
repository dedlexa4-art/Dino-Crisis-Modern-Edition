#version 460
// 02.12.2026: HALO AROUND BRIGHT LIGHTS (gpu_vk_raster.cpp bloom_run; player: "an automatic halo around bright lights from the
// brightest points of the frame, no maps"). The finished frame (a copy made before SSAO: its alpha still holds the mask "3D /
// flat on top", dc_raster.frag aoMaskOut) -> the glow buffer E at half resolution; the blur and the addition of the glow
// (dc_glow_blur.frag, dc_glow_comp.frag) turn it into a halo. Only the brightest points of what the 3D geometry drew (mask
// >= 0.5): the interface and text stay crisp. Alpha - the share of the bright points themselves, the composite gives the halo
// on them only its "self" share (pc.a.w of dc_glow_comp.frag): the light keeps its shape, the halo lies around it.
// a: x threshold (the brightest channel), y half of the soft edge, z strength; b.xy - the frame in pixels of the source
layout(binding = 0) uniform sampler2D src;
layout(push_constant) uniform PC { vec4 a; vec4 b; } pc;
layout(location = 0) out vec4 o;
void main() {
    vec2 ts = vec2(textureSize(src, 0));
    vec2 c = gl_FragCoord.xy * 2.0;                 // between the 2x2 pixels of the frame under this point
    vec3 s = vec3(0.0);
    float ws = 0.0, self = 0.0;
    // four bilinear taps around: 4x4 pixels of the frame. Each tap is weighed by 1 / (1 + brightness) (as Karis): a lone
    // bright pixel does not flicker in the halo as the camera moves
    for (int i = 0; i < 4; i++) {
        vec2 q = clamp(c + vec2((i & 1) != 0 ? 1.0 : -1.0, (i & 2) != 0 ? 1.0 : -1.0), vec2(1.0), pc.b.xy - 1.0);
        vec4 t = texture(src, q / ts);
        float br = max(t.r, max(t.g, t.b));
        float k = smoothstep(pc.a.x - pc.a.y, pc.a.x + pc.a.y, br) * clamp((t.a - 0.25) * 4.0, 0.0, 1.0);
        float wk = 1.0 / (1.0 + br);
        s += t.rgb * (k * wk);
        ws += wk;
        self += k;
    }
    o = vec4(s / ws * pc.a.z, self * 0.25);
}
