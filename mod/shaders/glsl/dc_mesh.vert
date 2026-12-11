#version 460
#extension GL_GOOGLE_include_directive : require
// 06.10.2026: меш из mods — основной проход и кадр B (то же, что dc_raster.vert для потока примитивов, но вершина считается
// здесь: dc_mesh_common.glsl). Выход — те же переменные, фрагментная ступень — тот же dc_raster.frag.
#include "dc_mesh_common.glsl"

layout(push_constant) uniform PC {
    vec4 view;
    vec4 params;
    vec4 prevRect;
    vec4 prevMap;
    vec4 wq;          // кадр B: поворот видового пространства
    vec4 wt;          // xyz перенос; w > 0.5 — кадр B
    vec4 wd;          // xyz сдвиг Регины (F_ACTOR); w > 0.5 — прицеливание (её не трогать)
    vec4 wp;
} pc;

layout(binding = 4, std140) uniform ShadowUBO {
    mat4 vp[4];
    vec4 par[4];
    vec4 lpos[4];
    vec4 cfg;
    vec4 cfg2;
    vec4 flp;
    vec4 flc;
    vec4 mdir;
    vec4 mcol;
    vec4 rfp;
    vec4 rfc;
    vec4 rfm0;
    vec4 rfm1;
    vec4 mpf;
    vec4 spare;
    // 19.10.2026: её собственный доворот в кадрах между тактами (gpu_vk_raster.cpp warp_pc_make, ячейки 528..535; поля
    // dc_raster.frag до них - здесь только ради раскладки блока)
    vec4 pad144_[96];
    vec4 hq;          // кватернион её поворота в видовом пространстве кадра A (доля пути)
    vec4 hc;          // xyz - точка на её вертикальной оси (вид кадра A), w > 0.5 - доворот есть
    // 09.12.2026: her bones, the pairs of pieces and the rows of the actors between ticks - the same cells as in dc_raster.vert
    // (gpu_vk_raster.cpp arm_warp_make 536..663, pair_pc_make / actor_warp_make 664..)
    vec4 bq[16];      // quaternion of the vertices of her bone in the view of frame A
    vec4 bt[16];      // xyz - translation, w > 0.5 - the bone moves
    vec4 pq;          // x > 0.5 - pairs of pieces instead of the camera; w > 0.5 - rows of the actors in pr[]
    vec4 pr[768];     // two rows a node of an actor (row = slot * 24 + node): quaternion; translation, w > 0.5 - it moves
} sh;

vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

// 09.12.2026 - MODELS FROM MODS BETWEEN TICKS (dc_meshrep.cpp owner_code; instance [8].y - whose bones, [8].z - the node of an
// attachment + 1). The game's own vertices go bone by bone from the pose of this tick to the next one (dc_raster.vert): her
// bones (bq, bt), the nodes of enemies and NPC (rows pr). A model from mods stood at the pose of the tick - now the point of each
// of its bones in our view of frame A goes the way of the same bone of the game, then the weights blend them, as mesh_vertex.
// own: 11 - her bones, 1..10 - the rows of the actor of slot own - 1. false - that bone stands in this frame
bool bone_move(int own, int b, inout vec3 v) {
    if (b < 0) return false;
    if (own == 11) {
        if (b >= 16 || sh.bt[b].w <= 0.5) return false;
        v = qrot(sh.bq[b], v) + sh.bt[b].xyz;
        return true;
    }
    if (own < 1 || own > 10 || b >= 24 || sh.pq.w <= 0.5) return false;
    const int r = ((own - 1) * 24 + b) * 2;
    if (sh.pr[r + 1].w <= 0.5) return false;
    v = qrot(sh.pr[r], v) + sh.pr[r + 1].xyz;
    return true;
}
// the view point of the vertex (as mesh_vertex: before the depth multiplier) with each of its bones moved; p - mesh_vertex's
// point, moved - some bone of it went (else p as is)
vec3 mesh_moved(int own, int abone, vec3 p, out bool moved) {
    const int I = gl_InstanceIndex * 9;
    const vec4 misc = mi[I + 1], bk = mi[I + 3], rg = mi[I + 4];
    const vec4 d0 = mi[I + 5], d1 = mi[I + 6], d2 = mi[I + 7];   // our camera of frame A (as mesh_vertex)
    const int base = int(mi[I + 8].x + 0.5), nb = int(bk.w + 0.5), root = int(rg.w + 0.5);
    moved = false;
    if (misc.z >= 0.5) {                                         // a group (an attachment): one bone - the node it hangs on
        vec3 v = p;
        moved = bone_move(own, abone, v);
        return v;
    }
    vec3 s = vec3(0.0);
    float ws = 0.0;
    for (int k = 0; k < 4; k++) {
        const float w = in_wt[k];
        if (w <= 0.0) continue;
        int b = int(in_j[k]);
        if (b >= nb) b = root;
        const int o = (base + b) * 10;
        vec3 v = mb_rot(o, in_p - mb[o + 3].xyz) + vec3(mb[o].w, mb[o + 1].w, mb[o + 2].w);
        v = vec3(dot(d0.xyz, v) + d0.w, dot(d1.xyz, v) + d1.w, dot(d2.xyz, v) + d2.w);
        if (bone_move(own, b, v)) moved = true;
        s += w * v;
        ws += w;
    }
    if (!moved || ws <= 0.0) { moved = false; return p; }
    return s / ws;
}

layout(location = 0)      out vec2 v_uv;
layout(location = 1)      out vec3 v_color;
layout(location = 2) flat out ivec4 v_info;
layout(location = 3) flat out vec2  v_uvp;
layout(location = 4)      out vec3  v_view;
layout(location = 5) flat out int   v_rep;
layout(location = 6)      out vec2  v_repuv;
layout(location = 7)      out float v_glint;   // 12.10: блеск предметов (dc_raster.vert) - у мешей из mods нет

void main() {
    vec3 p, col;
    mesh_vertex(true, p, col);
    const int I = gl_InstanceIndex * 9;
    const vec4 pr = mi[I], misc = mi[I + 1], info = mi[I + 2];
    const float zmul = misc.x, seq = misc.y;
    v_uv = vec2(0.0);
    v_uvp = vec2(0.0);
    v_color = col;
    v_info = ivec4(round(info));
    v_rep = int(round(in_slot));
    v_repuv = in_uv;
    v_glint = 0.0;
    const vec3 q = p * zmul;                               // видовая точка с множителем глубины (как поток: экран — от p)
    const bool fx = sh.cfg.x > 0.5 || sh.flp.w > 0.0 || sh.rfc.w > 0.5 || sh.spare.x > 0.5 || sh.spare.y > 0.5;   /* 19.10: и свет текстур, блики */
    if (pc.wt.w > 0.5) {                                   // кадр B — как ветка перепроецирования dc_raster.vert
        vec3 b = q;
        const int own = int(mi[I + 8].y + 0.5), abone = int(mi[I + 8].z + 0.5) - 1;   // 09.12.2026 (dc_meshrep.cpp gpu_draw)
        // 09.12.2026: her attachment from mods (the gun in her hand) is hers as well - her turn, the pivot and aiming, as
        // dc_raster.vert takes the game's gun; pairs of pieces (doors) - neither her turn nor bones, as there
        const bool actor = (v_info.w & 16) != 0 || own == 11;
        const bool pairs = sh.pq.x > 0.5;
        const bool hturn = !pairs && actor && sh.hc.w > 0.5 && !(pc.wd.w > 0.5);   // 19.10: её доворот (dc_raster.vert)
        bool arw = false;                                  // 09.12.2026: a row of the actor moved the vertex (its shadow below)
        if (!pairs && own > 0) {                           // 09.12.2026: its bones - their share of the way to the next pose
            bool mv;
            const vec3 m = mesh_moved(own, abone, p, mv);
            if (mv) { b = m * zmul; arw = own <= 10; }
        }
        if (!pairs && !(actor && pc.wd.w > 0.5)) {
            if (hturn) b = sh.hc.xyz + qrot(sh.hq, b - sh.hc.xyz);
            if (actor) b += pc.wd.xyz;
            b = qrot(pc.wq, b) + pc.wt.xyz;
        }
        float zw = min(128.0, b.z * 0.999);
        zw *= 1.0 + seq * 2e-7;
        gl_Position = vec4(mesh_clip(pr, pc.view, b), zw, b.z);
        // 09.12.2026: the shadow map is of the pose of frame A - a vertex moved by a row of the actor gives its point of frame A
        // through the camera, while the fragment takes the shadow (as dc_raster.vert)
        const bool arsh = arw && sh.cfg.x > 0.5 && ((v_info.w & 8388608) == 0 || sh.cfg2.x > 0.5);
        v_view = fx ? ((pairs || hturn) ? q : (arsh ? qrot(pc.wq, q) + pc.wt.xyz : b)) : vec3(0.0);   // 19.10: при довороте - точка кадра A
        return;
    }
    v_view = (fx && q.z >= 1.5) ? q : vec3(0.0);
    float zc = min(128.0, q.z * 0.999);
    zc *= 1.0 + seq * 2e-7;
    gl_Position = vec4(mesh_clip(pr, pc.view, p) * zmul, zc, q.z);
}
