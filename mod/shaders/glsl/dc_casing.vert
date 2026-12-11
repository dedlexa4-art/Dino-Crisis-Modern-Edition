#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — THE SHELL CASINGS (11.12.2026, player: "let's do the casings"): the handgun's spent brass and the shotgun's shells,
// in flight and where they fell (gpu_vk_raster.cpp «THE SHELL CASINGS»: their motion is worked out there; cas[] of the air block -
// three vec4 a case: its centre in the room and opacity, its axis from the head to the mouth and kind, the floor's Y, its radius,
// length and seed). Two quads a case without a vertex buffer (gl_VertexIndex): first every contact shadow - a soft dark patch on
// the floor under a case, fading as it rises - then the cases themselves: on the screen a case is the shape of a small cylinder,
// the band of its side with the ellipses of its two ends (dc_casing.frag). Its light - at its centre, as the smoke's: the room's
// own light all round and a key light summed from the game's lamps, the 'glows' lights, the flash and the moon (from where most of
// it comes - for the glint). A case at rest over a floor far below it fades (it went past a step: the floor under her feet is not
// the floor everywhere). Frame B - the raster's quaternion (wq/wt).
#include "dc_vol_common.glsl"
#include "dc_air_common.glsl"
layout(binding = 0) uniform sampler2D zTex;
layout(location = 0) out vec4 v_q;           // x, y - the pixel in the case's frame: along from its head end, across (px); z - the depth
                                             // of its head end (a shadow: of the patch here); w - opacity
layout(location = 1) flat out vec4 v_shape;  // x - its length on the screen (px), y - its radius (px), z - its ends' half-width along
                                             // it (px), w - kind: 0 the brass, 1 the shell, 2 a shadow
layout(location = 2) flat out vec4 v_w;      // xyz - the side's normal that faces the camera (the view of this frame), w - the depth
                                             // of its mouth's end (1/depth goes evenly along it on the screen)
layout(location = 3) flat out vec4 v_u;      // xyz - the side's normal at its edge across (+), w - how much its axis points at the
                                             // camera (the cosine: + its mouth faces it, - its head)
layout(location = 4) flat out vec4 v_ax;     // xyz - its axis, head -> mouth (this frame), w - its radius (units)
layout(location = 5) flat out vec4 v_amb;    // rgb - the light all round, w - its seed
layout(location = 6) flat out vec4 v_key;    // rgb - the key light
layout(location = 7) flat out vec4 v_kd;     // xyz - from where the key light comes (this frame), w - the plane of the end that faces
                                             // the camera: dot(its axis, a point of it)

vec3 dirOfRoom(vec3 r) { return vec3(dot(sh.r2v[0].xyz, r), dot(sh.r2v[1].xyz, r), dot(sh.r2v[2].xyz, r)); }   // room -> view A
vec3 toThis(vec3 pA) { return (pc.wt.w > 0.5) ? qrot(pc.wq, pA) + pc.wt.xyz : pA; }                            // view A -> this
vec3 dirThis(vec3 dA) { return (pc.wt.w > 0.5) ? qrot(pc.wq, dA) : dA; }
vec2 pixOf(vec3 p) {                                                         // a point of this frame's view -> its pixel
    const vec2 dsp = vec2(pc.wp.x + p.x * pc.wp.w / p.z, pc.wp.y + p.y * pc.wp.z / p.z);
    return (dsp - pc.view.xy) / pc.view.zw * pc.rt.xy;
}
float lum(vec3 c) { return dot(c, vec3(0.30, 0.59, 0.11)); }

void main() {
    const vec2 CQ[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    const int idx = gl_VertexIndex / 6;
    const vec2 cq = CQ[gl_VertexIndex % 6];
    gl_Position = vec4(2.0, 2.0, 0.5, 1.0);                                  // off the target (dropped)
    v_q = vec4(0.0); v_shape = vec4(0.0); v_w = vec4(0.0); v_u = vec4(0.0); v_ax = vec4(0.0);
    v_amb = vec4(0.0); v_key = vec4(0.0); v_kd = vec4(0.0);
    if (sh.vcfg.w < 0.5) return;                                             // no matrices "view <-> room"
    const int n = min(int(air.smk0.w + 0.5), 48);
    if (idx >= 2 * n) return;
    const bool shadow = idx < n;                                             // the shadows first, then the cases over them
    const int c = shadow ? idx : idx - n;
    const vec4 C0 = air.cas[c * 3], C1 = air.cas[c * 3 + 1], C2 = air.cas[c * 3 + 2];
    float alpha = C0.w;
    if (alpha <= 0.003) return;
    const vec3 P = C0.xyz;
    const vec3 A = (dot(C1.xyz, C1.xyz) > 1e-6) ? normalize(C1.xyz) : vec3(1.0, 0.0, 0.0);
    const float R = max(C2.y, 1.0), L = max(C2.z, 2.0);
    const vec3 cA = viewOf(P), cB = toThis(cA);
    if (cB.z < 200.0) return;                                                // at the lens - none
    const vec2 cp = pixOf(cB);
    const float rise = (C2.x - R) - P.y;                                     // how high its centre is over where it lies (Y down)
    if (rise < 1.0) {                                                        // at rest: the scene behind its centre is the floor
        const ivec2 zs = textureSize(zTex, 0);                               // it lies on - unless that is far below (a step)
        const float zf = texelFetch(zTex, clamp(ivec2(cp), ivec2(0), zs - 1), 0).r;
        const float T = 12.0 * R + 0.03 * cB.z;
        if (zf > 0.0) alpha *= 1.0 - smoothstep(T, 2.0 * T, zf - cB.z);
        if (alpha <= 0.003) return;
    }
    if (shadow) {
        const float h = max(rise, 0.0);
        const float a = 0.32 * alpha * (1.0 - smoothstep(0.0, 160.0, h));
        if (a <= 0.003) return;
        vec3 ah = vec3(A.x, 0.0, A.z);
        const float hl = length(ah);
        ah = (hl > 1e-3) ? ah / hl : vec3(1.0, 0.0, 0.0);
        const vec3 sd = vec3(-ah.z, 0.0, ah.x);                              // across it on the floor
        const float ex = 0.5 * L * max(hl, 0.35) + 1.3 * R + 0.3 * h, ey = 1.7 * R + 0.3 * h;   // its half-sizes: it spreads as it rises
        const vec3 F0 = vec3(P.x, C2.x, P.z);
        float zmin = 1e9;                                                    // every corner in front of the lens, or none drawn
        for (int i = 0; i < 4; i++) {
            const vec2 k = vec2((i & 1) != 0 ? 1.0 : -1.0, (i & 2) != 0 ? 1.0 : -1.0);
            zmin = min(zmin, toThis(viewOf(F0 + ah * (k.x * ex) + sd * (k.y * ey))).z);
        }
        if (zmin < 80.0) return;
        const vec2 cc = cq * 2.0 - 1.0;
        const vec3 fB = toThis(viewOf(F0 + ah * (cc.x * ex) + sd * (cc.y * ey)));
        gl_Position = vec4(pixOf(fB) * pc.rt.zw * 2.0 - 1.0, 0.5, 1.0);
        v_q = vec4(cc, fB.z, a);
        v_shape = vec4(0.0, 0.0, 0.0, 2.0);
        return;
    }
    // the case: its two ends on the screen and its radius in pixels
    const vec3 aB = normalize(dirThis(dirOfRoom(A)));
    const vec3 e0 = cB - aB * (0.5 * L), e1 = cB + aB * (0.5 * L);          // its head and its mouth
    if (e0.z < 80.0 || e1.z < 80.0) return;
    const vec2 s0 = pixOf(e0), s1 = pixOf(e1);
    const vec2 kxy = vec2(pc.wp.w / cB.z * (pc.rt.x / pc.view.z), pc.wp.z / cB.z * (pc.rt.y / pc.view.w));   // pixels a unit there
    float rp = R * sqrt(max(kxy.x * kxy.y, 0.0));
    if (rp < 0.7) { alpha *= rp / 0.7; rp = 0.7; }                           // thinner than a pixel - a pixel wide and fainter
    if (alpha <= 0.003) return;
    const vec2 dv = s1 - s0;
    const float len = length(dv);
    const vec2 t = (len > 1e-3) ? dv / len : vec2(1.0, 0.0), nr = vec2(-t.y, t.x);
    const vec3 eye = normalize(-cB);
    const float ca = dot(aB, eye);
    const float re = max(rp * abs(ca), 0.35);                                // its ends: ellipses re along it, rp across
    const float qx = mix(-re - 1.0, len + re + 1.0, cq.x), qy = mix(-rp - 1.0, rp + 1.0, cq.y);   // a pixel more all round (the edge)
    gl_Position = vec4((s0 + t * qx + nr * qy) * pc.rt.zw * 2.0 - 1.0, 0.5, 1.0);
    // the side's normals: w faces the camera, u across it - turned to the screen's "across" (nr)
    vec3 w = eye - aB * ca;
    w = (dot(w, w) > 1e-6) ? normalize(w) : normalize(cross(aB, (abs(aB.x) < 0.9) ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
    vec3 u = normalize(cross(aB, w));
    const vec2 su = vec2(pc.wp.w * (u.x * cB.z - cB.x * u.z), pc.wp.z * (u.y * cB.z - cB.y * u.z)) * (pc.rt.xy / pc.view.zw);
    if (dot(su, nr) < 0.0) u = -u;
    // its light at its centre (the view of frame A), as the smoke's
    vec3 amb = air.smk1.rgb, key = vec3(0.0), kd = vec3(0.0);
    const int nl = int(sh.vcfg.x + 0.5);
    for (int i = 0; i < 8; i++) {                                            // the game's lamps
        if (i >= nl) break;
        const float Rl = sh.vlp[i].w;
        if (Rl < 1.0) continue;
        const vec3 dl = sh.vlp[i].xyz - cA;
        const float dist = length(dl), at = max(1.0 - dist / Rl, 0.0);
        const vec3 lc = sh.vlc[i].rgb * (at * at * 0.5);
        key += lc; kd += dl / max(dist, 1.0) * lum(lc);
    }
    const int ng = int(sh.vspare.y + 0.5);
    for (int i = 0; i < 32; i++) {                                           // the 'glows' lights
        if (i >= ng) break;
        const vec4 gP = glP(i);
        if (gP.w < 1.0) continue;
        const vec3 dl = gP.xyz - cA;
        const float dist = length(dl), at = max(1.0 - dist / gP.w, 0.0);
        const vec3 lc = glC(i).rgb * (at * at);
        key += lc; kd += dl / max(dist, 1.0) * lum(lc);
    }
    if (sh.flp.w > 0.0) {                                                    // the flash: the brass leaving the gun flares with it
        const vec3 dl = sh.flp.xyz - cA;
        const float dist = length(dl), at = max(1.0 - dist / sh.flp.w, 0.0);
        const vec3 lc = sh.flc.rgb * (at * at * 1.6);
        key += lc; kd += dl / max(dist, 1.0) * lum(lc);
    }
    if (sh.mdir.w >= 0.0) {                                                  // the moon (its way - towards it)
        const vec3 lc = sh.mcol.rgb * 0.8;
        key += lc; kd += normalize(sh.mdir.xyz) * lum(lc);
        amb += sh.mcol.rgb * 0.15;
    }
    if (dot(kd, kd) < 1e-10) kd = dirOfRoom(vec3(0.3, -1.0, 0.2));          // no light to speak of - from above
    v_q = vec4(qx, qy, e0.z, alpha);
    v_shape = vec4(len, rp, re, (C1.w > 0.5) ? 1.0 : 0.0);
    v_w = vec4(w, e1.z);
    v_u = vec4(u, ca);
    v_ax = vec4(aB, R);
    v_amb = vec4(amb, C2.w);
    v_key = vec4(min(key, vec3(3.0)), 0.0);
    v_kd = vec4(normalize(dirThis(kd)), dot(aB, (ca >= 0.0) ? e1 : e0));
}
