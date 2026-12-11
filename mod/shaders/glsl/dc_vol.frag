#version 460
#extension GL_GOOGLE_include_directive : require
// DC GPU raster — ОБЪЁМНЫЙ СВЕТ У ЛАМП, проход 1 из 2 (27.09.2026, игрок: «Попробуй объемный свет у ламп сделать (дымка и
// пыль в лучах)» — пункт №4 списка улучшений от 24.09). Половинное разрешение. Луч из камеры до поверхности — глубина из
// прохода 1 SSAO (zTex: +w — 3D, −w — поверх плоское, 0 — пусто); по лучу набирается свет, рассеянный в воздухе:
//  * у ламп игры (таблица ctx+348: точка, радиус, цвет; pt_renderer.c dc_vol_frame — vlp/vlc): шар радиус × доля (par.z),
//    спад (1 − d/R)², рассеяние вперёд по Хеньи — Гринстейну (ярче, когда смотришь в сторону лампы); у ламп, у которых
//    есть карта теней персонажей, — их тень прямо в дымке;
//  * у текстур «светится» (glp/glc — те же источники, что светят на стены): своя сила, без теней.
// Воздух неровный: медленно плывущие клубы — шум в координатах КОМНАТЫ (v2r), дымка не «прилипает» к экрану.
// Шагов на лампу — par2.w, начало шага сдвинуто по узору 4x4 (проход 2 усредняет окно 4x4 — полос нет).
// 11.12.2026 (player: "poor quality of the haze near the distant lamps", screen 3): the steps went evenly along the ray, and the
// dense core round a lamp (r0 = a fifth of the radius) took one step or none - each pixel's sum leapt with its shift of the
// pattern; the 4x4 box of pass 2 left blotches of 8 pixels (2x2 blocks besides), and a distant lamp - a few pixels - came out a
// smear of squares, which FSR then sharpened. Now the steps go equi-angular (Kulla, Fajardo 2012): even in the angle the ray is
// seen at from the lamp, softened by r0 - thick where the ray passes nearest, sparse further; each step weighs by the inverse of
// its density, so the sum keeps its mean (the same haze, as bright), but leaps little. The shift - a 2x2 pattern (4 phases): pass 2
// takes a 3x3 window, the 4 phases in it weighed alike, centred on the pixel and moving smoothly with it - twice as sharp.
// Кадр B: точки луча возвращаются в пространство кадра A тем же кватернионом, что у растра (dc_raster.frag shadowViewPoint).
// Выход RGBA16F: rgb — свет дымки, a — w точки из zTex (проход 2 сводит по глубине).
#include "dc_vol_common.glsl"
layout(binding = 0) uniform sampler2D zTex;
layout(location = 0) out vec4 out_v;

// 11.12.2026: the shift of the steps - a 2x2 pattern (dc_vol_comp.frag weighs its 4 phases alike; was 4x4)
const int bayer2[4] = int[4](0, 2,
                             3, 1);

float vnoise(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash13(i), b = hash13(i + vec3(1, 0, 0)), c = hash13(i + vec3(0, 1, 0)), d = hash13(i + vec3(1, 1, 0));
    float e = hash13(i + vec3(0, 0, 1)), g = hash13(i + vec3(1, 0, 1)), h = hash13(i + vec3(0, 1, 1)), k = hash13(i + vec3(1, 1, 1));
    return mix(mix(mix(a, b, f.x), mix(c, d, f.x), f.y), mix(mix(e, g, f.x), mix(h, k, f.x), f.y), f.z);
}
// плотность воздуха в точке S: 1 ± клубы (шум в комнате, плывёт медленно)
// 09.12.2026: and near the floor the room mist thickens it (air.mist2.w; dc_mist.frag): the lamps glow through the mist
float density(vec3 S) {
    if (sh.vcfg.w < 0.5 || (pc.par2.x <= 0.0 && air.mist2.w <= 0.0)) return 1.0;
    vec3 rS = roomOf(S);
    float d = 1.0;
    if (pc.par2.x > 0.0) {
        vec3 r = rS * (1.0 / 900.0) + vec3(pc.par2.y * 0.021, pc.par2.y * 0.013, -pc.par2.y * 0.017);
        float n = vnoise(r) * 0.65 + vnoise(r * 2.3 + vec3(7.1, 3.7, 1.9)) * 0.35;
        d = max(0.0, 1.0 + pc.par2.x * (n * 2.0 - 1.0));
    }
    if (air.mist2.w > 0.0) d *= 1.0 + air.mist2.w * exp(-max(air.mist1.x - rS.y, 0.0) / max(air.mist1.y, 1.0));
    return d;
}
// рассеяние по Хеньи — Гринстейну, 1 — равномерное
float phaseHG(float c, float g) {
    float g2 = g * g;
    return (1.0 - g2) / pow(max(1.0 + g2 - 2.0 * g * c, 1e-4), 1.5);
}
// свет одной лампы, рассеянный на отрезке луча oA + dA·t, t < tEnd (t — глубина w в кадре, где строился луч)
vec3 lampHaze(vec3 L, float Rh, vec3 col, int layer, vec3 oA, vec3 dA, float tEnd, float jit, int ns) {
    if (Rh < 1.0 || max(col.r, max(col.g, col.b)) <= 0.0) return vec3(0.0);
    vec3 oc = oA - L;
    float a = dot(dA, dA), b = dot(oc, dA), c = dot(oc, oc) - Rh * Rh;
    float disc = b * b - a * c;
    if (disc <= 0.0) return vec3(0.0);
    float sq = sqrt(disc);
    float t0 = max((-b - sq) / a, 60.0), t1 = min((-b + sq) / a, tEnd);
    if (t1 <= t0) return vec3(0.0);
    bool shd = volLayerOk(layer);
    float sum = 0.0;
    const float la = sqrt(a), r0 = 0.2 * Rh;
    // 11.12.2026: equi-angular steps (the head of the file): s - the way from the point nearest to the lamp (units of the room),
    // s = A tan(th), th even from th0 to th1; A - the ray's least distance to the lamp, softened by the core r0. The density of
    // the steps along the way is 1 / (A^2 + s^2) up to a constant: each weighs by (A^2 + s^2) - the sum's mean stays
    vec3 cr = cross(oc, dA);
    const float A = sqrt(dot(cr, cr) / a + r0 * r0), tc = -b / a;
    const float th0 = atan((t0 - tc) * la / A), dth = (atan((t1 - tc) * la / A) - th0) / float(ns);
    for (int k = 0; k < 32; k++) {
        if (k >= ns) break;
        float s = A * tan(th0 + (float(k) + jit) * dth);
        float t = tc + s / la;
        vec3 S = oA + dA * t;
        vec3 toS = S - L;
        float d = length(toS);
        float at = 1.0 - d / Rh;
        if (at <= 0.0) continue;
        // 27.09 (игрок: дымка — «на местах светящихся текстур»): плотное ядро у самого источника (r0) и слабый хвост —
        // дымка держится у лампы, а не заволакивает комнату; у объектива (150..900 ед.) её нет — не пелена на весь кадр
        float q = d / r0;
        at *= at * (0.12 + 0.88 / ((1.0 + q * q) * (1.0 + q * q)));
        at *= smoothstep(150.0, 900.0, t * la);
        vec3 toEye = oA - S;
        float cth = dot(toS, toEye) / max(d * length(toEye), 1e-3);
        float v = shd ? volShadow(layer, S) : 1.0;
        sum += at * v * phaseHG(cth, pc.par.w) * density(S) * (A * A + s * s);
    }
    return col * (sum * dth / (A * Rh));          // 11.12.2026: a step's length is (A^2 + s^2) dth / A units of the room; a share of the radius
}

void main() {
    ivec2 hp = ivec2(gl_FragCoord.xy);
    ivec2 ip = hp * 2;
    if (ip.x >= int(pc.rt.x) || ip.y >= int(pc.rt.y)) { out_v = vec4(0.0); return; }
    float zs = texelFetch(zTex, ip, 0).r;
    if (zs < 0.0) { out_v = vec4(0.0, 0.0, 0.0, zs); return; }     // поверх плоское (интерфейс, текст) — без дымки
    vec2 fc = vec2(ip) + 1.0;                                      // центр своего квадрата 2x2
    vec2 ds = pc.view.xy + fc * pc.rt.zw * pc.view.zw;
    vec3 dB = vec3((ds.x - pc.wp.x) / pc.wp.w, (ds.y - pc.wp.y) / pc.wp.z, 1.0);   // точка луча при w = 1
    vec3 oA = vec3(0.0), dA = dB;
    if (pc.wt.w > 0.5) { vec4 qi = vec4(-pc.wq.xyz, pc.wq.w); oA = qrot(qi, -pc.wt.xyz); dA = qrot(qi, dB); }
    float tEnd = (zs > 0.0) ? zs : 60000.0;
    float jit = (float(bayer2[(hp.y & 1) * 2 + (hp.x & 1)]) + 0.5) / 4.0;   // 11.12.2026: 2x2 (was 4x4)
    int ns = clamp(int(pc.par2.w + 0.5), 2, 32);
    vec3 acc = vec3(0.0);
    if (pc.par.x > 0.0) {
        int nl = int(sh.vcfg.x + 0.5);
        for (int i = 0; i < 8; i++) {
            if (i >= nl) break;
            acc += lampHaze(sh.vlp[i].xyz, sh.vlp[i].w * pc.par.z, sh.vlc[i].rgb * pc.par.x, int(floor(sh.vlc[i].w + 0.5)),
                            oA, dA, tEnd, jit, ns);
        }
    }
    if (pc.par.y > 0.0) {
        int ng = int(sh.vspare.y + 0.5);       // 28.10: все места света (до 32), доля дымки - своя у каждого; 09.12.2026: и без Materials
        for (int i = 0; i < 32; i++) {
            if (i >= ng) break;
            const float hw = glHazeW(i);
            if (hw <= 0.0) continue;
            const vec4 gP = glP(i);
            acc += lampHaze(gP.xyz, gP.w * pc.par.z, glC(i).rgb * (pc.par.y * hw), -1, oA, dA, tEnd, jit, max(ns / 2, 3));
        }
    }
    out_v = vec4(acc, zs);
}
