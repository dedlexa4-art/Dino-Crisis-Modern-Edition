#version 460
// 03.11.2026: глубина растра = K / w; K задаёт gpu_vk_raster.cpp (dcvk_depth_spec, DC_DEPTH_K), 128 - как было
layout(constant_id = 40) const float DC_DEPTH_K = 128.0;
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
    // 16.11.2026 (v1.08): её кости между тактами - теперь и модели из mods вместо неё (mbw_vertex ниже)
    vec4 bq[16];      // quaternion of the vertices of her bone in the view of frame A
    vec4 bt[16];      // xyz - translation, w > 0.5 - the bone moves
    vec4 pq;          // x > 0.5 - pairs of pieces instead of the camera; w > 0.5 - rows of the actors in pr[]
    vec4 pr[768];     // two rows a node of an actor (row = slot * 24 + node): quaternion; translation, w > 0.5 - it moves
    // 10.11.2026 ночь (v1.08): до lmc - только ради раскладки (dc_raster.vert: glp3_, glc3_, ghz_, spp2_, spc2_)
    vec4 pad664_[16 + 16 + 8 + 12 + 12];
    vec4 lmc;         // запечённый свет комнаты: x > 0.5 - карта этого кадра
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

// 16.11.2026 (the player, Aya in place of Regina: "the replaced model runs at low FPS for some reason, it lags", the FPS counter
// 164-166). THE MODEL'S BONES BETWEEN TICKS. The game's Regina moves each of her bones its share of the way from this tick's
// pose to the next one (arm_warp_make: bone b - a turn bq[b] and a move bt[b] of her vertices of frame A, our view); a model
// from mods got only her turn and the pivot, its arms and legs went at the tick rate. Its joints are its own, not the game's
// (dc_meshrep.cpp retarget: the turns of the bones are the game's, the joint of a bone hangs off its parent's joint by the
// model's lengths), so a bone's move of the game's joint does not carry the model's joint: for the model the move of bone f is
// c'f = c'parent + (Mparent - Mf) Pf, where Pf is the model's joint of bone f in frame A (our view) and the root keeps the
// game's move (its joint is fixed to the root bone). Then a vertex of bone f: Mf v + c'f = Mf v + c_root + the sum over f and
// its ancestors below the root of (Mparent - Mk) Pk - exact for a skeleton with joints at other places; with the game's joints
// it gives the game's moves. A bone without a move (bt.w = 0) stands (M = 1, c = 0), as the game's vertices do.
// mb[o + 3].w = 1000 + the parent (999 - a root): no such mark - the old way (dc_meshrep.cpp, DC_MESH_BONE_WARP=0)
vec4 mbw_q(int b) { return (b >= 0 && b < 16 && sh.bt[b].w > 0.5) ? sh.bq[b] : vec4(0.0, 0.0, 0.0, 1.0); }
bool mbw_on() {
    const int I = gl_InstanceIndex * 9;
    const int base = int(mi[I + 8].x + 0.5), root = int(mi[I + 4].w + 0.5);
    return mb[(base + root) * 10 + 3].w > 998.5;
}
// the point of a vertex of frame A (our view, before the depth multiplier) -> the share of the way of its bones; dom - the bone
// with the largest weight (its turn - for the normal)
vec3 mbw_vertex(vec3 pA, out int dom) {
    const int I = gl_InstanceIndex * 9;
    const vec4 bk = mi[I + 3], rg = mi[I + 4];
    const int base = int(mi[I + 8].x + 0.5), nb = int(bk.w + 0.5), root = int(rg.w + 0.5);
    const vec4 d0 = mi[I + 5], d1 = mi[I + 6], d2 = mi[I + 7];   // our camera's transfer (as mesh_vertex)
    vec3 s = vec3(0.0);
    float ws = 0.0, best = -1.0;
    dom = root;
    for (int k = 0; k < 4; k++) {
        const float w = in_wt[k];
        if (w <= 0.0) continue;
        int b = int(in_j[k]);
        if (b >= nb) b = root;
        const int o = (base + b) * 10;
        const vec3 u = mb_rot(o, in_p - mb[o + 3].xyz) + vec3(mb[o].w, mb[o + 1].w, mb[o + 2].w);
        const vec3 v = vec3(dot(d0.xyz, u) + d0.w, dot(d1.xyz, u) + d1.w, dot(d2.xyz, u) + d2.w);
        vec3 r = qrot(mbw_q(b), v);
        bool closed = false;
        int f = b;
        for (int it = 0; it < 16; it++) {
            const int of = (base + f) * 10;
            const int par = int(mb[of + 3].w + 0.5) - 1000;
            if (par < 0 || par >= nb) {                          // the root: its own move
                if (f >= 0 && f < 16 && sh.bt[f].w > 0.5) r += sh.bt[f].xyz;
                closed = true;
                break;
            }
            const vec3 j = vec3(mb[of].w, mb[of + 1].w, mb[of + 2].w);   // the model's joint of bone f, frame A
            const vec3 P = vec3(dot(d0.xyz, j) + d0.w, dot(d1.xyz, j) + d1.w, dot(d2.xyz, j) + d2.w);
            r += qrot(mbw_q(par), P) - qrot(mbw_q(f), P);
            f = par;
        }
        if (!closed) r = (b < 16 && sh.bt[b].w > 0.5) ? qrot(sh.bq[b], v) + sh.bt[b].xyz : v;   // a loop in the parents: the game's move
        s += w * r;
        ws += w;
        if (w > best) { best = w; dom = b; }
    }
    return ws > 0.0 ? s / ws : pA;
}

layout(location = 0)      out vec2 v_uv;
layout(location = 1)      out vec3 v_color;
layout(location = 2) flat out ivec4 v_info;
layout(location = 3) flat out vec2  v_uvp;
layout(location = 4)      out vec3  v_view;
layout(location = 5) flat out int   v_rep;
layout(location = 6)      out vec2  v_repuv;
layout(location = 7)      out float v_glint;   // 12.10: блеск предметов (dc_raster.vert) - у мешей из mods нет
layout(location = 8) flat out uint  v_lmid;    // 09.11: запечённый свет комнаты (dc_raster.vert) - у мешей из mods нет
layout(location = 9)      out vec3  v_cn;      // 10.11 ночь: нормаль для света ламп комнаты на персонажах (вид кадра A)
// 15.11.2026: место в карте света из вершины (dc_raster.vert lmVertex) - у мешей из mods карты нет
layout(location = 10)      out vec2  v_lmuv;
layout(location = 11) flat out vec4  v_lmrc;
layout(location = 12) flat out uvec4 v_lmst;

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
    v_lmid = 0u;
    v_lmuv = vec2(0.0); v_lmrc = vec4(0.0); v_lmst = uvec4(0u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0u);
    v_cn = (sh.lmc.x > 0.5) ? mesh_normal() : vec3(0.0);   // кадр B: точка для фрагментной ступени - кадра A, нормаль тоже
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
        // 13.12.2026 (merge of v1.08): her own model from mods goes the author's exact way of her bones (mbw_vertex, by the
        // model's own joints); her attachment and the actors' rows - the way of mesh_moved
        if (!pairs && (v_info.w & 16) != 0 && misc.z < 0.5 && mbw_on()) {
            int dom;
            b = mbw_vertex(p, dom) * zmul;
            if (!hturn && v_cn != vec3(0.0)) v_cn = qrot(mbw_q(dom), v_cn);   // как nB у dc_raster.vert
        } else if (!pairs && own > 0) {                    // 09.12.2026: its bones - their share of the way to the next pose
            bool mv;
            const vec3 m = mesh_moved(own, abone, p, mv);
            if (mv) { b = m * zmul; arw = own <= 10; }
        }
        if (!pairs && !(actor && pc.wd.w > 0.5)) {
            if (hturn) b = sh.hc.xyz + qrot(sh.hq, b - sh.hc.xyz);
            if (actor) b += pc.wd.xyz;
            b = qrot(pc.wq, b) + pc.wt.xyz;
        }
        // 04.11.2026 (игрок, слот 0: у стены в кадрах между тактами стена пропадала целиком): с тонкой камерой (K < 20) вершины
        // кадра A лежат до плоскости 12 и в кадре B уходят за камеру; min() ломал линейность z - видеокарта резала треугольник
        // не у камеры, а глубоко в нём. Постоянное z = K режет ровно по w = K. K 128 (DC_CAM_THIN=0) - как было
        float zw = (DC_DEPTH_K < 20.0) ? DC_DEPTH_K : min(DC_DEPTH_K, b.z * 0.999);
        zw *= 1.0 + seq * 2e-7;
        gl_Position = vec4(mesh_clip(pr, pc.view, b), zw, b.z);
        // 09.12.2026: the shadow map is of the pose of frame A - a vertex moved by a row of the actor gives its point of frame A
        // through the camera, while the fragment takes the shadow (as dc_raster.vert)
        const bool arsh = arw && sh.cfg.x > 0.5 && ((v_info.w & 8388608) == 0 || sh.cfg2.x > 0.5);
        v_view = fx ? ((pairs || hturn) ? q : (arsh ? qrot(pc.wq, q) + pc.wt.xyz : b)) : vec3(0.0);   // 19.10: при довороте - точка кадра A
        return;
    }
    v_view = (fx && q.z >= 1.5) ? q : vec3(0.0);
    // 16.11.2026 (the player, the House room from mods in ST10C: the floor near the camera blinked away in every other frame):
    // the frame of the tick had the same trouble as frame B before 04.11. The game's stream comes here already cut at the near
    // plane (gpu_vk_raster.cpp), a mesh from mods comes whole: a floor triangle of a room mesh runs from far ahead to behind the
    // camera, min() makes z non-linear along it, and the video card cut it far ahead of the camera - the near floor was gone in
    // the frames of the ticks (frame B was right). With the thin camera (K < 20) a constant z = K cuts exactly at w = K, as
    // frame B does; the depth of every point past w = K is the same as before. K 128 (DC_CAM_THIN=0) - as before
    float zc = (DC_DEPTH_K < 20.0) ? DC_DEPTH_K : min(DC_DEPTH_K, q.z * 0.999);
    zc *= 1.0 + seq * 2e-7;
    gl_Position = vec4(mesh_clip(pr, pc.view, p) * zmul, zc, q.z);
}
