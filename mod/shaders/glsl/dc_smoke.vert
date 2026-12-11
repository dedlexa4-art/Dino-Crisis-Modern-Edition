#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — THE GUN SMOKE (09.12.2026, player: "1, 2 and 3" - after each shot a puff leaves the muzzle, the shotgun's thicker;
// a grenade leaves a cloud that settles and melts away in 2-3 s; the smoke is lit by the flash and the lamps). Particles in the
// room's coordinates, 32 places a puff (gpu_vk_raster.cpp air_fill: smk[] - the point, its age, the shot's way, kind, seed), 6
// vertices a particle without a vertex buffer (gl_VertexIndex). A muzzle's puff leaves along the shot and stops in a tenth of a
// second (the air's drag), then rises slowly and spreads, swirling; a blast's cloud bursts out in a quarter of a second, then sinks
// and spreads. A particle grows and thins out as it goes. Its light - at its own point: the room's light, the game's lamps, the
// 'glows' lights, the flash and the moon. Frame B - the raster's quaternion (wq/wt).
// 09.12.2026 (player: "do the combat and shooting first"): THE BLOOD MIST, kinds 5 and 6 - where her round went into a creature
// (memory.c dc_blood_place): a dark red burst, most of it on along the round's way and some back at her, stopped by the air within
// a tenth of a second; it hangs, sinks faster as it goes and melts within a second. Its colour - a little of the light at its
// point over a dark red; its strength - smk0.z (Blood Mist), not the smoke's.
#include "dc_vol_common.glsl"
#include "dc_air_common.glsl"
layout(location = 0) out vec4 v_col;    // the particle's colour (lit) and opacity
layout(location = 1) out vec2 v_uv;     // -1..1 across it
layout(location = 2) out vec4 v_par;    // x - its depth in this frame, y - its radius (units), z - its seed, w - its age (s)

// kinds: 0 handgun, 1 shotgun, 2 grenade launcher, 3 a grenade's blast, 4 dart (pt_renderer.c fl_shot_now, fl_blast); 5 blood,
// 6 blood - the shotgun's and the grenade's (memory.c dc_blood_place, gpu_vk_raster.cpp dcvk_blood_add)
const int   K_N[7]    = int[7](14, 28, 20, 32, 6, 12, 20);                               // particles
const float K_LIFE[7] = float[7](1.8, 2.6, 2.2, 3.2, 1.2, 0.9, 1.3);                     // seconds - SMOKE_LIFE of gpu_vk_raster.cpp
const float K_R0[7]   = float[7](45.0, 70.0, 60.0, 240.0, 30.0, 28.0, 40.0);             // a particle's radius at the start and at the
const float K_R1[7]   = float[7](230.0, 400.0, 320.0, 820.0, 130.0, 120.0, 190.0);       // end (units)
const float K_V[7]    = float[7](3500.0, 6000.0, 4500.0, 2200.0, 1500.0, 2600.0, 3400.0); // the speed it leaves with (units a second)
const float K_SPR[7]  = float[7](0.35, 0.45, 0.35, 1.0, 0.3, 0.55, 0.7);                 // the spread around the shot's way
const float K_A[7]    = float[7](0.30, 0.42, 0.36, 0.55, 0.18, 0.55, 0.6);               // opacity

void main() {
    const int id = gl_VertexIndex / 6, corner = gl_VertexIndex % 6;
    const vec2 CQ[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    const vec2 cq = CQ[corner];
    gl_Position = vec4(2.0, 2.0, 0.5, 1.0);        // off the target (dropped)
    v_col = vec4(0.0); v_uv = cq; v_par = vec4(0.0);
    if (sh.vcfg.w < 0.5) return;                   // no matrices "view <-> room"
    const int puff = id / 32, k = id % 32;
    if (puff >= min(int(air.smk0.x + 0.5), 24)) return;
    const vec4 A = air.smk[puff * 2], B = air.smk[puff * 2 + 1];
    const int kind = clamp(int(B.z + 0.5), 0, 6);
    if (k >= K_N[kind]) return;
    const float age = A.w, life = K_LIFE[kind];
    if (age < 0.0 || age >= life) return;
    const vec3 h = hash31(B.w * 7.13 + float(k) * 1.618 + 0.37), h2 = hash31(B.w * 3.71 + float(k) * 2.39 + 5.1);
    vec3 rnd = h * 2.0 - 1.0;
    rnd /= max(length(rnd), 0.2);                  // its own way, about one long
    const float sp = K_V[kind] * (0.35 + 0.65 * h2.x);
    vec3 P;
    if (kind == 3) {                               // a blast: out every way, more upwards (Y points down), then it sinks and spreads
        const vec3 dirB = vec3(rnd.x, -abs(rnd.y) * 0.8 - 0.1, rnd.z);
        P = A.xyz + dirB * (sp * 0.25 * (1.0 - exp(-age / 0.25)))
          + vec3(rnd.x * 70.0, 45.0, rnd.z * 70.0) * max(age - 0.3, 0.0);
    } else if (kind >= 5) {                        // blood: on along the round's way, some back at her; stopped at once, then it sinks
        vec3 way = vec3(B.x, 0.0, B.y);
        way = (dot(way, way) > 1e-4) ? normalize(way) : vec3(0.0);
        const float back = (h2.x < 0.3) ? -0.55 : 1.0;
        P = A.xyz + (way * back + rnd * K_SPR[kind]) * (sp * 0.07 * (1.0 - exp(-age / 0.07)))
          + vec3(0.0, (90.0 + 120.0 * h2.y) * age * age, 0.0);
    } else {                                       // a muzzle: along the shot, spread, then it rises slowly
        vec3 way = vec3(B.x, 0.0, B.y);
        way = (dot(way, way) > 1e-4) ? normalize(way) : vec3(0.0);
        P = A.xyz + (way + rnd * K_SPR[kind]) * (sp * 0.12 * (1.0 - exp(-age / 0.12)))
          + vec3(0.0, -(55.0 + 50.0 * h2.y) * age, 0.0);
    }
    P += vec3(sin(age * 1.3 + h.x * 6.283), 0.5 * sin(age * 0.9 + h.y * 6.283), sin(age * 1.1 + h.z * 6.283))
       * ((kind >= 5 ? 25.0 : 70.0) * age);                                                                                     // swirls
    const float R = mix(K_R0[kind], K_R1[kind], 1.0 - exp(-age / 0.6)) * (0.75 + 0.5 * h2.z);
    const float u = age / life;
    float a = K_A[kind] * (kind >= 5 ? air.smk0.z : air.smk0.y) * smoothstep(0.0, 0.04, age);
    a *= (kind == 3) ? 1.0 - smoothstep(0.3, 1.0, u)                             // a blast holds, then melts
       : (kind >= 5) ? 1.0 - smoothstep(0.15, 1.0, u) : (1.0 - u) * (1.0 - u);   // blood hangs a moment; a puff thins from the start
    a *= pow(K_R0[kind] / R, 0.35);                                              // grown larger - thinner
    // its light at its point (the view of frame A)
    const vec3 pA = viewOf(P);
    vec3 L = air.smk1.rgb;                                           // the room's own light
    const int nl = int(sh.vcfg.x + 0.5);
    for (int i = 0; i < 8; i++) {                                    // the game's lamps
        if (i >= nl) break;
        const float Rl = sh.vlp[i].w;
        if (Rl < 1.0) continue;
        const float at = max(1.0 - length(sh.vlp[i].xyz - pA) / Rl, 0.0);
        L += sh.vlc[i].rgb * (at * at * 0.35);
    }
    const int ng = int(sh.vspare.y + 0.5);
    for (int i = 0; i < 32; i++) {                                   // the 'glows' lights
        if (i >= ng) break;
        const vec4 gP = glP(i);
        if (gP.w < 1.0) continue;
        const float at = max(1.0 - length(gP.xyz - pA) / gP.w, 0.0);
        L += glC(i).rgb * (at * at);
    }
    if (sh.flp.w > 0.0) {                                            // the flash: the smoke at the muzzle glows with it
        const float at = max(1.0 - length(sh.flp.xyz - pA) / sh.flp.w, 0.0);
        L += sh.flc.rgb * (at * at * 1.5);
    }
    if (sh.mdir.w >= 0.0) L += sh.mcol.rgb * 0.35;                   // the moon
    vec3 col = min(L * 0.66, vec3(1.6));
    if (kind >= 5) col = vec3(0.07, 0.005, 0.004) + min(L, vec3(1.5)) * vec3(0.40, 0.035, 0.03);   // blood: dark red, a little lit
    // onto this frame's target
    const vec3 pB = (pc.wt.w > 0.5) ? qrot(pc.wq, pA) + pc.wt.xyz : pA;
    if (pB.z < 80.0) return;
    const vec2 dsp = vec2(pc.wp.x + pB.x * pc.wp.w / pB.z, pc.wp.y + pB.y * pc.wp.z / pB.z);
    const vec2 pix = (dsp - pc.view.xy) / pc.view.zw * pc.rt.xy;
    vec2 rp = vec2(R * pc.wp.w / pB.z * (pc.rt.x / pc.view.z), R * pc.wp.z / pB.z * (pc.rt.y / pc.view.w));   // its radius, pixels
    const float lim = 0.3 * pc.rt.y;
    if (rp.y > lim) { a *= lim / rp.y; rp *= lim / rp.y; }           // huge at the lens - capped, and thinner
    rp = max(rp, vec2(1.0));
    a *= smoothstep(200.0, 700.0, pB.z);                             // close to the lens it fades
    if (a <= 0.003) return;
    gl_Position = vec4((pix + cq * rp) * pc.rt.zw * 2.0 - 1.0, 0.5, 1.0);
    v_col = vec4(col, a);
    v_par = vec4(pB.z, R, mod(B.w * 1.37 + float(k) * 7.31, 97.0), age);
}
