// DC GPU raster — THE AIR (09.12.2026, player: "1, 2 and 3" - the room mist and the gun smoke): what dc_mist.frag and
// dc_smoke.vert/.frag share. After dc_vol_common.glsl (the blocks ShadowUBO and AirUBO, the push constants, roomOf / viewOf, qrot).

// the ray of the target's pixel fc (its centre, pixels of the target) in the view space of frame A: from oA along dA, the point at
// depth t of this frame (zTex) is oA + dA·t - as dc_vol.frag builds it (frame B: back into frame A with the raster's quaternion)
void airRay(vec2 fc, out vec3 oA, out vec3 dA) {
    vec2 ds = pc.view.xy + fc * pc.rt.zw * pc.view.zw;
    vec3 dB = vec3((ds.x - pc.wp.x) / pc.wp.w, (ds.y - pc.wp.y) / pc.wp.z, 1.0);
    oA = vec3(0.0); dA = dB;
    if (pc.wt.w > 0.5) { vec4 qi = vec4(-pc.wq.xyz, pc.wq.w); oA = qrot(qi, -pc.wt.xyz); dA = qrot(qi, dB); }
}

float airHash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
// value noise on a plane, 0..1: four hashes - cheap enough for every pixel on the Steam Deck
float airNoise(vec2 x) {
    vec2 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float a = airHash(i), b = airHash(i + vec2(1.0, 0.0)), c = airHash(i + vec2(0.0, 1.0)), d = airHash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// the game's veil (the fade of a cut, the cinema bars: gpu_vk_raster.cpp veil_collect) dims what we lay on the frame, as it dims the
// whole frame - as the haze's addition does (dc_vol_comp.frag)
vec3 airVeil(vec3 c, float fy) {
    int nv = int(sh.vspare.x + 0.5);
    for (int i = 0; i < 4; i++) {
        if (i >= nv) break;
        vec4 V = sh.veilV[i];
        if (fy >= V.x && fy < V.y) c = max(c * V.z - vec3(V.w), vec3(0.0));
    }
    return c;
}
