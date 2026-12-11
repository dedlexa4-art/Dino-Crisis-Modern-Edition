#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster - ЗАТЕНЕНИЕ УГЛОВ (SSAO), проход 1 из 3 с раздельными целями (29.10.2026, пункт 10 плана скорости).
// То же, что dc_ssao_z.frag, но вместо одной цели RG32F (r = ±w, g = доля затенения) - две: R32F (±w) и R8 (сырая альфа m
// цветной цели). Проходы 2 и 3 и дымка читают глубину на каждой выборке - теперь 4 байта вместо 8. Долю затенения
// g = clamp(m * 2 - 1, 0, 1) считает проход 3 (dc_ssao_comp2.frag) из той же m: R8 хранит альфу RGBA8 без потерь,
// m * 2 - 1 точно (Штербенц), поэтому картинка та же бит в бит. DC_SSAO_ZSPLIT=0 - прежняя цель RG32F.
#ifdef DC_MS
layout(binding = 0) uniform sampler2DMS depthTex;
#else
layout(binding = 0) uniform sampler2D depthTex;
#endif
layout(binding = 1) uniform sampler2D colorTex;
// 11.12.2026: the block of passes 2 and 3 (pp_run and pp_zonly push it to this pass too): rt.xy - the frame's width and
// height, par2.w - the widest crack whose depth is filled (dc_ssao_zseal.glsl), 0 - none
layout(push_constant) uniform PC { vec4 view; vec4 wp; vec4 rt; vec4 par; vec4 par2; } pc;
layout(location = 0) out float out_z;
layout(location = 1) out float out_m;
#include "dc_ssao_zseal.glsl"

void main() {
    ivec2 ip = ivec2(gl_FragCoord.xy);
    float d = texelFetch(depthTex, ip, 0).r;
    float m = texelFetch(colorTex, ip, 0).a;
    if (d <= 0.0 && m >= 0.5 && pc.par2.w > 0.5) d = zsFill(ip, clamp(int(pc.par2.w + 0.5), 1, 3));   // 11.12.2026: a crack
    float w = (d > 0.0) ? 128.0 / d : 0.0;
    out_z = (m >= 0.5) ? w : -w;
    out_m = m;
}
