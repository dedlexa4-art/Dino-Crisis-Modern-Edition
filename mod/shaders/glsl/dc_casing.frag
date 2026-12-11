#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — THE SHELL CASINGS (11.12.2026), a case's pixel (dc_casing.vert): the silhouette of a small cylinder - the band of
// its side and the ellipses of its two ends - with a pixel's soft edge. The side is shaded as a cylinder across it: the brass gives
// back the light in its own colour with a glint along it, the shell's red hull is plastic on a brass head; the end that faces the
// camera is flat - the brass case's open mouth dark inside, the head with its primer, the shell's crimped mouth. Hidden where the
// scene is nearer (zTex), never over the interface; the game's veil dims it as the frame. A shadow - a soft dark patch, only on the
// surface where it lies (the scene's depth there is the patch's). Premultiplied over the frame (gpu_vk_raster.cpp v_mkPipe, blend 3).
#include "dc_vol_common.glsl"
#include "dc_air_common.glsl"
layout(binding = 0) uniform sampler2D zTex;
layout(location = 0) in vec4 v_q;
layout(location = 1) flat in vec4 v_shape;
layout(location = 2) flat in vec4 v_w;
layout(location = 3) flat in vec4 v_u;
layout(location = 4) flat in vec4 v_ax;
layout(location = 5) flat in vec4 v_amb;
layout(location = 6) flat in vec4 v_key;
layout(location = 7) flat in vec4 v_kd;
layout(location = 0) out vec4 out_color;

// the distance (px) from p to the ellipse with the half-axes ab, true near its edge; below 0 inside
float ellDist(vec2 p, vec2 ab) {
    const vec2 q = p / ab;
    const float k0 = length(q), k1 = length(q / ab);
    return (k1 > 1e-6) ? k0 * (k0 - 1.0) / k1 : -min(ab.x, ab.y);
}

void main() {
    const float zc = texelFetch(zTex, ivec2(gl_FragCoord.xy), 0).r;
    if (zc < 0.0) discard;                                                   // the interface over the world
    const int kind = int(v_shape.w + 0.5);
    if (kind == 2) {                                                         // a shadow: only on the surface it lies on
        if (zc <= 0.0 || abs(zc - v_q.z) > 25.0 + 0.012 * v_q.z) discard;
        const float a = v_q.w * (1.0 - smoothstep(0.2, 1.0, length(v_q.xy)));
        if (a <= 0.003) discard;
        out_color = vec4(0.0, 0.0, 0.0, a);
        return;
    }
    const float len = v_shape.x, rp = v_shape.y, re = v_shape.z;
    const vec2 p = v_q.xy, ab = vec2(re, rp);
    const vec2 bq = vec2(abs(p.x - 0.5 * len) - 0.5 * len, abs(p.y) - rp);
    const float dBand = length(max(bq, 0.0)) + min(max(bq.x, bq.y), 0.0);
    const float d = min(dBand, min(ellDist(p, ab), ellDist(p - vec2(len, 0.0), ab)));
    const float cov = clamp(0.5 - d, 0.0, 1.0);                              // a pixel's soft edge
    if (cov <= 0.0) discard;
    const float ca = v_u.w;
    const vec3 aB = v_ax.xyz, w = v_w.xyz, u = v_u.xyz;
    const vec3 eye = normalize(w * sqrt(max(1.0 - ca * ca, 0.0)) + aB * ca);
    const bool mouth = ca >= 0.0;                                            // which end faces the camera
    const float rho = length((mouth ? p - vec2(len, 0.0) : p) / ab);         // 0 at that end's centre, 1 at its rim
    const bool onEnd = rho < 1.0;
    vec3 N;
    float zs;                                                                // the depth of its surface here
    const float fx = clamp(p.x / max(len, 1e-3), 0.0, 1.0);                 // 0 at the head, 1 at the mouth
    if (onEnd) {                                                             // the end's plane on this pixel's ray
        N = mouth ? aB : -aB;
        const vec2 ds = pc.view.xy + gl_FragCoord.xy * pc.rt.zw * pc.view.zw;
        const float den = dot(vec3((ds.x - pc.wp.x) / pc.wp.w, (ds.y - pc.wp.y) / pc.wp.z, 1.0), aB);
        zs = (abs(den) > 1e-4) ? v_kd.w / den : (mouth ? v_w.w : v_q.z);
    } else {                                                                 // its axis there (1/depth even on the screen), then the side
        const float s = clamp(p.y / rp, -1.0, 1.0);
        N = normalize(u * s + w * sqrt(max(1.0 - s * s, 0.0)));
        zs = 1.0 / ((1.0 - fx) / v_q.z + fx / v_w.w) + v_ax.w * N.z;
    }
    zs = clamp(zs, min(v_q.z, v_w.w) - v_ax.w, max(v_q.z, v_w.w) + v_ax.w);   // never past the case itself (a ray grazing an end)
    if (zc > 0.0 && zc < zs - (8.0 + 0.004 * zs)) discard;                  // the scene is nearer here
    // what it is made of: the brass; the shell - a red hull on a brass head (a fifth of it from the head's end)
    const vec3 BRASS = mix(vec3(0.86, 0.66, 0.30), vec3(0.74, 0.50, 0.24), v_amb.w * 0.6);
    const bool metal = kind == 0 || (onEnd ? !mouth : fx < 0.22);
    vec3 base = metal ? BRASS : vec3(0.60, 0.08, 0.06);
    float dark = 1.0;
    if (onEnd) {
        if (kind == 0 && mouth && rho < 0.78) dark = 0.12;                  // the brass case's open mouth
        else if (!mouth && rho < 0.32) base = mix(base, vec3(0.75, 0.70, 0.62), 0.5);   // the primer
        else if (kind == 1 && mouth) dark = 0.55 + 0.45 * rho;              // the shell's crimp folds in
    }
    const vec3 Lk = v_kd.xyz, H = normalize(Lk + eye);
    const float ndl = dot(N, Lk), ndh = max(dot(N, H), 0.0), nde = max(dot(N, eye), 0.0);
    const float shin = mix(8.0, 28.0, clamp((rp - 1.0) / 4.0, 0.0, 1.0));  // a thin case - a broader glint (no flicker)
    vec3 col;
    if (metal) {
        const float fr = pow(1.0 - nde, 4.0);
        col = base * (v_amb.rgb * (0.55 + 0.6 * fr) + v_key.rgb * (0.3 * max(ndl, 0.0) + 2.0 * pow(ndh, shin)))
            + v_key.rgb * (0.25 * pow(ndh, shin * 3.0));
    } else {
        col = base * (v_amb.rgb * 0.9 + v_key.rgb * (0.15 + 0.85 * max(ndl, 0.0))) + v_key.rgb * (0.3 * pow(ndh, shin * 0.7));
    }
    col = min(col * dark, vec3(2.0));
    const float a = cov * v_q.w;
    out_color = vec4(airVeil(col, gl_FragCoord.y) * a, a);
}
