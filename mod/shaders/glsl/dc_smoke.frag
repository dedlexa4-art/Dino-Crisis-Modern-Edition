#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — THE GUN SMOKE (09.12.2026), a particle's pixel: a soft round puff broken by noise (each its own, turning slowly),
// soft against the surface behind it (zTex: into a wall it fades, it is not cut), not over the interface; the game's veil dims it as
// the frame. Premultiplied over the frame (gpu_vk_raster.cpp v_mkPipe, blend 3; the frame's alpha stays).
#include "dc_vol_common.glsl"
#include "dc_air_common.glsl"
layout(binding = 0) uniform sampler2D zTex;
layout(location = 0) in vec4 v_col;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec4 v_par;
layout(location = 0) out vec4 out_color;

void main() {
    const float zc = texelFetch(zTex, ivec2(gl_FragCoord.xy), 0).r;
    if (zc < 0.0) discard;                                  // the interface over the world
    const float r2 = dot(v_uv, v_uv);
    if (r2 >= 1.0) discard;
    float a = v_col.a * (1.0 - r2) * sqrt(1.0 - r2);        // soft to its edge
    const float an = v_par.z + v_par.w * 0.5;
    const vec2 q = mat2(cos(an), sin(an), -sin(an), cos(an)) * v_uv;
    a *= 0.45 + 1.1 * airNoise(q * 1.8 + vec2(v_par.z * 3.1, v_par.z * 1.7));
    if (zc > 0.0) a *= clamp((zc - v_par.x) / max(v_par.y * 0.6, 20.0), 0.0, 1.0);
    if (a <= 0.002) discard;
    out_color = vec4(airVeil(v_col.rgb, gl_FragCoord.y) * a, a);
}
