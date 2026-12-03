#version 460
#extension GL_GOOGLE_include_directive : require
#ifndef DC_SAFE
#extension GL_EXT_nonuniform_qualifier : require
#endif
// DC GPU raster backend — fragment stage.
// PS1 texel pipeline transplanted from the CPU fast spans (gpu_sw_renderer.c)
// and dc.rchit: CLUT decode from the VRAM snapshot, texture window, color
// modulation ((t8 * mod8) >> 7 with saturation), 4x4 ordered dither, and the
// per-texel semi-transparency split: the SAME primitive carries opaque
// (bit15=0) and blended (bit15=1) texels, so semi prims render in two passes
// selected by pc.params.x — pass 0 keeps opaque texels (blending off, depth
// write on), pass 1 keeps bit15 texels (pipeline blend state on, no depth
// write). Blend math itself lives in the pipeline blend state.

layout(binding = 0) uniform usampler2D vramTex;
// Hi-res font atlas (DC_FONT_HIRES, default x4): the game's 4bpp font page
// (768,0) rebuilt from the TTF at S times the texel density. Per texel:
//   a = coverage (body + outline), r = body share of that coverage,
//   g = grey index / 15 for the body (vertical gradient), b = 1 -> cell is
//   NOT ours: fall through to the VRAM texel path.
// Colours still come from the primitive's CLUT (body index by g, outline
// index 1), so palette-driven text colours and flashes keep working.
layout(binding = 1) uniform sampler2D fontHi;
// Previous hi-res frame (15.09.2026, gpu_vk_raster.cpp s_prevImg): the briefing terminal lays a
// half-transparent copy of the PREVIOUS frame (15 bpp quads over the display buffer) on every
// frame. From the 1x VRAM that copy carried the software raster's picture - the doctor's bust
// squeezed by the widescreen GTE - over our hi-res bust: two busts. With prevMap.z = 1 a 15 bpp
// texel inside prevRect takes its COLOUR from our previous hi-res frame; transparency and bit 15
// still come from VRAM.
layout(binding = 2) uniform sampler2D prevTex;

// 25.09.2026: MSAA «по выборкам» (dc_raster_ss.frag.spv, -DDC_SAMPLE_SHADING): гладкие входы берутся в точке каждой
// выборки, шейдер работает на выборку — сглаживаются и края прозрачных текселей (решётки, сетки).
#ifdef DC_SAMPLE_SHADING
layout(location = 0) sample  in vec2 v_uv;
layout(location = 1) sample  in vec3 v_color;
#else
layout(location = 0)      in vec2 v_uv;
layout(location = 1)      in vec3 v_color;
#endif
layout(location = 2) flat in ivec4 v_info;   // tpage, clut_x, clut_y, flags
layout(location = 3) flat in vec2  v_uvp;    // stable prim identity (UV of provoking vertex)
#ifdef DC_SAMPLE_SHADING
layout(location = 4) sample  in vec3 v_view;
#else
layout(location = 4)      in vec3  v_view;   // положение в видовом пространстве (тени)
#endif
// 25.09.2026 вечер: СВЕЧЕНИЕ ИСТОЧНИКОВ И ОТРАЖЕНИЯ (gpu_vk_raster.cpp fx_geom_pass). Этот же текст, собранный с
// DC_FX_PASS (dc_fx.frag.spv, вершины — dc_fx.vert), рисует проходы свечения (1) и отражения (2) — цвет текселя как обычно,
// а вывод — свой (см. конец разбора текселя). Основной проход берёт готовое отражение с биндинга 5 на полу «блестит».
// 24.10.2026: число мест в массиве repTex задаёт программа (gpu_vk_raster.cpp s_trepCap, константа специализации): у Intel
// в фрагментном шейдере не больше 64 сэмплеров, 512 мест ломали драйвер на первом кадре. Без константы - 512, как было.
layout(constant_id = 0) const int DC_REP_N = 512;
// 25.10.2026: ЛЁГКИЕ КОНВЕЙЕРЫ ПО ОПЦИЯМ (gpu_vk_raster.cpp RasterSpec): программа собирает конвейеры растра с опциями меню -
// что опция выключила, того в шейдере нет вовсе (меньше регистров: основной проход слабой карты быстрее). Картинка та же:
// без опции эти ветки и так не шли (их выключатели ниже остались). Без констант - всё, как было.
layout(constant_id = 1) const bool DC_F_SHADOW = true;   // GRAPHICS -> Shadows: тени ламп и луна (без опции sh.cfg.x = 0)
layout(constant_id = 2) const bool DC_F_MATER  = true;   // GRAPHICS -> Materials: отражение пола, блики, свет светящихся текстур
                                                         // (без опции rfc.w, spare.y, spare.x/w = 0), рельеф металла
// 30.10.2026 (план скорости, пункт 15): без Materials рельеф металла у вспышки (поздний вызов metalRelief в блоке вспышки)
// держит производные текстуры живыми через весь шейдер. В кадре без вспышки программа берёт конвейеры с false
// (gpu_vk_raster.cpp s_pipesNF): вызова нет, регистров меньше (RGA, gfx1035: 75 -> 62). Ветка там и так не идёт (flp.w = 0).
layout(constant_id = 4) const bool DC_F_FLASH_RELIEF = true;
// 04.12.2026 (player: "more frames on the Steam Deck"): THE MOD'S NEWER EFFECTS by the menu (gpu_vk_raster.cpp raster_fx_mask)
// - what is off there is not in the shader at all, as above: 1 the relief of every surface (gfx.relief, the normal maps of
// packs), 2 smooth outlines (gfx.texedge), 4 close-up detail (gfx.detail), 8 contact shadows (gfx.contact), 16 the rim light
// of the characters (gfx.rim), 32 the depth haze (gfx.depthfog). Their switches below stay. Without the constant - all, as was
layout(constant_id = 5) const int DC_F_X = 63;
const bool DC_X_RELIEF = (DC_F_X & 1) != 0, DC_X_EDGE = (DC_F_X & 2) != 0, DC_X_DETAIL = (DC_F_X & 4) != 0;
const bool DC_X_CONTACT = (DC_F_X & 8) != 0, DC_X_RIM = (DC_F_X & 16) != 0, DC_X_FOG = (DC_F_X & 32) != 0;
// 28.10.2026: полная маска выборок конвейера MSAA (2x - 3, 4x - 15, 8x - 255) для одного текселя на пиксель (main,
// DC_SAMPLE_LOOP). 0 - тексель на каждую выборку, как было (DC_MSAA_FAST=0).
#ifdef DC_SAMPLE_LOOP
layout(constant_id = 3) const int DC_MS_FULL = 0;
#endif
// 25.10.2026: DC_SAFE - the safe shaders (gpu_vk_raster.cpp s_rasterSafe: the driver did not build the pipelines, or it cannot
// index a texture array per pixel): no non-uniform indexing, the array has one place, textures from mods are off
#ifdef DC_SAFE
#define DC_REPI(i) 0
#else
#define DC_REPI(i) nonuniformEXT(i)
#endif
#ifdef DC_FX_PASS
layout(location = 5) in float v_rfd;             // высота над полом (проход отражения)
// 06.10.2026: меш из mods отражается и заслоняет свечение своей картинкой (dc_mesh_fx.vert; у потока dc_fx.vert даёт −1)
layout(location = 6) flat in int v_rep;
layout(location = 7) in vec2 v_repuv;
layout(binding = 8) uniform sampler2D repTex[DC_REP_N];
#else
// 05.10.2026: ТЕКСТУРЫ PNG ИЗ MODS (gpu_vk_raster.cpp TEXREP): номер картинки в массиве и место в ней; цвет — из картинки,
// прозрачность — её альфа, полупрозрачность текселя (бит 15) — как у текселя игры под ней
layout(location = 5) flat in int v_rep;
#ifdef DC_SAMPLE_SHADING
layout(location = 6) sample in vec2 v_repuv;
#else
layout(location = 6) in vec2 v_repuv;
#endif
layout(location = 7) in float v_glint;           // 12.10.2026: блеск предметов — место вдоль диагонали предмета 1..2, 0 — не предмет
layout(location = 8) in vec3 v_snrm;             // 07.12.2026: гладкая нормаль тела комнаты (dc_raster.vert), 0 — нормаль грани
layout(binding = 8) uniform sampler2D repTex[DC_REP_N];
layout(binding = 5) uniform sampler2D reflTex;   // отражение пола — цель прохода отражения (половинное разрешение)
layout(binding = 6) uniform sampler2D moonPF;    // 25.09 ночь: лунная тень, сглаженная заранее: rg — размытая (доля, доля·глубина), ba — резкая
layout(binding = 7) uniform sampler2DArray shadowPF;   // 27.09 (2): пирамида карт теней ламп — r доля заслонённого, g доля × расстояние / 4096
#endif

// 18.09.2026: карта теней — глубина сцены, снятая из точки лампы игры.
// Слой на лампу: ламп в кадре может быть несколько, их тени умножаются.
layout(binding = 3) uniform sampler2DArray shadowMap;
layout(binding = 4, std140) uniform ShadowUBO {
    mat4 vp[4];       // видовая точка нашей камеры -> отсечённое пространство лампы
    vec4 par[4];      // x — сила, y/z — A и B (глубина карты -> расстояние), w — размер источника в UV·расстояние
    vec4 lpos[4];     // xyz — лампа в видовом пространстве, w — её радиус
    vec4 cfg;         // x — число ламп, y — смещение (мировых единиц), z — 1/размер карты, w — отладка
    vec4 cfg2;        // x — тень на самом персонаже (0 — выкл), y — её множитель смещения
    vec4 flp;         // 25.09: вспышка выстрела/взрыва — точка в видовом пространстве, w = радиус (0 — нет)
    vec4 flc;         //        цвет × яркость, w = «обтекание» (сколько света заходит за край грани)
    vec4 mdir;        // 25.09 вечер: ЛУНА — направление на неё в видовом пространстве, w = её слой карты (-1 — луны нет)
    vec4 mcol;        //        цвет × сила света, w = «обтекание» (27.09 вечер: w < 0 — персонажи по граням, обтекание −1 − w)
    vec4 rfp;         // 25.09 вечер: ОТРАЖЕНИЯ — плоскость пола в видовом пространстве: xyz нормаль (к камере), w = d (n·p = d)
    vec4 rfc;         //        x (не занято с 25.09 ночи), y (не занято), z допуск по высоте над плоскостью, w > 0.5 — включено
    vec4 rfm0;        // 25.09 ночь: МАТЕРИАЛЫ пола — x/y кафель: сила, размытие; z/w металл: сила, размытие (пиксели цели)
    vec4 rfm1;        //        x/y глянец (мокрый пол): сила, размытие; z — металл окрашивает отражение своим цветом (0..1);
                      //        w — 27.09: металл светлеет только от отражённого (без постоянной доли отблеска)
    vec4 mpf;         // 25.09 ночь: ЛУНА ГЛАДКОЙ ТЕНЬЮ — x > 0.5 вкл (биндинг 6), y зазор до полного размытия, z смещение, w ширина перехода (ед.)
    vec4 spare;       // x — число источников света от светящихся текстур (25.09 поздно); y > 0.5 — блики материалов, z — ламп для них
    vec4 glp[8];      //        их точки в видовом пространстве кадра A, w = радиус
    vec4 glc[8];      //        цвет × сила, w = «обтекание»
    vec4 msp;         // 25.09 ночь: БЛИКИ МАТЕРИАЛОВ — x/y кафель: степень, сила; z/w металл: степень, сила
    vec4 msp2;        //        x/y глянец: степень, сила; z — металл в свой цвет (0..1); w — доля бликов от светящихся текстур
    vec4 spp[4];      //        лампы игры для бликов: точка в видовом пространстве кадра A, w = радиус
    vec4 spc[4];      //        их цвет × сила
    vec4 senv;        //        xyz — «вверх» комнаты (к потолку) в видовом пространстве, w > 0.5 — есть
    vec4 msp3;        //        отблеск окружения: x кафель, y металл, z глянец (доля от 120 уровней)
    vec4 vcfg;        // 27.09: объёмный свет (dc_vol_common.glsl) — здесь не читается, только ради раскладки блока
    vec4 v2r[3];
    vec4 r2v[3];
    vec4 vspare;
    vec4 vlp[8];
    vec4 vlc[8];
    vec4 lsh[4];      // 27.09: ТЕНИ ОТ ЛАМП-ТЕКСТУР — эллипс мягкости слоя карты: xy — первый столбец, zw — второй (1 0 0 1 — круг)
    // 27.09 (2): ТЕНИ БЕЗ ЗЕРНА И ДОЛЯ СВЕТА (игрок: «тени шумные и не совсем точные, от нескольких источников сложение не
    // реалистично») — пирамида карты (биндинг 7) вместо выборок с поворотом; тень лампы отнимает только её долю света
    vec4 spf;         //        x > 0.5 — новый путь, y — доля общего (запечённого) света комнаты, z — смещение (ед.), w — переход (ед.)
    vec4 spw;         //        сила света лампы каждого слоя (для доли)
    vec4 sps;         //        x — ламп «только свет» (без своей тени), y — обтекание граней, z/w — запас
    vec4 skA[4];      //        полуоси полутени слоя в плоскости карты (UV · расстояние): xy — длинная, zw — короткая
    vec4 slp[8];      //        лампы без своей тени: точка в виде кадра A + радиус
    vec4 slw[2];      //        их сила
    // 27.09 вечер: ШЕРОХОВАТЫЙ МЕТАЛЛ (см. ниже) — x шероховатость (0 — гладкий, как было), y сила рельефа из текстуры,
    // z матовость ржавчины и грязи, w зерно текселя; все 0 — как было
    vec4 mrg;
    vec4 veilV[4];    // 28.09 (6): пелена игры (dc_vol_common.glsl) — здесь не читается, только ради раскладки блока
    // 12.10.2026: БЛЕСК ПРЕДМЕТОВ — x сила (0 — выкл), y где полоса (0..1 вдоль диагонали предмета), z общий отсвет, w полуширина
    vec4 glint;
    // 02.12.2026: RELIEF (texRelief) - x strength from the brightness of the texels (gfx.relief, 0 - off), y how much of it the
    // lamps' share of the room's light shows, z strength of the glow maps of packs (_e.png), w > 0.5 - maps of packs (mods.maps)
    vec4 rlf;
    // 19.10.2026: СВЕТ СВЕТЯЩИХСЯ ТЕКСТУР, источники 9..16 (первые 8 — glp/glc; сколько здесь — spare.w): точка вида кадра A +
    // радиус и цвет × сила + обтекание, как у glp/glc. Пыль берёт только первые 8; дымка - все по своей доле (28.10, ghz).
    vec4 glp2[8];
    vec4 glc2[8];
    vec4 hq;          // 19.10.2026: её доворот в кадрах между тактами (dc_raster.vert); здесь нужен только hc.w
    vec4 hc;
    vec4 rsv536[801]; // 536..3739: её скелет, пары кусков (dc_raster.vert) - здесь не читается, только ради раскладки
    // 28.10.2026: источники 17..32 (gpu_vk_raster.cpp gl_room_out, SH_UBO_GL3; сколько всего за первыми 8 - spare.w) и доля
    // дымки всех 32 мест (dc_vol_common.glsl ghz) - здесь не читается
    vec4 glp3[16];
    vec4 glc3[16];
    vec4 ghz[8];
    // 02.12.2026: MAPS OF PACKS (gpu_vk_raster.cpp trep_mat, SH_UBO_MAT): material m (v_rep >> 13, 1..48) - its normal map's
    // and its glow map's places in repTex + 1 (0 - none): mtab[(m - 1) / 2], xy for an odd m, zw for an even one
    vec4 mtab[24];
    // 03.12.2026: (gpu_vk_raster.cpp SH_UBO_DTL) x - close-up detail (gfx.detail), y - contact shadows (gfx.contact), z - the
    // rim light of characters (gfx.rim), w - the depth haze (gfx.depthfog); 0 - off
    vec4 dtl;
    // 03.12.2026: THE DEPTH HAZE (SH_UBO_ATM): xyz - its colour (0..255, the room's own light), w - where it starts (units)
    vec4 atm;
    // 03.12.2026: CHARACTERS ON THE FLOOR (gpu_vk_raster.cpp cs_build, SH_UBO_CS): csu.xyz - the room's up in the view of
    // frame A, csu.w - how many (0..8); character i: cs[2i] = the middle of its feet on its floor + the ellipse's first radius,
    // cs[2i + 1] = the ellipse's first axis (along the floor) + its second radius
    vec4 csu;
    vec4 cs[16];
} sh;
vec4 glP(int i) { return (i < 8) ? sh.glp[min(i, 7)] : (i < 16) ? sh.glp2[clamp(i - 8, 0, 7)] : sh.glp3[clamp(i - 16, 0, 15)]; }
vec4 glC(int i) { return (i < 8) ? sh.glc[min(i, 7)] : (i < 16) ? sh.glc2[clamp(i - 8, 0, 7)] : sh.glc3[clamp(i - 16, 0, 15)]; }

layout(push_constant) uniform PC {
    vec4 view;
    vec4 params;      // pass, body fade (1 = solid), fade dither cell px, flags
    vec4 prevRect;    // previous frame's display rect in draw space: x, y, w, h
    vec4 prevMap;     // active share of the image x, y; z = 1 -> use prevTex; w unused
    vec4 wq;          // (поля вершинной ступени: перепроецирование кадра B)
    vec4 wt;
    vec4 wd;
    vec4 wp;
} pc;

layout(location = 0) out vec4 out_color;

// 09.10.2026: MSAA «ПО ВЫБОРКАМ» СО СВЕТОМ НА ПИКСЕЛЬ (dc_raster_sl.frag.spv, -DDC_SAMPLE_LOOP). Прежний вариант (dc_raster_ss,
// шейдер на каждую выборку) считал всё четыре раза на пиксель — и тени ламп (до десятков выборок пирамиды на лампу), и луну,
// и свет, хотя по выборкам меняется только тексель. Здесь шейдер идёт один раз на пиксель: тексель (цвет, прозрачность,
// полупрозрачность) — в точке каждой покрытой выборки (interpolateAtSample), прозрачные снимаются маской gl_SampleMask — края
// решёток, сеток и букв сглажены, как прежде; свет, тени, луна, вспышки, отражения и блики — один раз, по среднему цвету.
// Входы текселя — через переменные: в прочих вариантах это просто входы.
vec2 g_uv;              // UV текселя
vec3 g_col;             // цвет вершины
vec2 g_ruv;             // место в картинке PNG из mods
vec2 g_dUx, g_dUy;      // производные UV по пикселю
vec2 g_dRx, g_dRy;      // производные места в картинке PNG (цикл выборок: выборка с явными производными)
#if !defined(DC_FX_PASS) && !defined(DC_LEAN)
bool g_repHit = false;  // 30.11.2026: the colour came from a picture from mods (metalRelief: the relief by the picture)
#endif
#ifdef DC_SAMPLE_LOOP
#define TEX_D(smp, uv, dx, dy) textureGrad(smp, uv, dx, dy)
#define TEX_0(smp, uv) textureLod(smp, uv, 0.0)
#else
#define TEX_D(smp, uv, dx, dy) texture(smp, uv)
#define TEX_0(smp, uv) texture(smp, uv)
#endif

// flags bits (must match gpu_sw_renderer.c dcvk_mirror_textri)
const int F_TEXTURED = 1;
const int F_SEMI     = 2;
const int F_RAW      = 4;
const int F_TWIN     = 8;    // F_BLIT: VRAM refresh quad (upload/copy mirror)
const int F_ACTOR    = 16;   // primitive from the character assembler (Path B)
const int F_HIFONT   = 64;   // textured with the game's font page: sample fontHi first
const int F_HIFONT2  = 128;  // ...from the title-strip page (704,0): lower half of fontHi
const int F_DITHER   = 256;  // room poly with a dither mask over a drawn mesh: fine checker only (pt_renderer.c rl_emit_poly)
const int F_DLATT    = 512;  // ...checker-only texture: procedural chain-link (period MESH_P); bits 10..21 = cell colour 4:4:4
const int F_DPH      = 4194304;  // bit 22: checker phase (which parity of u+v is punched)
const int F_SUBST    = 1024;     // red grille -> sample the page's chain-link window inside the checker zone
const int F_CHAR     = 8388608;  // bit 23, 18.09: полигон персонажа (Регина, NPC, звери) — окклюдер тени
const int F_GLASS    = 2097152;  // bit 21, 01.10 вечер: стекло (gpu_sw_renderer.c dc_glass_prim; проход params.x = 2, конвейер 11)

// 29.09 поздно (игрок: «назначь сам материалы текстурам: металл, бумага, бетон (матовая), кафель, жидкость (кровь),
// экран»): материал текстуры — биты 21..22 и 20 страницы (gpu.c dc_tex_class): 0 нет, 1 кафель, 2 металл, 3 глянец,
// 4 бумага, 5 бетон (матовая), 6 жидкость (кровь), 7 экран. У рабицы (F_SUBST) биты 16..23 — окно рабицы, у нетекстурных
// материала нет. DC_MAT_EXT=0 (gpu.c) — номера 4..7 сюда не доходят, всё как было.
int texMat(int flags, int info) {
    if ((flags & F_TEXTURED) == 0 || (flags & F_SUBST) != 0) return 0;
    return ((info >> 21) & 3) | (((info >> 20) & 1) << 2);
}
// блик и отблеск: бумага и бетон — матовые (0), жидкость — как глянец (3), экран — стекло, слабый узкий блик как кафель (1)
int texMatShade(int m) { return (m == 6) ? 3 : (m == 7) ? 1 : (m >= 4) ? 0 : m; }

// 4x4 Bayer threshold matrix, 0..15
const int bayer4[16] = int[16]( 0,  8,  2, 10,
                               12,  4, 14,  6,
                                3, 11,  1,  9,
                               15,  7, 13,  5);

uint vramFetch(int x, int y) {
    return texelFetch(vramTex, ivec2(x & 1023, y & 511), 0).r;
}

// 31.10.2026: КАРТА РЕШЁТКИ (pt_renderer.c dc_dithc_stage) - строки 512..1023 текстуры VRAM, 8 мест по 256x256. Слово:
// 0 вне зоны и прозрачный, 1 в зоне, 2 вне построенного окна (считать по соседям, как было), 0x8000 | цвет - вне зоны.
uint dithcFetch(int s, int u, int v) {
    return texelFetch(vramTex, ivec2((s & 3) * 256 + (u & 255), 512 + (s >> 2) * 256 + (v & 255)), 0).r;
}

uint sampleTexel(int u, int v, int tpage, int cx, int cy) {
    int tpx = (tpage & 15) * 64;
    int tpy = ((tpage >> 4) & 1) * 256;
    int mode = (tpage >> 7) & 3;
    if (mode == 0) {
        uint w = vramFetch(tpx + (u >> 2), tpy + v);
        uint nib = (w >> ((u & 3) * 4)) & 0xFu;
        return vramFetch(cx + int(nib), cy);
    } else if (mode == 1) {
        uint w = vramFetch(tpx + (u >> 1), tpy + v);
        uint b = (w >> ((u & 1) * 8)) & 0xFFu;
        return vramFetch(cx + int(b), cy);
    }
    return vramFetch(tpx + u, tpy + v);
}

uint sampleWin(int u, int v, int iy, int iz, int tpage) {
    u &= 255; v &= 255;
    int twmx = (iy >> 10) & 31, twox = (iy >> 15) & 31;
    int twmy = (iz >> 10) & 31, twoy = (iz >> 15) & 31;
    if ((twmx | twmy) != 0) {
        u = (u & ~(twmx * 8)) | ((twox & twmx) * 8);
        v = (v & ~(twmy * 8)) | ((twoy & twmy) * 8);
    }
    return sampleTexel(u, v, tpage, iy & 0x3FF, iz & 0x3FF);
}

// 31.10.2026: HD-ТЕКСТУРА ИЗ mods И АНИМАЦИЯ ЛИЦ. Строки 1024..1535 текстуры VRAM - маска лиц (gpu.c dc_facehd_stage):
// бит на полубайт слова VRAM, который анимация лица (глаза, рот) сейчас изменила. Такой тексель берётся родным из VRAM.
bool faceLive(int u, int v, int iy, int iz, int tpage) {
    u &= 255; v &= 255;
    int twmx = (iy >> 10) & 31, twox = (iy >> 15) & 31;
    int twmy = (iz >> 10) & 31, twoy = (iz >> 15) & 31;
    if ((twmx | twmy) != 0) {
        u = (u & ~(twmx * 8)) | ((twox & twmx) * 8);
        v = (v & ~(twmy * 8)) | ((twoy & twmy) * 8);
    }
    int mode = (tpage >> 7) & 3;
    int wx = (tpage & 15) * 64 + (mode == 0 ? (u >> 2) : mode == 1 ? (u >> 1) : u);
    uint m = texelFetch(vramTex, ivec2(wx & 1023, 1024 + ((((tpage >> 4) & 1) * 256 + v) & 511)), 0).r;
    if (mode == 0) return ((m >> uint(u & 3)) & 1u) != 0u;
    if (mode == 1) return ((m >> uint((u & 1) * 2)) & 3u) != 0u;
    return m != 0u;
}

vec3 t5to8(uint t) {
    return vec3(float(t & 31u), float((t >> 5) & 31u), float((t >> 10) & 31u)) * 8.0;
}

// 30.11.2026: DITHER of one step of the 8-bit frame target - triangular, two independent values in -1..1. Light, lamp
// shadows, the moon and the shading of the corners come in smooth gradients the 8 bits cut into bands, most of all in the
// dark. A still pattern (by the pixel): no shimmer. params.w bit 512 (DC_DITHER=0 - none)
float dither8(const vec2 p) {
    const float a = fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));   // interleaved gradient noise
    const float b = fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
    return a + b - 1.0;
}
// 03.12.2026: CLOSE-UP DETAIL - value noise in the texture's own coordinates (a smooth hash of the cell's corners)
float dtlHash(const vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float dtlNoise(const vec2 p) {
    const vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(dtlHash(i), dtlHash(i + vec2(1.0, 0.0)), f.x), mix(dtlHash(i + vec2(0.0, 1.0)), dtlHash(i + vec2(1.0, 1.0)), f.x), f.y);
}
// 30.11.2026: SOFT HIGHLIGHTS - light added on top of the lit texel (moon, flashes, light of the glowing textures) stopped at
// 255 in each channel: a flash pressed a surface into one flat colour. Now up to 60 % of the room left above the texel it adds
// as before; beyond that it rolls into the rest of the room smoothly, never reaching its end. params.w bit 1024
// (DC_LIGHT_SOFT=0 - as before)
vec3 lightAdd(const vec3 base, const vec3 add) {
    if ((int(pc.params.w + 0.5) & 1024) == 0) return min(base + add, vec3(255.0));
    const vec3 room = max(vec3(255.0) - base, vec3(0.0));
    const vec3 lin = 0.6 * room, rest = max(room - lin, vec3(1e-3));
    return min(base + min(add, lin) + rest * (vec3(1.0) - exp(-max(add - lin, vec3(0.0)) / rest)), vec3(255.0));
}
// 30.11.2026: ONE BILINEAR TAP of the game's texture at uv (texel units) - after the palette, transparent texels out of the
// weights (DuckStation "Bilinear"). The four texels stay inside lim (umin, umax, vmin, vmax: the polygon's UV rectangle), the
// blend is squeezed by wd (1 - plain bilinear). Adds colour x weight and the weight; keeps the heaviest texel (its semi bit).
void texTap(const vec2 uv, const ivec4 lim, const float wd, const int iy, const int iz, const int tp,
            inout vec3 acc, inout float ws, inout uint dom, inout float wdom) {
    const vec2 f = uv - 0.5;
    const ivec2 i0 = ivec2(floor(f));
    vec2 d = fract(f);
    if (wd < 1.0) d = clamp((d - 0.5) / wd + 0.5, 0.0, 1.0);
    const int u0 = clamp(i0.x, lim.x, lim.y), u1 = clamp(i0.x + 1, lim.x, lim.y);
    const int v0 = clamp(i0.y, lim.z, lim.w), v1 = clamp(i0.y + 1, lim.z, lim.w);
    const uint t00 = sampleWin(u0, v0, iy, iz, tp), t10 = sampleWin(u1, v0, iy, iz, tp);
    const uint t01 = sampleWin(u0, v1, iy, iz, tp), t11 = sampleWin(u1, v1, iy, iz, tp);
    const float w00 = (1.0 - d.x) * (1.0 - d.y) * (t00 != 0u ? 1.0 : 0.0);
    const float w10 = d.x * (1.0 - d.y)         * (t10 != 0u ? 1.0 : 0.0);
    const float w01 = (1.0 - d.x) * d.y         * (t01 != 0u ? 1.0 : 0.0);
    const float w11 = d.x * d.y                 * (t11 != 0u ? 1.0 : 0.0);
    acc += t5to8(t00) * w00 + t5to8(t10) * w10 + t5to8(t01) * w01 + t5to8(t11) * w11;
    ws += w00 + w10 + w01 + w11;
    if (w00 > wdom) { dom = t00; wdom = w00; }
    if (w10 > wdom) { dom = t10; wdom = w10; }
    if (w01 > wdom) { dom = t01; wdom = w01; }
    if (w11 > wdom) { dom = t11; wdom = w11; }
}
#ifndef DC_FX_PASS
// 03.12.2026: THE RELIEF'S SLOPE FROM THE CROSS OF TEXELS AROUND THE CELL (player: "the sharpness rises when you come up to a
// texture" - it was the relief). texRelief took the neighbours of the texel itself: one tilt a texel, a flat facet with sharp
// borders - close up the smooth texture came back in steps, as the relief faded in. Now the bilinear brightness one texel to
// each side of the place: the slope goes smoothly over the texels - the 4 x 4 around the cell without its corners; h0: the
// brightness of the place (transparent texels take it). x: right - left, y: down - up.
// 04.12.2026: no window - each texel adds its part to the slope as it comes (slopeW: its weight, nearSlope: the sums)
// the weight of the window's texel (i, j) (the cell: (1, 1)..(2, 2)) in the slope at the place d of the cell
vec2 slopeW(const int i, const int j, const vec2 d) {
    const vec2 e = 1.0 - d;
    const float fx = (i == 0) ? -e.x : (i == 1) ? -d.x : (i == 2) ? e.x : d.x;
    const float fy = (j == 0) ? -e.y : (j == 1) ? -d.y : (j == 2) ? e.y : d.y;
    const float ax = (i == 1) ? e.x : (i == 2) ? d.x : 0.0, ay = (j == 1) ? e.y : (j == 2) ? d.y : 0.0;
    return vec2(ay * fx, ax * fy);
}
// gO: the opaque texels' part; gT: the weights of the transparent ones - they take h0 once it is known (slope = gO + h0 * gT)
void nearSlope(const uint t, const vec2 w, inout vec2 gO, inout vec2 gT) {
    if (t != 0u) gO += w * dot(t5to8(t), vec3(0.299, 0.587, 0.114) / 255.0); else gT += w;
}
vec2 g_rlG = vec2(0.0);    // the slope texNear found for this pixel (g_rlHave), texRelief takes it without new texels
bool g_rlHave = false;
#endif
#if !defined(DC_FX_PASS) && !defined(DC_LEAN)
#include "dc_edge_common.glsl"
// 03.12.2026: THE NEAR TAP (in place of texTap where a texel covers a pixel or more): the cell's four texels, then - only when
// needed - the cross around them (the relief's slope; the outlines) and the corners of the 4 x 4 (the outlines' diagonals, only
// where the cell's four differ: a line goes through it). The colour: the outlines' blend (params.w bit 22, gfx.texedge;
// dc_edge_common.glsl edgeWeights) or the old one; all texels kept inside lim like texTap's four. Texels taken: 4 on a flat
// place without the relief, 12 with it, 16 on the outlines of the picture (before: 4 + the relief's 4, the outlines always 16)
// 04.12.2026: a pixel of a screen's window (w0: the 4 x 4's corner), kept inside the blit's rectangle r
uint scrTx(const ivec2 w0, const int i, const int j, const ivec4 r) {
    return vramFetch(clamp(w0.x + i, r.x, r.y), clamp(w0.y + j, r.z, r.w));
}
// 04.12.2026: the cell's four, then the twelve around them a corner of the window at a time (dc_edge_common.glsl edgeGroup) -
// each group's three texels give their parts of the diagonals' differences and of the relief's slope and are gone
uint nearTx(const ivec2 i0, const int i, const int j, const ivec4 lim, const int iy, const int iz, const int tp) {
    return sampleWin(clamp(i0.x + i, lim.x, lim.y), clamp(i0.y + j, lim.z, lim.w), iy, iz, tp);
}
void texNear(const vec2 uv, const ivec4 lim, const float wd, const float lmax, const float eAmt, const bool rlWant,
             const int iy, const int iz, const int tp, inout vec3 acc, inout float ws, inout uint dom, inout float wdom) {
    const vec2 f = uv - 0.5;
    const ivec2 i0 = ivec2(floor(f)) - 1;                       // the 4 x 4's corner
    const vec2 d = fract(f);
    const uint t5 = nearTx(i0, 1, 1, lim, iy, iz, tp), t6 = nearTx(i0, 2, 1, lim, iy, iz, tp);
    const uint t9 = nearTx(i0, 1, 2, lim, iy, iz, tp), t10 = nearTx(i0, 2, 2, lim, iy, iz, tp);
    const bool edge = eAmt > 0.0 && edgeSpread(t5, t6, t9, t10, true) > 96.0;   // a flat or merely noisy cell: no change
    float eb = 0.0, es = 0.0;                                   // the diagonals' differences
    if (edge) { eb = 2.0 * edgeD(t5, t10, true); es = 2.0 * edgeD(t6, t9, true); }
    vec2 gO = vec2(0.0), gT = vec2(0.0);                        // the relief's slope (nearSlope)
    if (edge || rlWant) {
        {   // top-left: 1 above the cell, 4 to its left, the corner 0
            const uint a = nearTx(i0, 1, 0, lim, iy, iz, tp), b = nearTx(i0, 0, 1, lim, iy, iz, tp);
            if (edge) edgeGroup(nearTx(i0, 0, 0, lim, iy, iz, tp), a, b, t5, t6, t9, true, true, eb, es);
            nearSlope(a, slopeW(1, 0, d), gO, gT); nearSlope(b, slopeW(0, 1, d), gO, gT);
        }
        {   // top-right: 2 above, 7 to the right, the corner 3
            const uint a = nearTx(i0, 2, 0, lim, iy, iz, tp), b = nearTx(i0, 3, 1, lim, iy, iz, tp);
            if (edge) edgeGroup(nearTx(i0, 3, 0, lim, iy, iz, tp), a, b, t6, t5, t10, false, true, eb, es);
            nearSlope(a, slopeW(2, 0, d), gO, gT); nearSlope(b, slopeW(3, 1, d), gO, gT);
        }
        {   // bottom-left: 13 below, 8 to the left, the corner 12
            const uint a = nearTx(i0, 1, 3, lim, iy, iz, tp), b = nearTx(i0, 0, 2, lim, iy, iz, tp);
            if (edge) edgeGroup(nearTx(i0, 0, 3, lim, iy, iz, tp), a, b, t9, t10, t5, false, true, eb, es);
            nearSlope(a, slopeW(1, 3, d), gO, gT); nearSlope(b, slopeW(0, 2, d), gO, gT);
        }
        {   // bottom-right: 14 below, 11 to the right, the corner 15
            const uint a = nearTx(i0, 2, 3, lim, iy, iz, tp), b = nearTx(i0, 3, 2, lim, iy, iz, tp);
            if (edge) edgeGroup(nearTx(i0, 3, 3, lim, iy, iz, tp), a, b, t10, t9, t6, true, true, eb, es);
            nearSlope(a, slopeW(2, 3, d), gO, gT); nearSlope(b, slopeW(3, 2, d), gO, gT);
        }
    }
    const vec4 w = edgeWeights(eb, es, t5, t6, t9, t10, true, d, wd, lmax, edge ? eAmt : 0.0) *
                   vec4(t5 != 0u ? 1.0 : 0.0, t6 != 0u ? 1.0 : 0.0, t9 != 0u ? 1.0 : 0.0, t10 != 0u ? 1.0 : 0.0);
    const vec3 c5 = t5to8(t5);
    const vec3 c = c5 * w.x + t5to8(t6) * w.y + t5to8(t9) * w.z + t5to8(t10) * w.w;
    const float sw = w.x + w.y + w.z + w.w;
    acc += c;
    ws += sw;
    if (w.x > wdom) { dom = t5; wdom = w.x; }
    if (w.y > wdom) { dom = t6; wdom = w.y; }
    if (w.z > wdom) { dom = t9; wdom = w.z; }
    if (w.w > wdom) { dom = t10; wdom = w.w; }
    if (rlWant) {
        nearSlope(t5, slopeW(1, 1, d), gO, gT); nearSlope(t6, slopeW(2, 1, d), gO, gT);
        nearSlope(t9, slopeW(1, 2, d), gO, gT); nearSlope(t10, slopeW(2, 2, d), gO, gT);
        g_rlG = gO + gT * dot(sw > 1e-4 ? c / sw : c5, vec3(0.299, 0.587, 0.114) / 255.0);
        g_rlHave = true;
    }
}
#endif

// FINE MESH ONLY (14.09.2026 evening): is texel (u,v) inside the dither
// checker zone? An opaque texel with >= 2 transparent 4-neighbours (the
// checker's own texels and the drawn bars sitting in it), or a transparent
// texel with >= 2 opaque texels within radius 2 (checker holes and the small
// drawn holes of the mesh). A solid frame / panel and a big real hole are not.
bool dzone(int u, int v, uint texel, int iy, int iz, int tp) {
    if (texel != 0u) {
        int tr = 0;
        if (sampleWin(u - 1, v, iy, iz, tp) == 0u) tr++;
        if (sampleWin(u + 1, v, iy, iz, tp) == 0u) tr++;
        if (sampleWin(u, v - 1, iy, iz, tp) == 0u) tr++;
        if (sampleWin(u, v + 1, iy, iz, tp) == 0u) tr++;
        return tr >= 2;
    }
    int op = 0;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            if ((dx != 0 || dy != 0) && sampleWin(u + dx, v + dy, iy, iz, tp) != 0u) op++;
    return op >= 2;
}

const int dither4[16] = int[16](-4, 0, -3, 1, 2, -2, 3, -1,
                                -3, 1, -4, 0, 3, -1, 2, -2);

// 25.09.2026 — МАСКА ЗАТЕНЕНИЯ УГЛОВ (SSAO) В АЛЬФЕ. params.w бит 128: в этом кадре работает SSAO; бит 256: draw
// непрозрачный с записью глубины (конвейер 0). Такой пишет альфу 1 — «эту точку закрасила 3D-геометрия», плоские
// непрозрачные (интерфейс, текст, экраны) — 0; полупрозрачные альфу не меняют (смешение альфы ZERO/ONE). Без бита 128
// альфа 1, как было. Проход умножения (dc_ssao_comp.frag) возвращает альфу в 1.
// 01.10.2026: доля затенения у ячейки «третьей энергии» (1 — обычная точка). Альфа 0.5..1 = «затенять с долей»:
// dc_ssao_z.frag кладёт долю в g, dc_ssao_comp.frag гасит затенение этой долей.
float g_aoCell = 1.0;
float aoMaskOut() {
    int pw = int(pc.params.w + 0.5);
    if ((pw & 128) == 0) return 1.0;
    if ((pw & 256) == 0) return 0.0;
    return (g_aoCell >= 0.999) ? 1.0 : 0.5 + 0.5 * g_aoCell;
}

// TEXEL COORDINATE SNAP (15.09.2026 late night, player, slot 0: "the lamp - double polygons z-fighting"). Not
// twins: the lamp's bottom is mapped onto ONE texture row (v = 222 at every vertex), exactly on a
// texel boundary. Perspective-correct interpolation lands on 221.99998 in some pixels and 222.00001
// in the next, int() picks row 221 (dark) or 222 (light) - grey-white noise. The console
// interpolates in fixed point: exactly 222. Round to 1/256 texel before truncating - far below a
// texel, far above the float error. pc.params.w bit 64, DC_UV_SNAP=0 - as before.
const int P_UVSNAP = 64;
vec2 texelUV() {
    if ((int(pc.params.w + 0.5) & P_UVSNAP) == 0) return g_uv;
    return floor(g_uv * 256.0 + 0.5) / 256.0;
}

// ===== МЯГКАЯ ТЕНЬ ОТ ЛАМП ИГРЫ (18.09.2026, вечер) ====================
// Карта глубины снята ИЗ ТОЧКИ ЛАМПЫ и держит только подвижное. Фрагмент
// переводится в пространство лампы и сравнивается с картой. Край не просто
// сглажен: сначала ищется, НАСКОЛЬКО ДАЛЕКО от приёмника стоит заслонивший,
// и ширина полутени берётся от этого расстояния — у ног тень резкая, к
// своему концу расходится и тает. Так ведёт себя тень от лампы, а не от
// математической точки.
const vec2 SH_DISK[12] = vec2[12](
    vec2( 0.000,  1.000), vec2( 0.866,  0.500), vec2( 0.866, -0.500),
    vec2( 0.000, -1.000), vec2(-0.866, -0.500), vec2(-0.866,  0.500),
    vec2( 0.000,  0.520), vec2( 0.450,  0.260), vec2( 0.450, -0.260),
    vec2( 0.000, -0.520), vec2(-0.450, -0.260), vec2(-0.450,  0.260));

vec2 shRot(vec2 v, vec2 r) { return vec2(v.x * r.x - v.y * r.y, v.x * r.y + v.y * r.x); }
// 27.09: форма мягкости слоя (лампа-текстура — вытянутая полоса, панель): выборки диска растянуты эллипсом её осей в карте
vec2 shShape(int idx, vec2 v) {
    vec4 e = sh.lsh[idx];
    if (abs(e.x) + abs(e.y) + abs(e.z) + abs(e.w) < 1e-4) return v;     // старый блок без формы — круг
    return vec2(e.x * v.x + e.z * v.y, e.y * v.x + e.w * v.y);
}

// поворот вектора кватернионом и обратный к нему (кадр B, см. dc_raster.vert)
vec3 qrotf(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec3 shadowViewPoint() {
    if (pc.wt.w <= 0.5) return v_view;                       // обычный кадр
    if ((v_info.w & F_ACTOR) != 0 && pc.wd.w > 0.5) return v_view;   // 20.09: в прицеливании её вершины кадр B не трогает
    if ((v_info.w & F_ACTOR) != 0 && sh.hc.w > 0.5) return v_view;   // 19.10: при её довороте вершинная ступень отдала точку кадра A
    vec3 p = qrotf(vec4(-pc.wq.xyz, pc.wq.w), v_view - pc.wt.xyz);
    if ((v_info.w & F_ACTOR) != 0) p -= pc.wd.xyz;           // её вершины ехали с пивотом
    return p;
}

// 0 — фрагмент вне поля зрения лампы, 1 — в нём, 2 — грань от лампы отвёрнута
int shadowProbe(int idx, vec3 P, vec3 N) {
    vec4 lp = sh.vp[idx] * vec4(P, 1.0);
    if (lp.w <= 0.0) return 0;
    vec3 nd = lp.xyz / lp.w;
    vec2 uv = nd.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || nd.z <= 0.0 || nd.z >= 1.0) return 0;
    vec3 toL = sh.lpos[idx].xyz - P;
    float Ld = length(toL);
    return (Ld > 1e-3 && dot(N, toL / Ld) > 0.03) ? 1 : 2;
}

float shadowLit(int idx, vec3 P, vec3 N, vec2 rot, float biasK) {
    vec4 lp = sh.vp[idx] * vec4(P, 1.0);
    if (lp.w <= 0.0) return 1.0;
    vec3 nd = lp.xyz / lp.w;
    vec2 uv = nd.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || nd.z <= 0.0 || nd.z >= 1.0)
        return 1.0;
    vec3 toL = sh.lpos[idx].xyz - P;
    float Ld = length(toL);
    float ndl = (Ld > 1e-3) ? dot(N, toL / Ld) : 0.0;
    if (ndl <= 0.03) return 1.0;            // грань отвёрнута от лампы — её света там и так нет
    float A = sh.par[idx].y, B = sh.par[idx].z;
    float zr = B / max(A - nd.z, 1e-6);     // расстояние лампа -> фрагмент, в единицах комнаты
    float bias = sh.cfg.y * biasK * (1.0 + 3.0 * (1.0 - ndl));   // смещение тоже в единицах комнаты
    float kp = sh.par[idx].w;               // размер источника, пересчитанный в UV·расстояние
    float texel = sh.cfg.z;
    float srad = clamp(kp / zr, texel, 0.06);
    // 1) кто заслонил и насколько он дальше от лампы, чем приёмник
    float zb = 0.0, nb = 0.0;
    for (int i = 0; i < 12; i += 2) {
        float d = texture(shadowMap, vec3(uv + shShape(idx, shRot(SH_DISK[i], rot)) * srad, float(idx))).r;
        if (d >= 1.0) continue;
        float z = B / max(A - d, 1e-6);
        if (z < zr - bias) { zb += z; nb += 1.0; }
    }
    if (nb < 0.5) return 1.0;               // никто не заслоняет
    zb /= nb;
    // 2) ширина полутени растёт с зазором «заслонивший -> приёмник»
    float pen = clamp(kp * (zr - zb) / (zb * zr), texel, srad);
    float lit = 0.0;
    for (int i = 0; i < 12; i++) {
        float d = texture(shadowMap, vec3(uv + shShape(idx, shRot(SH_DISK[i], rot)) * pen, float(idx))).r;
        float z = B / max(A - d, 1e-6);
        lit += (d < 1.0 && z < zr - bias) ? 0.0 : 1.0;
    }
    lit /= 12.0;
    // 3) тень тает с удалением от того, кто её отбросил, и по краю поля лампы.
    //    rr — расстояние, на котором свет лампы сходит на нет (радиус из
    //    таблицы игры, умноженный на DC_SHADOW_FADE): там же гаснет и тень.
    float rr = max(sh.lpos[idx].w, 1.0);                  /* докуда тень вообще видна */
    float rgap = max(rr * sh.cfg2.w, 1.0);                /* на чём она распыляется к концу */
    lit = mix(1.0, lit, clamp(1.0 - (zr - zb) / rgap, 0.0, 1.0));
    lit = mix(1.0, lit, clamp((rr - Ld) / (rr * 0.45), 0.0, 1.0));
    vec2 e = min(uv, 1.0 - uv);
    lit = mix(1.0, lit, smoothstep(0.0, 0.03, min(e.x, e.y)));
    return lit;
}

// ===== ЛУНА ГЛАДКОЙ ТЕНЬЮ (25.09 ночь, игрок: «тень от этого источника света очень шумная») =====
// Тень луны широкая и мягкая, и 12 выборок с поворотом на пиксель давали в её полутени зерно, а поиск заслонившего
// (6 выборок по большому кругу) — дыры прямо в тени. Здесь слой луны заранее ужат и размыт (gpu_vk_raster.cpp, проходы
// после карты теней): в каждой точке — доля заслонённого и средняя глубина заслонивших, резко (ba) и размыто (rg).
// Выборка — две билинейные, шума нет вовсе. Поверхность дальше заслонивших (глубже по лучу луны) в тени; у ног — резкая
// доля, к концу тени (зазор растёт) — размытая. mpf.x = 0 (DC_MOON_PF=0) — прежний путь shadowLit.
#ifdef DC_FX_PASS
float moonLitPF(int idx, vec3 P, vec3 N) { return 1.0; }
#else
float moonLitPF(int idx, vec3 P, vec3 N) {
    vec4 lp = sh.vp[idx] * vec4(P, 1.0);
    if (lp.w <= 0.0) return 1.0;
    vec3 nd = lp.xyz / lp.w;
    vec2 uv = nd.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || nd.z <= 0.0 || nd.z >= 1.0)
        return 1.0;
    float ndl = dot(N, sh.mdir.xyz);
    if (ndl <= 0.03) return 1.0;            // грань отвёрнута от луны — её света там и так нет
    vec4 m = texture(moonPF, uv);
    if (m.r < 0.002 && m.b < 0.002) return 1.0;
    float A = sh.par[idx].y, B = sh.par[idx].z;
    float zr = B / max(A - nd.z, 1e-6);
    float z1 = B / max(A - m.g / max(m.r, 1e-4), 1e-6);    // средняя глубина заслонивших: размыто
    float z0 = B / max(A - m.a / max(m.b, 1e-4), 1e-6);    //                                 резко
    float bias = sh.mpf.z * (1.0 + 3.0 * (1.0 - ndl));
    float in1 = smoothstep(bias, bias + sh.mpf.w, zr - z1);
    float in0 = smoothstep(bias, bias + sh.mpf.w, zr - z0);
    float t = smoothstep(0.0, sh.mpf.y, zr - z1);           // у ног резко, к концу тени — размыто
    float occ = mix(m.b * in0, m.r * in1, t);
    vec2 e = min(uv, 1.0 - uv);
    occ *= smoothstep(0.0, 0.03, min(e.x, e.y));
    return 1.0 - clamp(occ, 0.0, 1.0);
}
#endif

// ===== ТЕНИ БЕЗ ЗЕРНА (27.09 (2), игрок: «тени выглядят очень шумными и не совсем точными. От нескольких источников сложение
// не реалистично работает») =====
// Шум давали 12 выборок с поворотом на пиксель по кругу, растянутому до размера лампы-текстуры (у полосы 1006 ед. — полосы и
// зерно), и поиск заслонившего по 6 точкам. Теперь слой лампы заранее ужат в пирамиду (gpu_vk_raster.cpp spf_run: доля
// заслонённого и доля × расстояние до заслонившего, уровни 1024 -> 4), и это тот же PCSS, только каждая «выборка» — гладкое
// среднее по окну нужного размера: (1) заслонившие вокруг — окно размером с лампу, видимую из точки; (2) полутень — от зазора
// «заслонивший -> точка», зазор уточняется по окну самой полутени (у ног резко); (3) доля заслонённого — кубическим B-сплайном
// по двум соседним уровням. Вытянутая лампа (полоса) — до 5 таких выборок вдоль её длинной оси. Ни зерна, ни полос.
#ifdef DC_FX_PASS
float shadowOccPF(int idx, vec3 P, float biasK) { return 0.0; }
#else
vec2 pfCubic(vec2 uv, float layer, int lv) {
    vec2 ts = vec2(textureSize(shadowPF, lv).xy);
    vec2 p = uv * ts - 0.5;
    vec2 i = floor(p), f = p - i;
    vec2 f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) * (1.0 / 6.0);
    vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) * (1.0 / 6.0);
    vec2 w2 = (1.0 + 3.0 * f + 3.0 * f2 - 3.0 * f3) * (1.0 / 6.0);
    vec2 w3 = f3 * (1.0 / 6.0);
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 h0 = (i - 0.5 + w1 / g0) / ts;       // пара текселей i-1, i одной билинейной выборкой
    vec2 h1 = (i + 1.5 + w3 / g1) / ts;       // пара i+1, i+2
    float l = float(lv);
    vec2 a = textureLod(shadowPF, vec3(h0.x, h0.y, layer), l).rg;
    vec2 b = textureLod(shadowPF, vec3(h1.x, h0.y, layer), l).rg;
    vec2 c = textureLod(shadowPF, vec3(h0.x, h1.y, layer), l).rg;
    vec2 d = textureLod(shadowPF, vec3(h1.x, h1.y, layer), l).rg;
    return g0.y * (g0.x * a + g1.x * b) + g1.y * (g0.x * c + g1.x * d);
}
// гладкое окно уровня lod (дробный — смесь двух соседних уровней)
vec2 pfSmooth(vec2 uv, float layer, float lod, int nlv) {
    lod = clamp(lod, 0.0, float(nlv - 1));
    int l0 = int(lod);
    float t = lod - float(l0);
    vec2 v = pfCubic(uv, layer, l0);
    if (t > 0.01 && l0 + 1 < nlv) v = mix(v, pfCubic(uv, layer, l0 + 1), t);
    return v;
}
// окно радиуса r (тексели уровня 0) -> уровень пирамиды: уровень L размывает примерно на σ = 0.85·2^L текселей
float pfLod(float r) { return log2(max(r, 1e-4) * (1.0 / 1.7)); }

// доля заслонённого света лампы слоя idx в точке P: 0 — ничто не заслоняет, 1 — лампу не видно вовсе
float shadowOccPF(int idx, vec3 P, float biasK) {
    vec4 lp = sh.vp[idx] * vec4(P, 1.0);
    if (lp.w <= 0.0) return 0.0;
    vec3 nd = lp.xyz / lp.w;
    vec2 uv = nd.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.x >= 1.0 || uv.y <= 0.0 || uv.y >= 1.0 || nd.z <= 0.0 || nd.z >= 1.0) return 0.0;
    const float A = sh.par[idx].y, B = sh.par[idx].z;
    const float zr = B / max(A - nd.z, 1e-6);                  // лампа -> точка, единицы комнаты
    const int nlv = textureQueryLevels(shadowPF);
    const float R0 = float(textureSize(shadowPF, 0).x);
    const float lay = float(idx);
    const vec4 k = sh.skA[idx];                                // полуоси лампы в плоскости карты, UV · расстояние
    const float la = length(k.xy), lb = length(k.zw);
    const float lmax = float(nlv - 1);
    // 1) заслонившие вокруг: окно — лампа, видимая из точки (как поиск PCSS), одна выборка пирамиды
    vec2 m = textureLod(shadowPF, vec3(uv, lay), clamp(pfLod(max(la, lb) / zr * R0), 0.0, lmax)).rg;
    if (m.r < 0.002) return 0.0;
    float zb = m.g / m.r * 4096.0;
    // 2) полутень от зазора «заслонивший -> точка»; зазор уточняется по окну самой полутени — у ног заслоняют ступни, а не
    //    всё тело, и тень там резкая
    float g = max(zr - zb, 0.0) / max(zb * zr, 1.0);
    for (int it = 0; it < 2; it++) {
        vec2 m2 = textureLod(shadowPF, vec3(uv, lay), clamp(pfLod(lb * g * R0), 0.0, lmax)).rg;
        if (m2.r < 0.002) break;
        zb = m2.g / m2.r * 4096.0;
        g = max(zr - zb, 0.0) / max(zb * zr, 1.0);
    }
    const float bias = sh.spf.z * biasK, tw = max(sh.spf.w, 1.0);
    // 3) доля заслонённого по окну полутени; у вытянутой лампы — выборки вдоль её длинной оси
    const float rMaj = la * g * R0, rMin = lb * g * R0;       // полуоси полутени, тексели уровня 0
    int n = 1; float span = 0.0;
    if (rMaj > rMin * 1.5) { n = (rMaj > rMin * 3.5) ? 5 : 3; span = rMaj - rMin; }
    const float stp = (n > 1) ? 2.0 * span / float(n - 1) : 0.0;
    const float lod = pfLod(max(rMin, stp * 0.6));
    const vec2 dirA = (la > 1e-9) ? k.xy / la : vec2(1.0, 0.0);
    float occ = 0.0;
    for (int t = 0; t < 5; t++) {
        if (t >= n) break;
        const vec2 q = uv + dirA * ((-span + stp * float(t)) / R0);
        const vec2 v = pfSmooth(q, lay, lod, nlv);
        if (v.r < 0.002) continue;
        occ += v.r * smoothstep(bias, bias + tw, zr - v.g / v.r * 4096.0);   // заслонившие перед точкой, а не за ней
    }
    occ /= float(n);
    // 4) тень распыляется к концу (зазор до заслонившего, «spread») и гаснет у края карты
    const float rgap = max(sh.lpos[idx].w * sh.cfg2.w, 1.0);
    occ *= clamp(1.0 - (zr - zb) / rgap, 0.0, 1.0);
    const vec2 e = min(uv, 1.0 - uv);
    occ *= smoothstep(0.0, 0.03, min(e.x, e.y));
    return clamp(occ, 0.0, 1.0);
}
#endif
// сила света лампы в точке (для доли света): спад (1 - (d/R)^2)^2 и косинус с обтеканием wr
float lampE(vec3 L, float R, float pw, vec3 P, vec3 N, float wr) {
    vec3 toL = L - P;
    float d = length(toL);
    if (pw <= 0.0 || d >= R) return 0.0;
    float x = d / R, a = 1.0 - x * x;
    float ndl = (d > 1e-3) ? dot(N, toL / d) : 1.0;
    return pw * a * a * clamp((ndl + wr) / (1.0 + wr), 0.0, 1.0);
}

// ===== РАЗБОР ТЕКСЕЛЯ (09.10.2026: вынесен из main в texelPath) ===================================================
// Цвет текселя × цвет вершины (rgb8), «альбедо» для света (alb8) и «смешивается ли точка» (blend_this). false — точка
// прозрачна или не этого прохода (прежде здесь был discard). Входы — через g_uv / g_col / g_ruv: в варианте DC_SAMPLE_LOOP
// они взяты в точке выборки, в прочих — как пришли. Текст разбора — прежний.
bool texelPath(const int flags, const int pass_blend, out vec3 rgb8, out vec3 alb8, out bool blend_this) {
    rgb8 = vec3(0.0);
    alb8 = vec3(0.0);          // 25.09: «альбедо» для вспышки — цвет текселя (или вершины у нетекстурированных)
    blend_this = false;
    bool texel_blend = false;

    if ((flags & F_DITHER) != 0) {
        // CHAIN-LINK, NO CHECKER (14.09.2026 evening, player's two frames: "replace
        // mesh 1 (checker) with mesh 2 (the yard fence's diamond wire); where 2
        // already exists, remove 1"). A drawn lattice punched with a checker: keep
        // the wire texels (colour differs from the cell colour), the cells and the
        // punched texels are see-through. A checker-only texture: a procedural
        // diamond wire of period MESH_P in the texture's own colour, see-through
        // between the wires. Outside the checker zone (frame, panels): as drawn.
        int iy = v_info.y, iz = v_info.z;
        vec2 tuv = texelUV();
        int u = int(tuv.x), v = int(tuv.y);
        int zc = (flags >> 10) & 4095;
        vec3 cell8 = vec3(float(zc & 15), float((zc >> 4) & 15), float((zc >> 8) & 15)) * 17.0;
        // 31.10.2026: место карты решётки 1..8 (0 - нет): у F_DLATT биты 20..23 поля CLUT x, у F_SUBST биты 16..19 флагов.
        // Слово карты вместо текселя и dzone (до ~50 чтений VRAM); слово 2 и место 0 - тексель и зона по соседям, как было
        const int ds = ((flags & F_DLATT) != 0) ? ((iy >> 20) & 15) : ((flags & F_SUBST) != 0) ? ((flags >> 16) & 15) : 0;
        const uint dw = (ds > 0) ? dithcFetch(ds - 1, u, v) : 2u;
        const bool dmap = dw != 2u;
        uint texel = dmap ? ((dw == 1u) ? 0u : dw) : sampleWin(u, v, iy, iz, v_info.x);
        vec3 t8;
        if ((flags & F_DLATT) != 0) {
            // PURE CHECKER (14.09.2026 evening, final): a fine dither grille whose
            // "low-res underlay" is drawn both as colour and as extra holes. Inside
            // the checker zone draw ONE native-phase checker in the cell colour
            // (punched parity see-through, the other parity filled whatever the
            // texel), outside it (frame) the texture as drawn.
            int ph = ((flags & F_DPH) != 0) ? 1 : 0;
            if (dmap ? (dw == 1u) : dzone(u, v, texel, iy, iz, v_info.x)) {
                if (((u + v) & 1) == ph) return false;
                t8 = cell8;
            } else {
                if (texel == 0u) return false;
                t8 = t5to8(texel);
            }
            texel_blend = false;
        } else if ((flags & F_SUBST) != 0) {
            // CHAIN-LINK INSTEAD OF THE FINE DITHER GRILLE (14.09.2026 evening, player's
            // markup: green = chain-link is right, red = the fine grille is wrong): inside
            // the checker zone sample a clean 64x64 window of the page's chain-link with
            // its own CLUT; outside the zone (frame) the texture as drawn.
            // 15.09: packing (pt_renderer.c rl_emit_poly): window wu/16, wv/16 in tpage bits
            // 16..19 / 20..23, chain-link CLUT (x/16-48, y-496) in bits 20..23 of the CLUT
            // fields, scale x4 in flags bits 11..15 - the chain-link runs at S x the
            // grille's UV rate so its cells match the real chain-link next to it.
            if (dmap ? (dw == 1u) : dzone(u, v, texel, iy, iz, v_info.x)) {
                int scx = (((iy >> 20) & 15) + 48) * 16, scy = ((iz >> 20) & 15) + 496;
                int wu = ((v_info.x >> 16) & 15) * 16, wv = ((v_info.x >> 20) & 15) * 16;
                float sc = float((flags >> 11) & 31) * 0.25;
                if (sc <= 0.0) sc = 1.0;
                int su = int(floor(g_uv.x * sc)) & 63, sv = int(floor(g_uv.y * sc)) & 63;
                uint t2 = sampleTexel(wu + su, wv + sv, v_info.x, scx, scy);
                if (t2 == 0u) return false;
                t8 = t5to8(t2);
            } else {
                if (texel == 0u) return false;
                t8 = t5to8(texel);
            }
            texel_blend = false;
        } else {
            // WIRE ON REAL HOLES + CHECKER (val 2): every opaque texel is wire (or
            // frame) and stays, unless it is an isolated speck; a punched texel ON
            // a wire line (two opaque neighbours on opposite sides) is filled from
            // them, every other transparent texel is a real hole.
            uint n[8];
            n[0] = sampleWin(u - 1, v, iy, iz, v_info.x); n[1] = sampleWin(u + 1, v, iy, iz, v_info.x);
            n[2] = sampleWin(u, v - 1, iy, iz, v_info.x); n[3] = sampleWin(u, v + 1, iy, iz, v_info.x);
            n[4] = sampleWin(u - 1, v - 1, iy, iz, v_info.x); n[5] = sampleWin(u + 1, v + 1, iy, iz, v_info.x);
            n[6] = sampleWin(u - 1, v + 1, iy, iz, v_info.x); n[7] = sampleWin(u + 1, v - 1, iy, iz, v_info.x);
            if (texel != 0u) {
                int cnt = 0;
                for (int i = 0; i < 8; i++) if (n[i] != 0u) cnt++;
                if (cnt == 0) return false;
                t8 = t5to8(texel);
                texel_blend = (texel & 0x8000u) != 0u;
            } else {
                vec3 acc = vec3(0.0); float cnt = 0.0;
                for (int i = 0; i < 8; i += 2)
                    if (n[i] != 0u && n[i + 1] != 0u) { acc += t5to8(n[i]) + t5to8(n[i + 1]); cnt += 2.0; }
                if (cnt == 0.0) return false;
                t8 = acc / cnt;
                texel_blend = false;
            }
        }
        rgb8 = min(t8 * g_col / 128.0, vec3(255.0));
        alb8 = t8;
    } else if ((flags & F_TWIN) != 0) {
        // F_BLIT — VRAM refresh quad (upload/copy mirrored in stream order):
        // raw 15bpp fetch at absolute VRAM coords, no CLUT, no transparency.
#ifndef DC_FX_PASS
        if (v_rep >= 0) {
            // 05.10: залит экран из mods — его картинка PNG (любого размера) вместо залитых пикселей
            rgb8 = TEX_D(repTex[DC_REPI(v_rep & 4095)], g_ruv, g_dRx, g_dRy).rgb * 255.0;   /* 02.12.2026: the place only */
        } else
#endif
        {
#ifndef DC_FX_PASS
        // 30.11.2026: SMOOTH 2D SCREENS AND VIDEOS (gfx.screenfilter - params.w bit 32768, crispness gfx.screensharp - bits
        // 16..19). The title, the menus, the pictures and the videos the game puts into VRAM whole were taken pixel by pixel:
        // at 4K a pixel of the PS1 became a square of 9 x 9. Now bilinear inside the blit's rectangle (trep_tri: x0 and x1 in
        // the number -1 - code, y0 + 1 and y1 + 1 in the place), the blend squeezed towards the pixel border as with textures
        const int pwt = int(pc.params.w + 0.5);
        if ((pwt & 32768) != 0 && v_rep < 0 && v_repuv.x > 0.5) {
            const int L = -1 - v_rep;
            const ivec4 r = ivec4(L & 1023, (L >> 10) & 1023, int(v_repuv.x + 0.5) - 1, int(v_repuv.y + 0.5) - 1);
            const vec2 f = g_uv - 0.5;
            const ivec2 i0 = ivec2(floor(f));
            vec2 d = fract(f);
            const float wd = clamp(max(1.0 - 0.85 * float((pwt >> 16) & 15) / 15.0, max(length(g_dUx), length(g_dUy))),
                                   0.05, 1.0);
#ifndef DC_LEAN
            // 03.12.2026: SMOOTH OUTLINES (bit 22, gfx.texedge) on the screens too: letters and lines of the menus and pictures
            const float tpx = max(length(g_dUx), length(g_dUy));
            const float eAmt = (DC_X_EDGE && (pwt & 4194304) != 0) ? 1.0 - smoothstep(0.5, 1.0, tpx) : 0.0;
            bool eDone = false;
            if (eAmt > 0.0) {                                      // the cell's four; the other twelve only on an outline
                const ivec2 w0 = i0 - 1;                           // 04.12.2026: the 4 x 4's corner; a corner at a time
                const uint t5 = scrTx(w0, 1, 1, r), t6 = scrTx(w0, 2, 1, r), t9 = scrTx(w0, 1, 2, r), t10 = scrTx(w0, 2, 2, r);
                if (edgeSpread(t5, t6, t9, t10, false) > 96.0) {
                    float eb = 2.0 * edgeD(t5, t10, false), es = 2.0 * edgeD(t6, t9, false);
                    edgeGroup(scrTx(w0, 0, 0, r), scrTx(w0, 1, 0, r), scrTx(w0, 0, 1, r), t5, t6, t9, true, false, eb, es);
                    edgeGroup(scrTx(w0, 3, 0, r), scrTx(w0, 2, 0, r), scrTx(w0, 3, 1, r), t6, t5, t10, false, false, eb, es);
                    edgeGroup(scrTx(w0, 0, 3, r), scrTx(w0, 1, 3, r), scrTx(w0, 0, 2, r), t9, t10, t5, false, false, eb, es);
                    edgeGroup(scrTx(w0, 3, 3, r), scrTx(w0, 2, 3, r), scrTx(w0, 3, 2, r), t10, t9, t6, true, false, eb, es);
                    const vec4 w = edgeWeights(eb, es, t5, t6, t9, t10, false, d, wd, tpx, eAmt);
                    rgb8 = t5to8(t5) * w.x + t5to8(t6) * w.y + t5to8(t9) * w.z + t5to8(t10) * w.w;
                    eDone = true;
                }
            }
            if (eDone) {
            } else
#endif
            {
            if (wd < 1.0) d = clamp((d - 0.5) / wd + 0.5, 0.0, 1.0);
            const int x0 = clamp(i0.x, r.x, r.y), x1 = clamp(i0.x + 1, r.x, r.y);
            const int y0 = clamp(i0.y, r.z, r.w), y1 = clamp(i0.y + 1, r.z, r.w);
            rgb8 = mix(mix(t5to8(vramFetch(x0, y0)), t5to8(vramFetch(x1, y0)), d.x),
                       mix(t5to8(vramFetch(x0, y1)), t5to8(vramFetch(x1, y1)), d.x), d.y);
            }
        } else
#endif
        {
        uint texel = vramFetch(int(g_uv.x), int(g_uv.y));
        rgb8 = vec3(float(texel & 31u), float((texel >> 5) & 31u),
                    float((texel >> 10) & 31u)) * 8.0;
        }
        }
    } else if ((flags & F_TEXTURED) != 0) {
        int iy = v_info.y, iz = v_info.z;
        int pw = int(pc.params.w + 0.5);
        bool true_color = (pw & 1) != 0;
        bool tex_filter = (pw & 2) != 0;
        vec3 t8;
        bool hifont_done = false;
        if (v_rep >= 0) {                     // 06.10.2026: и в проходах свечения/отражения (меш из mods)
            vec4 rc = TEX_D(repTex[DC_REPI(v_rep & 4095)], g_ruv, g_dRx, g_dRy);
            vec2 ruv = texelUV();
            // 31.10.2026: слот +4096 - тексель, изменённый анимацией лица, родной (выборка картинки - до ветки, в общем потоке)
            // 02.12.2026: the bit 4096 itself - above it the material of the picture's maps (v_rep >> 13)
            if ((v_rep & 4096) == 0 || !faceLive(int(ruv.x), int(ruv.y), iy, iz, v_info.x)) {
                if (rc.a < 0.5) return false;
                uint rtx = sampleWin(int(ruv.x), int(ruv.y), iy, iz, v_info.x);
                texel_blend = (rtx & 0x8000u) != 0u;
                t8 = rc.rgb * 255.0;
                hifont_done = true;   // дальше — как у готового текселя
#if !defined(DC_FX_PASS) && !defined(DC_LEAN)
                g_repHit = true;
#endif
            }
        } else
        if ((flags & F_HIFONT) != 0) {
            // page-relative texel -> atlas coordinate (the atlas covers the
            // whole 256x256 page, bilinear across the S x S sub-texels)
            // the image holds two pages stacked: font page on top, title strips below
            float pageOff = ((flags & F_HIFONT2) != 0) ? 256.0 : 0.0;
            vec2 fuv = vec2(mod(g_uv.x, 256.0) / 256.0, (mod(g_uv.y, 256.0) + pageOff) / 512.0);
            vec4 hf = TEX_D(fontHi, fuv, g_dUx * vec2(1.0 / 256.0, 1.0 / 512.0), g_dUy * vec2(1.0 / 256.0, 1.0 / 512.0));
            if (hf.b < 0.5) {
                if (hf.a < 0.5) return false;                 // crisp edge at S x density
                int gi = clamp(int(hf.g * 15.0 + 0.5), 1, 15);
                vec3 body = t5to8(vramFetch((iy & 0x3FF) + gi, iz & 0x3FF));
                vec3 outl = t5to8(vramFetch((iy & 0x3FF) + 1,  iz & 0x3FF));
                t8 = mix(outl, body, clamp(hf.r, 0.0, 1.0));
                texel_blend = false;
                hifont_done = true;
            }
        }
        bool prev_done = false;
        if (!hifont_done && pc.prevMap.z > 0.5 && ((v_info.x >> 7) & 3) == 2) {
            // 15 bpp texel = a copy of the display buffer? colour from the previous hi-res frame
            vec2 cuv = g_uv;
            float dome = 1.0;
            if (pc.prevMap.z > 2.5) {
                // 21.09.2026: SMOOTH SCENE-CAPTURE CELL. The game warps the captured piece with four quads sharing a displaced
                // centre vertex - a piecewise-linear pyramid whose creases (and the flat x1.078 tint of the whole cell) read as
                // rectangles at 1080p. Here the cell is ONE undisplaced quad (g_uv = position inside the cell, texels) and the
                // displacement is a smooth dome: D * smoothstep(1 - r), zero with zero slope at the rim. Inverse by fixed point:
                // find p with p + D f(p) = this fragment. Cell size rides in the tpage high bits, D in the CLUT fields.
                vec2 hs = vec2(float(((v_info.x >> 9) & 63) * 4), float(((v_info.x >> 15) & 63) * 4)) * 0.5;
                vec2 dn = (vec2(float(v_info.y), float(v_info.z)) - 32768.0) / 16.0 / hs;
                float dl = length(dn);
                if (dl > 0.62) dn *= 0.62 / dl;                 // keep the map one-to-one (max slope of the dome is 1.5)
                vec2 sp = g_uv / hs - 1.0;
                vec2 p = sp;
                for (int it = 0; it < 20; it++) {
                    float u1 = clamp(1.0 - length(p), 0.0, 1.0);
                    dome = u1 * u1 * (3.0 - 2.0 * u1);
                    p = sp - dn * dome;
                }
                cuv = (p + 1.0) * hs;
                // 01.10.2026 (player, slot 6: "visual jitter"): SSAO is computed from the UNdisplaced depth of the world, so
                // under a dome its dark creases and halos (Regina's outline!) lie beside the displaced picture and swim at
                // 30 Hz. Fade the occlusion out where the picture is shifted by more than ~2 output pixels (prevMap.w bit 2).
                if ((int(pc.prevMap.w + 0.5) & 2) != 0) {
                    float tpo = max(length(g_dUy), 1e-4);          // PS1 pixels per output pixel
                    float sh = length(dn * hs) * dome / tpo;      // this fragment's shift, output pixels
                    g_aoCell = clamp(1.0 - sh * 0.5, 0.0, 1.0);
                }
            }
            vec2 P = vec2(float((v_info.x & 15) * 64), float(((v_info.x >> 4) & 1) * 256)) + cuv;
            vec2 q = (P - pc.prevRect.xy) / pc.prevRect.zw;
            if (q.x >= 0.0 && q.y >= 0.0 && q.x < 1.0 && q.y < 1.0) {
                if (pc.prevMap.z > 1.5) {
                    // 21.09.2026: SCENE CAPTURE (gpu_vk_raster.cpp Scap) - the game copied a piece of THIS frame into a
                    // scratch texture and draws it back warped (the "Third Energy" space distortion). prevTex holds our own
                    // frame as drawn so far; the VRAM copy is the software raster's picture (no room in it - black), so
                    // its zero texels must not punch holes. Bilinear by hand: the sampler is NEAREST.
                    vec2 ts = vec2(textureSize(prevTex, 0));
                    vec2 st = q * pc.prevMap.xy * ts - 0.5;
                    vec2 fr = fract(st);
                    vec2 b0 = (floor(st) + 0.5) / ts, b1 = b0 + 1.0 / ts;
                    vec3 c00 = TEX_0(prevTex, b0).rgb, c10 = TEX_0(prevTex, vec2(b1.x, b0.y)).rgb;
                    vec3 c01 = TEX_0(prevTex, vec2(b0.x, b1.y)).rgb, c11 = TEX_0(prevTex, b1).rgb;
                    t8 = mix(mix(c00, c10, fr.x), mix(c01, c11, fr.x), fr.y) * 255.0;
                    texel_blend = true;               // the frame is drawn with the mask bit set: a semi prim blends whole
                    if ((int(pc.prevMap.w + 0.5) & 1) != 0) {   // 01.10: no tint at all - only the transparent displacement
                        t8 = t8 / max(g_col / 128.0, vec3(0.01));
                    } else if (pc.prevMap.z > 2.5) {  // smooth cell: the cell's tint fades out with the dome (no bright box)
                        vec3 m = max(g_col / 128.0, vec3(0.01));
                        t8 = t8 * mix(vec3(1.0), m, dome) / m;
                    }
                } else {
                    uint texel = sampleWin(int(g_uv.x), int(g_uv.y), iy, iz, v_info.x);
                    t8 = TEX_0(prevTex, q * pc.prevMap.xy).rgb * 255.0;
                    if (texel == 0u) {
                        // 07.12.2026 (player: "the briefing still twitches"): THE AFTERGLOW OVER ALL OF OUR PICTURE. The
                        // terminal's copy is B/2 + F/2, its transparency (texel 0) came from VRAM - the software raster's
                        // frame, where the doctor's bust is narrower (squeezed by the widescreen GTE: 100 points against our
                        // 130). On a strip at each side of our bust VRAM is empty: the copy was transparent there - the
                        // middle of the bust trailed, its edges did not, and as the bust turned they went in and out of the
                        // strip and jerked. A semi copy over a place where VRAM is empty but our previous frame has a picture
                        // now blends, as the afterglow around it does; where both are empty it stays transparent
                        if ((flags & F_SEMI) == 0 || max(t8.r, max(t8.g, t8.b)) < 4.0) return false;
                        texel_blend = true;
                    } else {
                        texel_blend = (texel & 0x8000u) != 0u;
                    }
                }
                prev_done = true;
            }
        }
        if (hifont_done || prev_done) {
            // done above
        } else if (tex_filter) {
            // DuckStation "Bilinear": filter AFTER palette decode, masking
            // fully-transparent texels out of the weight sum.
            // 30.11.2026: the tap itself - texTap; here its rectangle, crispness and how many taps
            ivec4 lim = ivec4(-1048576, 1048576, -1048576, 1048576);   // no rectangle: nothing to keep inside
            float wd = 1.0;
            vec2 ax = vec2(0.0), ain = vec2(0.0);   // half the row of taps; the inner pair's place (four taps)
            int n = 1;
#ifndef DC_FX_PASS
            // 30.11.2026: NO EDGE BLENDING - the four texels stay inside the polygon's UV rectangle (gpu_vk_raster.cpp trep_tri
            // puts it where a picture from mods would go: umin, umax, vmin in the number -1 - code, vmax + 1 in the place): an
            // edge texel is repeated instead of mixing in the neighbouring picture of the texture page - no coloured seams.
            // 05.12.2026 (review): the price - where one picture goes on over several polygons, the step between the texels on
            // their common edge stays sharp. The windows of the pictures (texdump) are no better a limit: two pictures side by
            // side on a page with one palette fall into one window, and their seam would come back
            if (v_rep < 0 && v_repuv.x > 0.5) {
                const int L = -1 - v_rep;
                lim = ivec4(L & 255, (L >> 8) & 255, (L >> 16) & 255, int(v_repuv.x + 0.5) - 1);
            }
            const float lx = length(g_dUx), ly = length(g_dUy), lmax = max(lx, ly);   // texels of the game in a pixel
            // 30.11.2026: CRISPNESS (gfx.texsharp, bits 11..14): the blend between texels is squeezed towards their border -
            // the middle of a texel stays even, the step between texels stays smooth; never narrower than a pixel (where a
            // pixel covers a texel or more - plain bilinear, no shimmer)
            // 03.12.2026 (player: "the sharpness rises when you come up to a far texture"): the crispness comes in over a texel of 1
            // to 4 pixels, not 1 to 1.4 - no step of sharpness at one distance
            const float tsh = float((pw >> 11) & 15) / 15.0;
            if (tsh > 0.0) wd = clamp(max(lmax, mix(1.0 - 0.85 * tsh, 1.0, smoothstep(0.25, 1.0, lmax))), 0.05, 1.0);
            // 30.11.2026: FAR AWAY (bit 2097152, DC_TEX_FAR=0 - one tap): a pixel covers more than a texel - the floor ahead at a
            // slant, distant walls. The game's textures have no mip levels, so one tap skipped texels and the picture crawled
            // as the camera moved; now up to four taps along the long side of the pixel's footprint, averaged.
            // 03.12.2026: the row of taps spans lmax - 1 texels, from nothing at a texel a pixel: before, two taps half a texel
            // apart came in at once there and halved the contrast of the fine detail - coming closer, the sharpness jumped back.
            // Four taps from 2 texels a pixel: the inner pair starts where the two were (half a texel out) and stays there
            // until the row is 3 texels long, then all four go a third of the row apart - no jump at 2 either
            if ((pw & 2097152) != 0 && lmax > 1.0) {
                const vec2 dir = ((lx >= ly) ? g_dUx : g_dUy) / lmax;
                ax = dir * (0.5 * (lmax - 1.0));
                ain = dir * max(0.5, (lmax - 1.0) / 6.0);
                n = lmax > 2.0 ? 4 : 2;
            }
#endif
            vec3 acc = vec3(0.0);
            float ws = 0.0, wdom = -1.0;
            uint dom = 0u;
#if !defined(DC_FX_PASS) && !defined(DC_LEAN)
            // 03.12.2026: SMOOTH OUTLINES (bit 22, gfx.texedge) close up - in full from a texel of 2.9 pixels, none at 1.4 (finer
            // steps barely show; a cheaper frame); the relief's slope from the same texels (texNear) where the relief may come
            const float eAmt = (DC_X_EDGE && (pw & 4194304) != 0 && n == 1) ? 1.0 - smoothstep(0.35, 0.7, lmax) : 0.0;
            // 04.12.2026: the slope only for a relief this shader has (DC_F_X; the metal's - with Materials or the flash's)
            const bool rlWant = n == 1 && ((DC_X_RELIEF && sh.rlf.x > 0.0) || ((DC_F_MATER || DC_F_FLASH_RELIEF) && sh.mrg.y > 0.0)) &&
                                (flags & (F_ACTOR | F_CHAR | F_SUBST | F_DITHER | F_TWIN | F_HIFONT | F_RAW)) == 0;
            if (eAmt > 0.0 || rlWant) texNear(g_uv, lim, wd, lmax, eAmt, rlWant, iy, iz, v_info.x, acc, ws, dom, wdom);
            else
#endif
            for (int k = 0; k < n; k++)
                texTap(g_uv + ((n == 1) ? vec2(0.0) : (k == 0) ? -ax : (k == n - 1) ? ax : (k == 1) ? -ain : ain),
                       lim, wd, iy, iz, v_info.x, acc, ws, dom, wdom);
            if (ws < 0.25 * float(n)) return false;   // mostly transparent
            t8 = acc / ws;
            // semi bit from the dominant contributor
            texel_blend = (dom & 0x8000u) != 0u;
        } else {
            vec2 tuv = texelUV();
            uint texel = sampleWin(int(tuv.x), int(tuv.y), iy, iz, v_info.x);
            if (texel == 0u) return false;            // fully transparent texel
            texel_blend = (texel & 0x8000u) != 0u;
            t8 = t5to8(texel);
        }
        alb8 = t8;
        if ((flags & F_RAW) != 0) {
            rgb8 = t8;
        } else {
            rgb8 = min(t8 * g_col / 128.0, vec3(255.0));
            // DuckStation "true colour": keep the full 8-bit result, no
            // ordered dither — at high internal resolution the dither grid
            // reads as noise instead of smoothing 5-bit banding.
            if (!true_color) {
                int d = dither4[(int(gl_FragCoord.y) & 3) * 4 + (int(gl_FragCoord.x) & 3)];
                rgb8 = clamp(rgb8 + vec3(float(d)), vec3(0.0), vec3(255.0));
            }
        }
    } else {
        // untextured: Gouraud color; whole prim blends when semi
        texel_blend = true;
        rgb8 = g_col;
        alb8 = g_col;
        if ((int(pc.params.w + 0.5) & 1) == 0) {
            int d = dither4[(int(gl_FragCoord.y) & 3) * 4 + (int(gl_FragCoord.x) & 3)];
            rgb8 = clamp(rgb8 + vec3(float(d)), vec3(0.0), vec3(255.0));
        }
    }

    bool semi = (flags & F_SEMI) != 0;
    blend_this = semi && texel_blend;
    // two-pass split: pass 0 draws non-blend texels, pass 1 draws blend texels (01.10 вечер: pass 2 — стекло, все тексели)
    if (pass_blend != 2 && (pass_blend == 0 ? blend_this : !blend_this)) return false;
    return true;
}

#ifndef DC_FX_PASS
// 30.11.2026: the size of a picture's window in texels of the game from the derivatives in one direction: the place in the
// picture is (UV of the game - corner of the window) / size, so they differ by exactly that; the direction where the picture
// changes more. 0 - unknown (no picture, or it does not change on screen)
float repWin(const float dU1, const float dU2, const float dR1, const float dR2) {
    const bool first = abs(dR1) >= abs(dR2);
    const float r = first ? dR1 : dR2;
    return abs(r) > 1e-12 ? abs((first ? dU1 : dU2) / r) : 0.0;
}
// 27.09 вечер: ШЕРОХОВАТЫЙ МЕТАЛЛ - рельеф из текстуры, блеск и шероховатость текселя (см. main). 25.10.2026: текст блока main
// без изменений, main зовёт его там, где рельеф нужен.
// 30.11.2026: A PICTURE FROM MODS (g_repHit) - the relief and the grain follow the picture itself. Before, the neighbours were
// the game's texels under it and the grain went by them: the steps of the old grid showed through a picture four times finer.
// Now the neighbours come from the picture, one texel of the game away (the strength the same as with the game's texture), at
// any point, from the mip level that holds that step (far away the step is a pixel: no shimmer); the grain - by the texels of
// the picture of the level the pixel sees. rWin - the window of the picture in texels of the game (main, repWin).
// 02.12.2026: THE RELIEF OF EVERY SURFACE (player: "relief in the game - bricks and seams cut out by the lamps and the
// flashes"): the relief of metalRelief is texRelief now. The metal calls it with its own strength (sh.mrg.y), as before; every
// other textured surface of the world with gfx.relief (sh.rlf.x), faded where a texel of the game becomes smaller than a pixel
// (far = true: no shimmer far away). A picture from mods whose pack has a normal map (_n.png, OpenGL: green - up) takes the map
// instead of the brightness: nslot - its place in repTex, -1 none. dRx / dRy - the derivatives of the place in the picture, taken
// in the uniform flow of main (here the flow may branch per pixel).
vec3 texRelief(const vec3 alb8, const vec3 v_vpt, const vec3 v_nrm, const vec3 dVx, const vec3 dVy, const vec2 dUx,
               const vec2 dUy, const vec2 dRx, const vec2 dRy, const vec2 rWin, const float k, const int nslot, const bool far) {
#ifndef DC_LEAN
        const bool hd = g_repHit;
        if (hd && nslot >= 0) {
            // базис текстуры без касательных вершин (производные точки и UV): T — куда растёт u, B — куда растёт v
            const vec3 c2 = cross(dVy, v_nrm), c1 = cross(v_nrm, dVx);
            const vec3 T = c2 * dUx.x + c1 * dUy.x, B = c2 * dUx.y + c1 * dUy.y;
            if (max(dot(T, T), dot(B, B)) <= 1e-24) return v_nrm;
            const vec3 V = normalize(-v_vpt);
            const vec3 t = textureGrad(repTex[DC_REPI(nslot)], g_ruv, dRx, dRy).rgb * 2.0 - 1.0;
            const vec3 n = normalize(v_nrm * max(t.z, 0.05) + normalize(T) * t.x - normalize(B) * t.y);   // green up: v back
            return (dot(n, V) > 0.05) ? n : v_nrm;                  // рельеф не разворачивает грань от камеры
        }
#else
        const bool hd = false;
#endif
        const float fpn = max(length(dUx), length(dUy));          // texels of the game in a pixel
        const float fade = far ? 1.0 - smoothstep(0.6, 1.6, fpn) : 1.0;   // 03.12.2026: was 0.75..1.5
        if (k <= 0.0 || fade <= 0.0) return v_nrm;
        const vec2 tuv = texelUV();
        const int tu = int(floor(tuv.x)), tv = int(floor(tuv.y));
        const int iy = v_info.y, iz = v_info.z;
        const vec3 LW = vec3(0.299, 0.587, 0.114) / 255.0;
        const int rs = v_rep & 4095;                               // the picture's place in the array
        vec2 rst = vec2(0.0);                                     // the step in the picture's UV
        float rsn = 1.0, rlod = 0.0;                              // the step in texels of the game, its mip level
        if (hd) {
            const vec2 rts = vec2(textureSize(repTex[DC_REPI(rs)], 0));
            const vec2 win = (rWin.x >= 0.5 && rWin.y >= 0.5) ? rWin : rts;   // no window (a model): a texel of the picture
            const vec2 hpn = rts / win;                           // texels of the picture in a texel of the game
            rsn = max(1.0, fpn);
            rst = rsn / win;
            rlod = log2(max(rsn * max(hpn.x, hpn.y), 1.0));
        }
        const float hC = dot(alb8, LW);
        float hL, hR, hU, hD;
        if (hd) {
            const vec3 LW1 = vec3(0.299, 0.587, 0.114);
            const vec4 cL = textureLod(repTex[DC_REPI(rs)], g_ruv - vec2(rst.x, 0.0), rlod);
            const vec4 cR = textureLod(repTex[DC_REPI(rs)], g_ruv + vec2(rst.x, 0.0), rlod);
            const vec4 cU = textureLod(repTex[DC_REPI(rs)], g_ruv - vec2(0.0, rst.y), rlod);
            const vec4 cD = textureLod(repTex[DC_REPI(rs)], g_ruv + vec2(0.0, rst.y), rlod);
            hL = (cL.a >= 0.5) ? dot(cL.rgb, LW1) : hC; hR = (cR.a >= 0.5) ? dot(cR.rgb, LW1) : hC;
            hU = (cU.a >= 0.5) ? dot(cU.rgb, LW1) : hC; hD = (cD.a >= 0.5) ? dot(cD.rgb, LW1) : hC;
        } else if (g_rlHave) {                                   // 03.12.2026: the smooth slope texNear found
            hL = 0.0; hR = g_rlG.x; hU = 0.0; hD = g_rlG.y;
        } else if (fpn <= 1.0) {                                  // close up without it: the cross here (slopeW)
            const vec2 f = g_uv - 0.5;
            const ivec2 i0 = ivec2(floor(f)) - 1;
            const vec2 d = fract(f);
            vec2 gO = vec2(0.0), gT = vec2(0.0);                  // 04.12.2026: a texel at a time (nearSlope)
            for (int k = 0; k < 12; k++) {
                const ivec2 o = (k < 4) ? ivec2(1 + (k & 1), 1 + (k >> 1)) : (k < 6) ? ivec2(k - 3, 0) :
                                (k < 8) ? ivec2(k - 5, 3) : (k < 10) ? ivec2(0, k - 7) : ivec2(3, k - 9);
                nearSlope(sampleWin(i0.x + o.x, i0.y + o.y, iy, iz, v_info.x), slopeW(o.x, o.y, d), gO, gT);
            }
            const vec2 g = gO + hC * gT;
            hL = 0.0; hR = g.x; hU = 0.0; hD = g.y;
        } else {
            // a texel smaller than a pixel (the relief fading out): the texel's own neighbours - its facets are pixels
            const uint n0 = sampleWin(tu - 1, tv, iy, iz, v_info.x), n1 = sampleWin(tu + 1, tv, iy, iz, v_info.x);
            const uint n2 = sampleWin(tu, tv - 1, iy, iz, v_info.x), n3 = sampleWin(tu, tv + 1, iy, iz, v_info.x);
            hL = (n0 != 0u) ? dot(t5to8(n0), LW) : hC; hR = (n1 != 0u) ? dot(t5to8(n1), LW) : hC;
            hU = (n2 != 0u) ? dot(t5to8(n2), LW) : hC; hD = (n3 != 0u) ? dot(t5to8(n3), LW) : hC;
        }
        // 04.12.2026: the basis (as above) after the heights - not held through their texels (registers on the Steam Deck)
        const vec3 c2 = cross(dVy, v_nrm), c1 = cross(v_nrm, dVx);
        const vec3 T = c2 * dUx.x + c1 * dUy.x, B = c2 * dUx.y + c1 * dUy.y;
        const float tb = max(dot(T, T), dot(B, B));
        if (tb <= 1e-24) return v_nrm;
        const vec3 V = normalize(-v_vpt);
        const float im = inversesqrt(tb);
        // перепад яркости 0.2 между соседями — наклон ~17°; 30.11.2026: a step longer than a texel - the same slope
        const float s = 1.5 * k * fade / rsn;
        const vec3 n = normalize(v_nrm - (T * ((hR - hL) * s) + B * ((hD - hU) * s)) * im);
        return (dot(n, V) > 0.05) ? n : v_nrm;                      // рельеф не разворачивает грань от камеры
}
void metalRelief(const vec3 alb8, const vec3 v_vpt, const vec3 v_nrm, const vec3 dVx, const vec3 dVy, const vec2 dUx,
                 const vec2 dUy, const vec2 dRx, const vec2 dRy, const vec2 rWin, const int nslot,
                 inout vec3 mN, inout float mShine, inout float mRough) {
        const vec2 tuv = texelUV();
        const int tu = int(floor(tuv.x)), tv = int(floor(tuv.y));
#ifndef DC_LEAN
        const bool hd = g_repHit;
#else
        const bool hd = false;
#endif
        const int rs = v_rep & 4095;                               // the picture's place in the array
        vec2 rts = vec2(1.0);                                     // the picture: its size in texels
        float rgc = 1.0;                                          // grain cell
        if (hd) {
            rts = vec2(textureSize(repTex[DC_REPI(rs)], 0));
            const vec2 win = (rWin.x >= 0.5 && rWin.y >= 0.5) ? rWin : rts;   // no window (a model): a texel of the picture
            const vec2 hpn = rts / win;                           // texels of the picture in a texel of the game
            const float fpn = max(length(dUx), length(dUy));      // texels of the game in a pixel
            rgc = exp2(max(0.0, ceil(log2(max(fpn * max(hpn.x, hpn.y), 1e-6)))));
        }
        // 02.12.2026: the relief - texRelief, at the metal's strength, near and far as before; the pack's normal map wins
        if (sh.mrg.y > 0.0 || nslot >= 0) mN = texRelief(alb8, v_vpt, v_nrm, dVx, dVy, dUx, dUy, dRx, dRy, rWin, sh.mrg.y, nslot, false);
        const vec3 a = alb8 / 255.0;
        const float amx = max(max(a.r, a.g), a.b), amn = min(min(a.r, a.g), a.b);
        const float sat = (amx - amn) / max(amx, 1e-3);
        const float rust = clamp((a.r - max(a.g, a.b)) * 5.0, 0.0, 1.0) * smoothstep(0.12, 0.35, sat);   // рыжее — ржавчина
        const float grime = 1.0 - smoothstep(0.05, 0.28, dot(a, vec3(0.299, 0.587, 0.114)));             // тёмное — грязь
        float grain;
        if (hd) {
            const ivec2 gc = ivec2(floor(g_ruv * rts / rgc));
            const uint hh = (uint(gc.x & 4095) * 73856093u) ^ (uint(gc.y & 4095) * 19349663u) ^ (uint(v_info.x & 0x1FF) * 83492791u);
            grain = float((hh >> 7) & 1023u) / 1023.0;
        } else {
            // 03.12.2026: blended between the texels like their colour (one value a texel made steps close up, as the relief did)
            const vec2 f = g_uv - 0.5;
            const ivec2 c0 = ivec2(floor(f));
            const vec2 e = fract(f);
            vec4 g4;
            for (int k = 0; k < 4; k++) {
                const ivec2 c = c0 + ivec2(k & 1, k >> 1);
                const uint hh = (uint(c.x & 255) * 73856093u) ^ (uint(c.y & 255) * 19349663u) ^ (uint(v_info.x & 0x1FF) * 83492791u);
                g4[k] = float((hh >> 7) & 1023u) / 1023.0;
            }
            grain = mix(mix(g4.x, g4.y, e.x), mix(g4.z, g4.w, e.x), e.y);
        }
        mShine = max((1.0 - clamp(sh.mrg.z, 0.0, 1.0) * max(rust, 0.7 * grime)) * (1.0 + sh.mrg.w * (grain - 0.5)), 0.0);
        mRough = clamp(sh.mrg.x, 0.0, 1.0);
}
#endif

// 06.12.2026: the cosine of the half-vector of L and V with N; 0 where L = -V (normalize of a zero vector is not a number)
float halfDot(const vec3 N, const vec3 L, const vec3 V) {
    const vec3 H = L + V;
    const float hh = dot(H, H);
    return hh > 1e-12 ? dot(N, H) * inversesqrt(hh) : 0.0;
}
// 06.12.2026 (player: "sometimes black pixels appear in the halos"): NO BLACK DOTS. The frame's target is RGBA8, and a colour
// that is not a number (0/0, the direction of a zero vector: a lamp, the view and a surface on one line) becomes 0 there - a
// black pixel, and it is where the light is brightest, inside the halo. In the glow buffer (the effects pass) such a pixel would
// spread through the blur into a dark square. The finished colour is tested once: one that is not a finite number takes the
// texel as the game shades it (texel x vertex colour; the vertex colour without a texture), the light's code stays as it is
// 07.12.2026 (player: the dots are still there): the test is by the number's bits - its exponent all ones is Inf or NaN. isnan
// and isinf may be dropped by a driver's compiler that takes every number of a shader for a finite one (fast maths); a test of
// the bits it cannot drop. And a colour below 0 (a light's term that took away) is 0 here, as the target would make it
bool notFinite(const vec3 v) { return any(equal(floatBitsToUint(v) & uvec3(0x7F800000u), uvec3(0x7F800000u))); }
bool notFinite1(const float v) { return (floatBitsToUint(v) & 0x7F800000u) == 0x7F800000u; }
vec3 finite8(const vec3 c, const vec3 alb8, const int flags) {
    if (!notFinite(c)) return max(c, vec3(0.0));
    const vec3 f = ((flags & F_TEXTURED) != 0) ? alb8 * g_col / 128.0 : g_col;
    return notFinite(f) ? vec3(0.0) : clamp(f, vec3(0.0), vec3(255.0));
}
void main() {
    int flags = v_info.w;
    int pass_blend = int(pc.params.x + 0.5);
    g_uv = v_uv; g_col = v_color; g_ruv = v_repuv;
#ifdef DC_SAMPLE_LOOP
    g_dRx = dFdx(v_repuv); g_dRy = dFdy(v_repuv);   // производные — здесь, в однородном потоке (в цикле выборок их нет)
    gl_SampleMask[0] = gl_SampleMaskIn[0];          // пути с ранним выходом пишут кадр всем покрытым выборкам
#endif

#ifdef DC_FX_PASS
    // 25.09 вечер: проход отражения — только то, что выше пола (пол и всё под ним не отражается и не заслоняет)
    const int fxMode = int(pc.prevMap.w + 0.5);
    if (fxMode == 2 && v_rfd < 3.0) discard;
    vec3 v_vpt = vec3(0.0);              /* ниже в этом варианте не читаются: выход — сразу после разбора текселя */
    vec3 v_nrm = vec3(0.0, 0.0, -1.0);
    const vec3 g_nrm = v_nrm;
    vec3 dVx = vec3(0.0), dVy = vec3(0.0);
    vec2 dUx = vec2(0.0), dUy = vec2(0.0);
#else
    // нормаль поверхности из производных видовой точки (18.09: по ней тень
    // не ложится на грани, отвёрнутые от лампы, и берётся смещение по наклону)
    vec3 v_vpt = shadowViewPoint();      /* кадр B возвращает её в своё пространство */
    vec3 v_nrm = vec3(0.0, 0.0, -1.0);
    // 27.09 вечер: производные точки и UV — здесь, в однородном потоке (рельеф металла ниже; после discard и в ветвлениях
    // по текселю производные не определены)
    const vec3 dVx = dFdx(v_vpt), dVy = dFdy(v_vpt);
    const vec2 dUx = dFdx(v_uv), dUy = dFdy(v_uv);
#ifndef DC_LEAN
    // 30.11.2026: a picture from mods - its window in texels of the game (metalRelief)
    const vec2 dRx = dFdx(v_repuv), dRy = dFdy(v_repuv);
    const vec2 rWin = vec2(repWin(dUx.x, dUy.x, dRx.x, dRy.x), repWin(dUx.y, dUy.y, dRx.y, dRy.y));
#endif
    {
        vec3 nrm = cross(dVx, dVy);
        float nl = length(nrm);
        if (nl > 1e-9) { nrm /= nl; v_nrm = (dot(nrm, v_vpt) > 0.0) ? -nrm : nrm; }
    }
    // 07.12.2026: ROOM VOLUME (2) - SMOOTH SURFACES (gfx.smoothnrm). g_nrm stays the face's own: the shadows' tests and biases
    // and the floor's mirror go by the true plane. The light goes by the smooth normal of the room's body (pt_renderer.c
    // ra_shade): a column, an arch, a pipe of a few flat faces is lit as the round thing it stands for, the facets do not
    // show as stripes. It is turned to the side we see (the face's normal faces us), and where it leans far from the face
    // (a polygon seen almost edge-on, a stretched interpolation) it hands over to the face's own
    const vec3 g_nrm = v_nrm;
    if (dot(v_snrm, v_snrm) > 0.25) {
        vec3 sn = normalize(v_snrm);
        float c = dot(sn, g_nrm);
        if (c < 0.0) { sn = -sn; c = -c; }
        v_nrm = normalize(mix(g_nrm, sn, smoothstep(0.2, 0.45, c)));
    }

    // Wireframe overlay (DC_WIREFRAME): flat green edges over the finished
    // image. Everything below is skipped - no texturing, no discards - so an
    // edge always shows, including the polygons that texture out to nothing.
    if ((int(pc.params.w + 0.5) & 32) != 0) {
        // vertex colour, not hardcoded green (2026-08-30): the overlay now
        // carries meaning - red enemy boxes, a green targeted one, a yellow
        // aim ray - and painting them all green erased it.
        out_color = vec4(clamp(v_color.rgb / 255.0, 0.0, 1.0), aoMaskOut());
        return;
    }

    // SHORT-BOOM BODY FADE (params.y, 1 = solid; params.z = cell size). When
    // the camera is pushed in close, the character blocks the view - the RE
    // remakes dissolve her there, this is that dissolve. There is no alpha to
    // dissolve WITH (PS1 semi-transparency is fixed halves/quarters and only
    // acts on bit-15 texels, which none of hers are), so it is a per-fragment
    // discard on an ordered 4x4 grid in SCREEN space: identical holes in her
    // front and back faces, so the room shows through them rather than her
    // own insides. 16 levels + the continuous ramp from the solver = smooth.
    if (pc.params.y < 0.999 && (flags & F_ACTOR) != 0) {
        int sc = int(max(pc.params.z, 1.0));
        ivec2 g = ivec2(gl_FragCoord.xy) / sc;
        float thr = (float(bayer4[(g.y & 3) * 4 + (g.x & 3)]) + 0.5) / 16.0;
        if (pc.params.y <= thr) discard;
    }

    // DC_DBG_PRIM: 1 = mosaic per prim identity; 2 = characters green / world
    // black; 3 = per-primitive colour, actor only; 4 = like 2 but the REAL
    // texture path runs first, so every discard the normal renderer performs
    // (transparent texel, bilinear coverage) shows up as a hole in the green
    // silhouette. Mode 2 answers "did the polygon rasterize", mode 4 answers
    // "did the polygon SURVIVE texturing" — the difference is the texture-side
    // dropout that grows as polygons minify with distance.
    int dbg = (int(pc.params.w + 0.5) >> 2) & 7;
    {
        if (dbg != 0 && dbg != 4 && (flags & F_TWIN) == 0) {     /* 28.09: режим 4 — после выборки текстуры (ниже) */
            if (pass_blend == 1) discard;        // single opaque pass
            if (dbg == 2) {
                // Actor green, other GEOMETRY dark blue, background stays
                // black — a black pixel INSIDE the body is a real hole
                // (nothing rasterized there), blue is just equipment/world.
                // Backface actor prims render DARK green: culling them
                // (tried) turned every silhouette-edge prim whose winding
                // breathes through zero into a fake blinking hole, while
                // bright green would hide real holes behind the backfaces.
                // Dark green = "inner surface here", still clearly not a
                // hole and clearly not the front mesh.
                if ((flags & 32) != 0) {
                    out_color = ((flags & 16) != 0) ? vec4(0.0, 0.35, 0.0, aoMaskOut())
                                                    : vec4(0.0, 0.0, 0.45, aoMaskOut());
                    return;
                }
                out_color = ((flags & 16) != 0) ? vec4(0.0, 1.0, 0.0, aoMaskOut())
                                                : vec4(0.0, 0.0, 0.45, aoMaskOut());
                return;
            }
            // dbg 3 = per-PRIMITIVE identity colour, ACTOR only, world black:
            // every body polygon keeps one stable colour frame to frame, so a
            // polygon that blinks, swaps with its neighbour, or loses the
            // depth test shows up as a colour change — invisible in the flat
            // green view where the whole body is one colour.
            uint h = (uint(v_uvp.x) * 73856093u) ^ (uint(v_uvp.y) * 19349663u) ^
                     (uint(v_info.x) * 83492791u) ^ (uint(v_info.z) * 2654435761u);
            vec3 idc = vec3(float((h >> 16) & 255u),
                            float((h >> 8) & 255u),
                            float(h & 255u)) / 255.0;
            out_color = vec4(0.25 + 0.75 * idc, aoMaskOut());
            return;
        }
    }
#endif

    vec3 rgb8;
    vec3 alb8 = vec3(0.0);       // 25.09: «альбедо» для вспышки — цвет текселя (или вершины у нетекстурированных)
    bool blend_this = false;
    g_dUx = dUx; g_dUy = dUy;
#ifdef DC_SAMPLE_LOOP
    {   // 09.10: тексель в точке каждой покрытой выборки; прозрачные и чужого прохода снимаются маской, свет ниже — один раз
        // по среднему цвету оставшихся (свет линеен по цвету текселя: тень — множитель, луна, вспышки, свет — прибавки)
        // 28.10.2026: ОДИН ТЕКСЕЛЬ НА ПИКСЕЛЬ. При 3-5x точка текстуры PS1 закрывает несколько пикселей: внутри полигона все
        // выборки читают один и тот же тексель, и цикл делал одну работу N раз. Покрыты все выборки и у всех одна целая точка
        // текстуры (как её берёт texelPath) - texelPath один раз: тексель выборки 0, цвет вершин в центре (среднее цвета по
        // выборкам и есть центр). Края полигона, фильтрация, PNG из mods, шрифт, решётки и купол - по выборкам, как раньше.
        const int cov = gl_SampleMaskIn[0];
        bool one = false;
        if (DC_MS_FULL != 0 && cov == DC_MS_FULL && (flags & F_DITHER) == 0 && v_rep < 0) {
            const bool twin = (flags & F_TWIN) != 0;
            if (!twin && (flags & F_TEXTURED) == 0) one = true;            // без текстуры - только цвет вершин
            else if (twin || ((flags & F_HIFONT) == 0 && (int(pc.params.w + 0.5) & 2) == 0
                              && !(pc.prevMap.z > 0.5 && ((v_info.x >> 7) & 3) == 2))) {
                g_uv = interpolateAtSample(v_uv, 0);
                const ivec2 t0 = ivec2(twin ? g_uv : texelUV());
                one = true;
                for (int s = 1; (DC_MS_FULL >> s) != 0; s++) {
                    g_uv = interpolateAtSample(v_uv, s);
                    if (ivec2(twin ? g_uv : texelUV()) != t0) { one = false; break; }
                }
                g_uv = interpolateAtSample(v_uv, 0);
            }
        }
        // texelPath в шейдере один (два вызова - две копии кода, больше регистров): один тексель - один проход цикла
        vec3 rAcc = vec3(0.0), aAcc = vec3(0.0);
        int nKeep = 0, keep = 0;
        for (int m = one ? 1 : cov; m != 0; m &= m - 1) {                   // 28.10: только покрытые выборки, по порядку
            const int s = findLSB(m);
            if (!one) {
                g_uv = interpolateAtSample(v_uv, s);
                g_col = interpolateAtSample(v_color, s);
                g_ruv = interpolateAtSample(v_repuv, s);
            }
            vec3 r, a; bool bt;
            if (!texelPath(flags, pass_blend, r, a, bt)) continue;
            rAcc += r; aAcc += a; nKeep++; keep |= one ? cov : 1 << s;
            blend_this = bt;
        }
        if (nKeep == 0) discard;
        const float inv = 1.0 / float(nKeep);
        rgb8 = rAcc * inv; alb8 = aAcc * inv;
        gl_SampleMask[0] = keep;
        g_uv = v_uv; g_col = v_color; g_ruv = v_repuv;   // дальше (рельеф металла) — точка пикселя
    }
#else
    if (!texelPath(flags, pass_blend, rgb8, alb8, blend_this)) discard;
#endif
#ifndef DC_FX_PASS
    // 28.09.2026: DC_DBG_PRIM=4 — как 2 (Регина зелёная, прочая геометрия синяя, фон чёрный), но ПОСЛЕ настоящей выборки
    // текстуры: пиксель, который обычная отрисовка выбрасывает (прозрачный тексель), остаётся дырой в силуэте.
    if (((int(pc.params.w + 0.5) >> 2) & 7) == 4 && (flags & F_TWIN) == 0) {
        if (pass_blend == 1) discard;
        out_color = ((flags & 16) != 0) ? vec4(0.0, 1.0, 0.0, aoMaskOut()) : vec4(0.0, 0.0, 0.45, aoMaskOut());
        return;
    }
#endif

#ifdef DC_FX_PASS
    // 25.09 вечер: вывод проходов свечения и отражения. Сложение (pass 1 — полупрозрачные «сложение»: лазеры, ореолы,
    // вспышки) — свой цвет × вклад (prevRect.x), альфа не трогается. Непрозрачное: свечение — текстура «светится» (бит 23
    // страницы с 25.09 ночи; биты 21..22 — материал пола) своим цветом ярче порога (prevRect.z) × вклад (prevRect.y), прочее —
    // чёрный заслон; отражение — персонажи и «светится» своим цветом (альфа 1), прочее — заслон «отражать нечего» (0).
    {
        rgb8 = finite8(rgb8, alb8, flags);     // 06.12.2026: a NaN here would be a dark square in the halo after the blur
        const bool texOK = (flags & F_TEXTURED) != 0 && (flags & F_SUBST) == 0;
        const bool glowTex = texOK && ((v_info.x >> 23) & 1) != 0;
        const bool charP = (flags & (F_ACTOR | F_CHAR)) != 0;
        if (pass_blend == 1) {
            // свечение: только ядро ярче порога (prevRect.w) — лазеры и ореолы; тусклый большой конус света не светится.
            // 25.09 ночь (игрок, слот 13: «на текстуру лазеров свечение почему-то не действует»): полупрозрачное из списка
            // «светится» — без порога яркости (слой лазера — белый тексель × цвет вершины 20,0,0, ядро 0.15 < порога 0.55)
            // и со своим вкладом prevMap.x (glow_mark).
            float k = pc.prevRect.x;
            if (fxMode == 1) {
                if (glowTex) k = pc.prevMap.x;
                else k *= smoothstep(pc.prevRect.w, pc.prevRect.w + 0.3, max(max(rgb8.r, rgb8.g), rgb8.b) / 255.0);
                // 25.09 ночь: нетекстурное «сложение» (жёлтое стекло смотрового окна ST303 — теперь квадом в 3D, заливки)
                // не источник света — не светится; лазеры, огоньки и вспышки игры текстурные
                if ((flags & F_TEXTURED) == 0) k = 0.0;
            }
            out_color = vec4(rgb8 / 255.0 * k, 0.0);
            return;
        }
        if (fxMode == 1) {
            vec3 e = vec3(0.0);
            if (glowTex) {
                float lum = max(max(rgb8.r, rgb8.g), rgb8.b) / 255.0;
                e = rgb8 / 255.0 * smoothstep(pc.prevRect.z, pc.prevRect.z + 0.25, lum) * pc.prevRect.y;
            }
            // 25.09 ночь (3), игрок: «эмиссив уменьши в 3 раза, а свет от светящихся текстур верни как было»: альфа — метка
            // «здесь сама светящаяся текстура»; размытие несёт её до G1, сложение с кадром (dc_glow_comp.frag) кладёт на неё
            // только долю ореола glow_self — лампа не выбеливается, вокруг ореол полной силой
            out_color = vec4(e, (glowTex && pc.prevRect.y > 0.0) ? 1.0 : 0.0);
        } else {
            out_color = (charP || glowTex) ? vec4(rgb8 / 255.0, 1.0) : vec4(0.0);
        }
        return;
    }
#endif

    // ===== ШЕРОХОВАТЫЙ МЕТАЛЛ (27.09 вечер, игрок, слот 3: «материал металла как будто пластик а не металл. нет
    // шероховатости, нет матовости») ===== Блик, отблеск окружения и отражение пола считались по гладкой нормали грани —
    // весь металл блестел ровно, как пластмасса. Теперь у металла (материал 2, выбор в приложении):
    //  * РЕЛЬЕФ ИЗ САМОЙ ТЕКСТУРЫ: яркость текселя — высота, нормаль наклоняется по разности соседей (u±1, v±1) в базисе
    //    текстуры (T, B из производных видовой точки и UV) — блик и отблеск ломаются по рисунку рифлёнки, царапин, заклёпок;
    //  * МАТОВОСТЬ ПО ТЕКСЕЛЮ: ржавчина (рыжий оттенок) и грязь (тёмное) почти не блестят и не отражают, чистый металл — как
    //    был; зерно — разброс блеска по текселям (привязан к текселю, не плывёт);
    //  * ШЕРОХОВАТОСТЬ: блик шире и мягче, отблеск и отражение на полу слабее и мутнее, отражение дрожит по рельефу.
    // mrg (UBO 436..439): x шероховатость, y сила рельефа, z матовость ржавчины/грязи, w зерно; все 0 — как было
    // (DC_METAL_ROUGH=0 / галка F8 «металл шероховатый»).
    vec3 mN = v_nrm;          // нормаль с рельефом (у металла; прочим — нормаль грани)
    float mShine = 1.0;       // блеск текселя: 1 — чистый металл, меньше — ржавчина, грязь
    float mRough = 0.0;       // шероховатость (0 — как было)
    vec3 fN = v_nrm;          // 04.12.2026: the normal the shot's flash lights - mN, or the flash's own relief (below)
#ifndef DC_LEAN   // 25.10.2026: the last safe level (s_rasterSafe 2) - only the texel, item glint and glass
    // 02.12.2026: the maps of the picture's pack (normal, glow) - their places in repTex (-1 none); rlLit - mN has the relief
    int nMap = -1, eMap = -1;
    bool rlLit = false;
#ifndef DC_FX_PASS
    if (g_repHit && sh.rlf.w > 0.5) {
        const int m = v_rep >> 13;                                  // the material of the picture (gpu_vk_raster.cpp trep_mat)
        if (m > 0 && m <= 48) {
            const vec4 t = sh.mtab[(m - 1) >> 1];
            const vec2 e = (((m - 1) & 1) == 0) ? t.xy : t.zw;
            nMap = int(e.x + 0.5) - 1; eMap = int(e.y + 0.5) - 1;
        }
    }
    // 25.10.2026: рельеф считается там, где он нужен: с материалами - здесь, как было; без них (DC_F_MATER = false) его читает
    // только вспышка выстрела (mN) - там, когда вспышка есть
    const bool metalHere = !blend_this && v_vpt.z > 1.0 && (flags & (F_ACTOR | F_CHAR)) == 0 && (flags & F_TEXTURED) != 0 &&
        (flags & (F_SUBST | F_DITHER | F_TWIN)) == 0 && texMat(flags, v_info.x) == 2 &&
        (sh.mrg.x > 0.0 || sh.mrg.y > 0.0 || sh.mrg.z > 0.0 || sh.mrg.w > 0.0);
    if (DC_F_MATER && metalHere) {
        metalRelief(alb8, v_vpt, v_nrm, dVx, dVy, dUx, dUy, dRx, dRy, rWin, nMap, mN, mShine, mRough);
        rlLit = any(notEqual(mN, v_nrm));
    }
    // 02.12.2026: the relief of every other textured surface of the world (not the characters, the interface, the screens and the
    // half-transparent): gfx.relief, or the pack's normal map
    else if (!blend_this && v_vpt.z > 1.0 && (flags & (F_ACTOR | F_CHAR)) == 0 && (flags & F_TEXTURED) != 0 &&
             (flags & (F_SUBST | F_DITHER | F_TWIN | F_HIFONT)) == 0 && texMat(flags, v_info.x) != 7 &&
             DC_X_RELIEF && (sh.rlf.x > 0.0 || nMap >= 0)) {
        mN = texRelief(alb8, v_vpt, v_nrm, dVx, dVy, dUx, dUy, dRx, dRy, rWin, sh.rlf.x, nMap, true);
        rlLit = any(notEqual(mN, v_nrm));                           // far away the relief fades out: nothing to change
    }
    // 04.12.2026 (player: "more frames on the Deck"): without Materials the metal's relief at a shot's flash is made here, where the
    // derivatives are at hand, and not in the flash's block below - from there it kept them alive through the lamps, the shadows
    // and the moon: a frame with a flash took 128 VGPRs on RADV vangogh (8 waves), one without 96 (10). The same call, the same
    // inputs and the same pixels (the same test of the flash's radius); the lamps and the moon still take mN, the flash fN
    fN = mN;
    if (!DC_F_MATER && DC_F_FLASH_RELIEF && metalHere && sh.flp.w > 0.0 && length(sh.flp.xyz - v_vpt) < sh.flp.w) {
        float fShine = 1.0, fRough = 0.0;                           // the flash takes only the normal
        metalRelief(alb8, v_vpt, v_nrm, dVx, dVy, dUx, dUy, dRx, dRy, rWin, nMap, fN, fShine, fRough);
    }
#ifndef DC_LEAN
    // 03.12.2026: CLOSE-UP DETAIL (gfx.detail - sh.dtl.x; player: point 3, "a fine grain of the material on the surfaces near the
    // camera hides the blur of the low resolution"). Where a texel of the game covers several pixels the surface gets a fine
    // grain in the texture's own coordinates - it stays on the surface as the camera moves: value noise of 3 and of 7 cells a
    // texel, each faded in while its cell grows from 1.5 to 3 pixels (no shimmer, a slanted floor keeps it only near), as a
    // multiplier of the colour (the black stays black; 100 % - about 7 % of deviation). The surfaces of the relief, not the
    // pictures of packs (they have detail of their own)
    if (DC_X_DETAIL && sh.dtl.x > 0.0 && !g_repHit && !blend_this && v_vpt.z > 1.0 && (flags & (F_ACTOR | F_CHAR)) == 0 &&
        (flags & F_TEXTURED) != 0 && (flags & (F_SUBST | F_DITHER | F_TWIN | F_HIFONT | F_RAW)) == 0 && texMat(flags, v_info.x) != 7) {
        const float lm = max(max(length(g_dUx), length(g_dUy)), 1e-4);   // texels of the game in a pixel
        const float a1 = smoothstep(1.5, 3.0, 1.0 / (3.0 * lm)), a2 = smoothstep(1.5, 3.0, 1.0 / (7.0 * lm));
        if (a1 > 0.0) {
            const float n = a1 * (dtlNoise(g_uv * 3.0) - 0.5) + 0.6 * a2 * (dtlNoise(g_uv * 7.0 + 17.31) - 0.5);
            const float m = 1.0 + 0.3 * sh.dtl.x * n;
            rgb8 = min(rgb8 * m, vec3(255.0));
            alb8 *= m;
        }
    }
    // 03.12.2026: CONTACT SHADOWS (gfx.contact - sh.dtl.y; player: point 1, "a soft shadow under Regina and the creatures,
    // also without the lamps' shadows"). Each character of the frame (cs_build: its feet on its own floor - an ellipse along
    // the floor, from where its lowest vertices lie) darkens the room's light around its feet: in full in the inner third of
    // the ellipse, nothing at its edge; only near its floor's height (a wall fades out within 120..700 units up), the world's
    // opaque surfaces only - not the characters themselves. Before the lamps' shadows and the added light: they stay as they are
    if (DC_X_CONTACT && sh.dtl.y > 0.0 && sh.csu.w > 0.5 && v_vpt.z > 1.0 && !blend_this && (flags & (F_ACTOR | F_CHAR | F_TWIN)) == 0) {
        const vec3 up = sh.csu.xyz;
        const int nc = int(sh.csu.w + 0.5);
        float lit = 1.0;
        for (int i = 0; i < 8; i++) {
            if (i >= nc) break;
            const vec4 a = sh.cs[2 * i], b = sh.cs[2 * i + 1];
            const vec3 dv = v_vpt - a.xyz;
            const float dh = dot(dv, up);
            const vec2 q = vec2(dot(dv, b.xyz) / a.w, dot(dv, cross(up, b.xyz)) / b.w);
            const float sd = (1.0 - smoothstep(0.3, 1.0, length(q))) * (1.0 - smoothstep(120.0, 700.0, abs(dh)));
            lit *= 1.0 - 0.6 * sh.dtl.y * sd;
        }
        rgb8 *= lit;
    }
#endif
#endif

    // ===== ТЕНЬ ОТ ЛАМПЫ ИГРЫ (18.09.2026) =============================
    // Свет комнаты запечён в вершинах, поэтому лампа ничего не добавляет: она
    // только ОТНИМАЕТ там, где подвижное перекрыло путь до неё. Карта глубины
    // снята из точки лампы по треугольникам персонажа.
    // Ламп может быть несколько: их тени УМНОЖАЮТСЯ, поэтому там, где тени
    // пересекаются, темнее, чем под одной. 27.09 (2): новый путь (spf.x) —
    // тени без зерна, лампы складываются по доле света (см. «ДОЛЯ СВЕТА»).
    float litMoon = 1.0;                  // 25.09 вечер: видна ли отсюда луна (её слой карты) — для лунного света ниже
    float rmul = 1.0;                     // 02.12.2026: the relief in the lamps' share of the room's light (with the shade)
    bool lampRel = false;                 //             it was taken from the lamps (else - from the room's "up", below)
    float ambShare = 1.0;                 //             the share of the room's light no lamp near brings (below - its relief)
    if (DC_F_SHADOW && sh.cfg.x > 0.5) {
        int nL = min(int(sh.cfg.x + 0.5), 4);
        int dbg = int(sh.cfg.w + 0.5);
        vec3 vpt = v_vpt;
        if (vpt.z > 1.0) {
            // угол поворота выборки — от координат пикселя: узор не крутится
            // между кадрами (иначе полутень бы кипела), но кольца не видно
            float ang = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
            vec2 rot = vec2(cos(ang), sin(ang));
            if (dbg == 2) {
                int cov = 0;                       // 0 вне поля ламп, 1 лицом, 2 отвёрнут
                for (int i = 0; i < nL; i++) { int p = shadowProbe(i, vpt, g_nrm); if (p == 1) { cov = 1; break; } if (p == 2) cov = 2; }
                rgb8 = (cov == 1) ? vec3(40.0, 200.0, 40.0)
                     : (cov == 2) ? vec3(200.0, 40.0, 40.0)
                                  : vec3(200.0, 200.0, 40.0);
            } else {
                // ТЕНЬ НА САМОМ ПЕРСОНАЖЕ (18.09 вечер). Модель низкополигональная,
                // нормали здесь берутся из производных, и её собственные грани
                // ловили тень пятнами — игрок: «рандомно полигоны резко затенены».
                // По умолчанию персонаж свою тень не получает (cfg2.x = 0);
                // DC_SHADOW_SELF=1 возвращает её с увеличенным смещением.
                bool actor = (flags & (F_ACTOR | F_CHAR)) != 0;
                float shade = 1.0;
                if (!actor || sh.cfg2.x > 0.5) {
                    float bk = actor ? sh.cfg2.y : 1.0;
                    int mL = (sh.mdir.w > -0.5) ? int(sh.mdir.w + 0.5) : -1;
                    if (sh.spf.x > 0.5) {
                        // 27.09 (2): ДОЛЯ СВЕТА. Тень лампы отнимает только то, что эта лампа сюда приносит. Свет в точке —
                        // общий свет комнаты (spf.y) + лампы рядом (со своей тенью и без неё): тень одной лампы из нескольких
                        // светлее, где заслонены все — темнее всего. Прежде тени умножались, и каждая была тёмной, как одна.
                        const float wr = actor ? 0.5 : sh.sps.y;
                        float Et = sh.spf.y;
                        vec3 Lw = vec3(0.0);      // 05.12.2026: where the lamps' light comes from, by its strength (rlLit)
                        float Ei[4] = float[4](0.0, 0.0, 0.0, 0.0);
                        for (int i = 0; i < nL; i++) {
                            if (i == mL || sh.par[i].x <= 0.0) continue;
                            Ei[i] = lampE(sh.lpos[i].xyz, sh.lpos[i].w, sh.spw[i], vpt, v_nrm, wr);
                            Et += Ei[i];
                            if (rlLit && Ei[i] > 0.0) { const vec3 tl = sh.lpos[i].xyz - vpt; const float dl = length(tl); if (dl > 1e-3) Lw += Ei[i] / dl * tl; }
                        }
                        const int nlo = int(sh.sps.x + 0.5);
                        for (int j = 0; j < 8; j++) {
                            if (j >= nlo) break;
                            const float e = lampE(sh.slp[j].xyz, sh.slp[j].w, sh.slw[j >> 2][j & 3], vpt, v_nrm, wr);
                            Et += e;
                            if (rlLit && e > 0.0) { const vec3 tl = sh.slp[j].xyz - vpt; const float dl = length(tl); if (dl > 1e-3) Lw += e / dl * tl; }
                        }
                        // 02.12.2026: THE LAMPS CUT THE RELIEF into the room's light: it is baked into the vertices, the lamps are
                        // where it came from - a bump turned to them gets more of their share, one turned away less (rlf.y - how
                        // much). Without lamps near the share is the room's general light, and nothing changes.
                        // 05.12.2026 (player: "the quality of the textures gets worse as you come up to them - it is Shadows: off,
                        // and it is gone"): the share was the ratio of the lamps' light with the relief's normal to the light with
                        // the face's (0.55..1.6). A lamp at a slant to the wall - on it or on the ceiling - gives a face little light,
                        // and the ratio swung three times as hard as the relief without Shadows: each edge of the picture embossed
                        // dark and light, as the relief came in close up. Now the lamps light the relief as the room's light does
                        // below (the same formula, the same contrast): from where their light comes, by their share of it
                        if (rlLit) {
                            ambShare = clamp(sh.spf.y / max(Et, 1e-4), 0.0, 1.0);
                            const float lw = length(Lw);
                            if (lw > 1e-6) {
                                const vec3 Ld = Lw / lw;
                                const float gl = clamp(1.0 + 0.6 * sh.rlf.y * (dot(mN, Ld) - dot(v_nrm, Ld)), 0.6, 1.5);
                                rmul = mix(1.0, gl, 1.0 - ambShare);
                            }
                            lampRel = true;
                        }
                        float lost = 0.0;
                        for (int i = 0; i < nL; i++) {
                            if (i == mL) continue;
                            const float share = sh.par[i].x * Ei[i] / max(Et, 1e-4);
                            if (share < 0.003) continue;
                            lost += share * shadowOccPF(i, vpt, bk);
                        }
                        shade = clamp(1.0 - lost, 0.0, 1.0);
                        if (mL >= 0 && mL < nL) {          // луна — как была: свой слабый свет и своя гладкая тень
                            const float li = (sh.mpf.x > 0.5) ? moonLitPF(mL, vpt, g_nrm) : shadowLit(mL, vpt, g_nrm, rot, bk);
                            litMoon = li;
                            shade *= 1.0 - sh.par[mL].x * (1.0 - li);
                        }
                    } else
                    for (int i = 0; i < nL; i++) {
                        float li = (i == mL && sh.mpf.x > 0.5) ? moonLitPF(i, vpt, g_nrm)   // 25.09 ночь: луна без шума
                                                               : shadowLit(i, vpt, g_nrm, rot, bk);
                        if (i == mL) litMoon = li;
                        shade *= 1.0 - sh.par[i].x * (1.0 - li);
                    }
                }
                if (dbg == 7) {
                    // кто помечен как персонаж: зелёный — Регина, красный — прочие
                    if ((flags & F_ACTOR) != 0)      rgb8 = vec3(40.0, 220.0, 40.0);
                    else if ((flags & F_CHAR) != 0)  rgb8 = vec3(230.0, 40.0, 40.0);
                } else if (dbg == 6) {
                    // восстановленная видовая точка: канал = 128 + координата/40
                    rgb8 = clamp(vec3(128.0) + vpt / 40.0, vec3(0.0), vec3(255.0));
                } else if (dbg == 5) {
                    // куда фрагмент попадает в карте (R,G) и стоит ли там кто-то (синий)
                    vec4 lp = sh.vp[0] * vec4(vpt, 1.0);
                    vec3 nd = lp.xyz / max(lp.w, 1e-6);
                    vec2 suv = nd.xy * 0.5 + 0.5;
                    bool inside = suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0;
                    float d = inside ? texture(shadowMap, vec3(suv, 0.0)).r : 1.0;
                    rgb8 = vec3(255.0 * clamp(suv.x, 0.0, 1.0),
                                255.0 * clamp(suv.y, 0.0, 1.0),
                                (d < 0.9999) ? 255.0 : 0.0);
                } else if (dbg == 4) {
                    rgb8 = vec3(255.0 * shade);     // чистый множитель тени
                } else if (dbg == 3) {
                    // сама карта слоя 0 во весь экран: белое — что в неё попало
                    vec2 m = gl_FragCoord.xy / 1080.0;
                    rgb8 = (m.x < 1.0)
                         ? vec3(255.0 * (1.0 - texture(shadowMap, vec3(m, 0.0)).r))
                         : rgb8;
                } else if (dbg == 1) {
                    vec4 lp = sh.vp[0] * vec4(vpt, 1.0);
                    vec3 nd = (lp.w > 0.0) ? lp.xyz / lp.w : vec3(-1.0);
                    vec2 suv = nd.xy * 0.5 + 0.5;
                    float sd0 = (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0)
                              ? texture(shadowMap, vec3(suv, 0.0)).r : 1.0;
                    rgb8 = vec3(255.0 * (1.0 - sd0), 255.0 * clamp(nd.z, 0.0, 1.0), 0.0);
                } else if (texMat(flags, v_info.x) != 7) {
                    rgb8 *= shade * rmul;   // 29.09 поздно: экран светится сам — тень лампы его не гасит; 02.12.2026: рельеф
                }
            }
        } else if (dbg == 2) {
            rgb8 = vec3(40.0, 40.0, 220.0);        // глубины нет — тень сюда лечь не может
        }
    }
    // 02.12.2026: the relief in the room's light no lamp near brings - all of it with shadows off (no lamps known: Steam Deck and
    // the integrated cards turn them off), the share of the general light with them: taken as coming from the room's ceiling
    // (senv - its "up" in the view), else from above the camera on the left, as the items' glint takes it; a bump turned to it
    // lighter, one turned away darker. So the relief shows with any settings, not only by the lamps, the moon and the flashes
    if (rlLit) {
        const vec3 Ld = (sh.senv.w > 0.5) ? sh.senv.xyz : normalize(vec3(-0.35, -0.80, -0.48));
        const float g = clamp(1.0 + 0.6 * sh.rlf.y * (dot(mN, Ld) - dot(v_nrm, Ld)), 0.6, 1.5);
        rgb8 *= mix(1.0, g, lampRel ? ambShare : 1.0);
    }
    // 30.11.2026: the room's light on the texel, its lamps' shadows taken - what SSAO is for (the share at the output)
    const vec3 litBase = rgb8;

    // ===== ЛУННЫЙ СВЕТ (25.09 вечер, игрок: «сделай во всех 13 комнатах слабый директион свет») =====
    // Направленный источник на бесконечности (pt_renderer.c, луна в комнатах с небом): поверхность, обращённая к луне,
    // получает свой цвет × слабый голубоватый свет по нормали из производных; где луну заслонил персонаж (её слой карты
    // теней), света нет — отсюда и лёгкая тень. Только то, у чего есть глубина, и не смешиваемые тексели.
    if (DC_F_SHADOW && sh.mdir.w > -0.5 && sh.cfg.x > 0.5 && v_vpt.z > 1.0 && !blend_this && int(sh.cfg.w + 0.5) == 0) {
        // 27.09 вечер (игрок: «грани четкие видны вблизи - из-за включенных теней наших»): нормаль из производных — плоская
        // нормаль полигона, и на персонаже луна ложилась на каждый полигон своей ровной долей — лицо и руки гранились. Теперь
        // (mcol.w ≥ 0 — DC_MOON_CHR_SMOOTH=1) персонаж берёт среднюю нормаль видимой стороны (половина луча к камере): свет луны
        // на нём ровный и плавно зависит только от того, с какой стороны мы смотрим. mcol.w < 0 — по граням, как было
        // (обтекание = −1 − mcol.w).
        const bool chrL = (flags & (F_ACTOR | F_CHAR)) != 0;
        const bool mSm = sh.mcol.w >= 0.0;
        float mndl = (chrL && mSm) ? 0.5 * dot(-normalize(v_vpt), sh.mdir.xyz) : dot(mN, sh.mdir.xyz);   /* 02.12.2026: рельеф */
        float mwr = mSm ? sh.mcol.w : (-1.0 - sh.mcol.w);
        if (chrL) mwr = max(mwr, 0.5);   // персонажи: грани грубые, свет их обтекает
        float mlam = clamp((mndl + mwr) / (1.0 + mwr), 0.0, 1.0);
        rgb8 = lightAdd(rgb8, alb8 * sh.mcol.rgb * (mlam * litMoon));   // 30.11.2026: soft, not cut at 255
    }

    // ===== ВСПЫШКА ВЫСТРЕЛА / ВЗРЫВА КАК СВЕТ (25.09.2026) =====
    // Точечный источник на кадр-два (pt_renderer.c dc_flash_frame): поверхность получает свой цвет × свет со спадом
    // (1 - d/R)^2 и по нормали из производных — грань, отвёрнутая от вспышки, почти не светится. Складывается ПОСЛЕ тени
    // лампы (это другой источник). Только то, у чего есть глубина (не интерфейс и не текст), и не смешиваемые тексели.
    if (sh.flp.w > 0.0 && v_vpt.z > 1.0 && !blend_this) {
        vec3 toF = sh.flp.xyz - v_vpt;
        float fd = length(toF);
        if (fd < sh.flp.w) {
            // 04.12.2026: the metal's relief at the flash without Materials - made above (fN), no longer here
            float fa = 1.0 - fd / sh.flp.w;
            fa *= fa;
            // 28.09: персонаж (flc.w ≥ 0) — средняя нормаль видимой стороны, как у луны: без граней полигонов
            const bool fChr = (flags & (F_ACTOR | F_CHAR)) != 0, fSm = sh.flc.w >= 0.0;
            float ndl = (fd <= 1e-3) ? 1.0 : (fChr && fSm) ? 0.5 * dot(-normalize(v_vpt), toF / fd)
                                                          : dot(fN, toF / fd);   /* 27.09 вечер: у металла — с рельефом */
            float wr = fSm ? sh.flc.w : (-1.0 - sh.flc.w);
            if (fChr) wr = max(wr, 0.5);   // персонажи: грани грубые, свет их обтекает
            float lam = clamp((ndl + wr) / (1.0 + wr), 0.0, 1.0);
            rgb8 = lightAdd(rgb8, alb8 * sh.flc.rgb * (fa * lam));       // 30.11.2026: soft, not cut at 255
        }
    }

    // ===== СВЕТ ОТ СВЕТЯЩИХСЯ ТЕКСТУР (25.09 поздно, игрок: «от светящихся текстур тоже должен быть эффект — реальный свет,
    // настраиваемый, того цвета, какого текстура») ===== До 8 точечных источников (gpu_vk_raster.cpp gl_lights_build: группы
    // треугольников «светится», цвет самой текстуры): альбедо × цвет × (1 − d/R)² × косинус, как у вспышки. Сама
    // светящаяся текстура своим светом не подсвечивается. Только то, у чего есть глубина, и не смешиваемые тексели.
    {
        const int ngl = int(sh.spare.x + 0.5) + int(sh.spare.w + 0.5);   /* 19.10: и источники 9..16 (glp2/glc2); 28.10: до 32 */
        const bool glowSelf = (flags & F_TEXTURED) != 0 && (flags & F_SUBST) == 0 && ((v_info.x >> 23) & 1) != 0;
        if (DC_F_MATER && ngl > 0 && v_vpt.z > 1.0 && !blend_this && !glowSelf) {
            const bool chr = (flags & (F_ACTOR | F_CHAR)) != 0;
            for (int i = 0; i < 32; i++) {
                if (i >= ngl) break;
                const vec4 gP = glP(i);
                vec3 toL = gP.xyz - v_vpt;
                const float d2 = dot(toL, toL);
                if (d2 >= gP.w * gP.w) continue;           /* 28.10: мимо шара - без корня (ламп до 32) */
                const vec4 gC = glC(i);
                float d = sqrt(d2);
                float fa = 1.0 - d / gP.w;
                fa *= fa;
                // 28.09 (игрок, слот 12: «от дымки света такое же затенение граней, как было от теней»): у персонажа
                // (glc.w ≥ 0) — средняя нормаль видимой стороны (половина луча к камере), как у луны: плоская нормаль
                // полигона гранила руки, спину, волосы. glc.w < 0 — по граням, как было (обтекание −1 − w)
                const bool gSm = gC.w >= 0.0;
                float ndl = (d <= 1e-3) ? 1.0 : (chr && gSm) ? 0.5 * dot(-normalize(v_vpt), toL / d)
                                                              : dot(mN, toL / d);   /* 27.09 вечер: у металла — с рельефом */
                float gw = gSm ? gC.w : (-1.0 - gC.w);
                float wr = chr ? max(gw, 0.5) : gw;
                float lam = clamp((ndl + wr) / (1.0 + wr), 0.0, 1.0);
                rgb8 = lightAdd(rgb8, alb8 * gC.rgb * (fa * lam));       // 30.11.2026: soft, not cut at 255
            }
        }
    }
#ifndef DC_FX_PASS
    // 02.12.2026: THE GLOW MAP OF THE PACK (_e.png): what it holds shines by itself - on top of the light, so no lamp's shadow and
    // no SSAO takes it (it comes after litBase); rlf.z - its strength
    if (eMap >= 0 && sh.rlf.z > 0.0)
        rgb8 = lightAdd(rgb8, textureGrad(repTex[DC_REPI(eMap)], g_ruv, dRx, dRy).rgb * (255.0 * sh.rlf.z));
#endif
#endif   // DC_LEAN

#ifndef DC_FX_PASS
#ifndef DC_LEAN
    // ===== ОТРАЖЕНИЕ НА ПОЛУ (25.09 вечер, игрок: «на кафеле и металле отражались бы лазеры, лампы и Регина») =====
    // Пол из списка «блестит» (бит 21 страницы, выбор в приложении; rfc.w = 2 — любой пол, проверка) берёт картинку
    // прохода отражения в своей точке экрана: персонажи там со своим цветом и альфой 1 (подмешиваются), светящееся —
    // сложением (альфа 0). Только грань, смотрящая вверх, на уровне плоскости пола (± допуск rfc.z) — ступени, столы и стены
    // не зеркалят; к краю допуска и к прямому взгляду сверху отражение слабее.
    // 25.09 ночь (игрок: «сделай настройку понятнее и чтобы указывать мог что есть что») — МАТЕРИАЛ пола, биты 21..22
    // страницы (выбор в приложении): 1 кафель — неярко и чётко, 2 металл — мутно и в цвет самого металла, 3 глянец (мокрый
    // пол) — сильно и почти зеркально. Сила и размытие у каждого свои (rfm0/rfm1). rfc.w = 2 — любой пол как кафель.
    if (DC_F_MATER && sh.rfc.w > 0.5 && v_vpt.z > 1.0 && !blend_this && (flags & (F_ACTOR | F_CHAR)) == 0) {
        // 29.09 поздно: жидкость (кровь) отражает как глянец; бумага, бетон и экран пол не зеркалят
        int mat = texMat(flags, v_info.x);
        mat = (mat == 7) ? 0 : texMatShade(mat);
        if (mat == 0 && sh.rfc.w > 1.5) mat = 1;
        float hgt = abs(dot(v_vpt, sh.rfp.xyz) - sh.rfp.w);
        if (mat != 0 && dot(g_nrm, sh.rfp.xyz) > 0.85 && hgt < sh.rfc.z) {
            float mstr  = (mat == 1) ? sh.rfm0.x : (mat == 2) ? sh.rfm0.z : sh.rfm1.x;
            float mblur = (mat == 1) ? sh.rfm0.y : (mat == 2) ? sh.rfm0.w : sh.rfm1.y;
            vec2 rs = vec2(textureSize(reflTex, 0));
            vec2 ruv = gl_FragCoord.xy * 0.5 / rs;
            if (mat == 2) {                   // 27.09 вечер: шероховатый металл — мутнее, слабее, дрожит по рельефу
                mblur *= 1.0 + 2.5 * mRough;
                mstr *= mShine * (1.0 - 0.5 * mRough);
                ruv += (mN.xy - v_nrm.xy) * (16.0 * sh.mrg.y) / rs;
            }
            vec4 r = texture(reflTex, ruv);
            if (mblur > 0.05) {
                // два шестиугольника (половина и полный радиус, второй повёрнут на 30°) — без «двойников» креста
                vec2 o1 = vec2(mblur * 0.5) / rs, o2 = vec2(mblur) / rs;
                r *= 0.2;
                for (int j = 0; j < 6; j++) {
                    float a = float(j) * 1.0471976;
                    r += texture(reflTex, ruv + vec2(cos(a), sin(a)) * o1) * (0.8 / 12.0)
                       + texture(reflTex, ruv + vec2(cos(a + 0.5235988), sin(a + 0.5235988)) * o2) * (0.8 / 12.0);
                }
            }
            if (mat == 2) {                   // металл: отражение окрашено цветом самого металла
                float mx = max(max(alb8.r, alb8.g), max(alb8.b, 1.0));
                r.rgb *= mix(vec3(1.0), alb8 / mx, clamp(sh.rfm1.z, 0.0, 1.0));
            }
            float cv = clamp(dot(normalize(-v_vpt), sh.rfp.xyz), 0.0, 1.0);
            float k = clamp(mstr * mix(1.0, 0.55, cv) * (1.0 - hgt / sh.rfc.z), 0.0, 1.0);
            rgb8 = min(rgb8 * (1.0 - k * clamp(r.a, 0.0, 1.0)) + r.rgb * 255.0 * k, vec3(255.0));
        }
    }

    // ===== БЛИКИ МАТЕРИАЛОВ (25.09 ночь, игрок, слот 13: «материал металла кажется не работает» — металлом отмечена кодовая
    // панель на стене, а материал давал только отражение на полу) ===== Поверхность с материалом (биты 21..22 страницы) под
    // ЛЮБЫМ углом — стена, предмет, пол — получает блик Блинна-Фонга от ламп игры (spp/spc: таблица ламп комнаты, pt_renderer.c
    // dc_spec_frame) и от света светящихся текстур (glp/glc): металл — широкий блик в свой цвет, кафель — узкий и слабый,
    // глянец — узкий и сильный. Блик идёт вместе с камерой — по нему металл и читается металлом. Только то, у чего есть
    // глубина, не смешиваемые тексели, не персонажи.
    if (DC_F_MATER && sh.spare.y > 0.5 && v_vpt.z > 1.0 && !blend_this && (flags & (F_ACTOR | F_CHAR)) == 0) {
        const int smat = texMatShade(texMat(flags, v_info.x));   // 29.09 поздно: жидкость — глянец, экран — стекло (кафель)
        if (smat != 0) {
            float shin = (smat == 1) ? sh.msp.x : (smat == 2) ? sh.msp.z : sh.msp2.x;
            float kstr = (smat == 1) ? sh.msp.y : (smat == 2) ? sh.msp.w : sh.msp2.y;
            // 27.09 вечер: шероховатый металл — блик шире и мягче (степень ниже), слабее; ржавчина и грязь не блестят;
            // нормаль с рельефом текстуры (у прочих материалов mN = нормаль грани, mShine = 1, mRough = 0)
            const vec3 N = mN;
            if (smat == 2) {
                shin = max(shin * (1.0 - 0.65 * mRough), 2.0);
                kstr *= mShine * (1.0 - 0.3 * mRough);
            }
            vec3 tint = vec3(1.0);
            if (smat == 2) {
                float mx = max(max(alb8.r, alb8.g), max(alb8.b, 1.0));
                tint = mix(vec3(1.0), alb8 / mx, clamp(sh.msp2.z, 0.0, 1.0));
            }
            const vec3 V = normalize(-v_vpt);
            vec3 acc = vec3(0.0);
            const int nsp = int(sh.spare.z + 0.5);
            for (int i = 0; i < 4; i++) {
                if (i >= nsp) break;
                vec3 toL = sh.spp[i].xyz - v_vpt;
                float d = length(toL);
                if (d >= sh.spp[i].w || d < 1e-3) continue;
                vec3 L = toL / d;
                float ndl = dot(N, L);
                if (ndl <= 0.0) continue;
                float s = pow(max(halfDot(N, L, V), 0.0), shin);   // 06.12.2026: no NaN with L = -V
                float fa = 1.0 - d / sh.spp[i].w;
                acc += sh.spc[i].rgb * (s * fa * min(1.0, ndl * 4.0));
            }
            const int ngs = int(sh.spare.x + 0.5) + int(sh.spare.w + 0.5);   /* 19.10: и источники 9..16; 28.10: до 32 */
            if (sh.msp2.w > 0.0) {
                for (int i = 0; i < 32; i++) {
                    if (i >= ngs) break;
                    const vec4 gP = glP(i);
                    vec3 toL = gP.xyz - v_vpt;
                    const float d2 = dot(toL, toL);
                    if (d2 >= gP.w * gP.w || d2 < 1e-6) continue;
                    const vec3 gCol = glC(i).rgb;
                    float d = sqrt(d2);
                    vec3 L = toL / d;
                    float ndl = dot(N, L);
                    if (ndl <= 0.0) continue;
                    float s = pow(max(halfDot(N, L, V), 0.0), shin);   // 06.12.2026: no NaN with L = -V
                    float fa = 1.0 - d / gP.w;
                    acc += gCol * (s * fa * fa * min(1.0, ndl * 4.0) * sh.msp2.w);
                }
            }
            // отблеск окружения: отражённый луч смотрит к потолку (светлая комната, лампы) — светлее, к полу — нет; под
            // скользящим углом сильнее (Френель). Лампа видна в блике редко (честный блик — только при удачном угле), а по
            // этому отсвету, гуляющему при движении камеры, металл и читается металлом.
            // 25.09 ночь (3), игрок (слот 1, ST10C, стеллажи «металл»): «металл пересвечивает текстуры — сделай его более
            // реалистичным и чтобы не пересвечивал». Было: прибавка до 96 уровней под скользящим углом — поднимала чёрное
            // (22 -> 50) и выбеливала светлое, узор пропадал. Теперь МЕТАЛЛ отражает окружение СВОИМ цветом — усилением
            // собственного цвета (у металла отражение и есть его цвет): немного всегда, сильнее, когда отражённый луч смотрит к
            // потолку, и под скользящим углом; усиление «экраном» — чёрное остаётся чёрным, светлое почти не трогается. Прибавки
            // (блики ламп, отблеск кафеля и глянца) тоже «экраном»: чем светлее тексель, тем меньше прибавка — до белого не
            // доходит. msp3.w > 0.5 — прежняя формула (DC_SPEC_OLD=1).
            const bool oldSpec = sh.msp3.w > 0.5;
            float env = 0.0, envMul = 1.0;
            if (sh.senv.w > 0.5) {
                const vec3 Rr = reflect(-V, N);
                const float h = clamp(dot(Rr, sh.senv.xyz), -1.0, 1.0);          // +1 — отражается потолок, -1 — пол
                float kenv = (smat == 1) ? sh.msp3.x : (smat == 2) ? sh.msp3.y : sh.msp3.z;
                if (smat == 2) kenv *= mShine * (1.0 - 0.3 * mRough);          // 27.09 вечер: ржавчина/грязь, шероховатость
                if (smat == 2 && !oldSpec) {
                    // металл светлеет своим цветом: немного всегда (шероховатый металл ловит свет комнаты под любым углом),
                    // сильнее, когда отражает потолок, и под скользящим углом; «экран» ниже — светлое почти не трогается
                    const float fres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
                    if (sh.rfm1.w > 0.5) {
                        // 27.09 (игрок: «металл допустим слишком светлым становится. Исправь материал»): постоянная доля
                        // (+24% всегда) поднимала весь металл — стеллажи ST10C светлели целиком, тёмное на 45%. Теперь металл
                        // светлеет только там, где отражённый луч смотрит к потолку (верх полок, пол под углом), и немного
                        // под скользящим углом; вертикальный металл при камере сверху отражает пол — остаётся своим цветом
                        envMul = 1.0 + kenv * (0.35 * smoothstep(0.0, 0.9, h) + 0.15 * fres);
                    } else {
                        envMul = 1.0 + kenv * (0.3 + 0.5 * smoothstep(-0.4, 0.9, h) + 0.2 * fres);
                    }
                } else {
                    const float upk = h * 0.5 + 0.5;
                    const float fres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
                    env = kenv * (0.25 + 0.75 * fres) * (0.6 + 0.4 * upk) * 120.0;
                }
            }
            const vec3 add = tint * (acc * (kstr * 255.0) + vec3(env));
            if (oldSpec) {
                rgb8 = min(rgb8 + add, vec3(255.0));
            } else {
                vec3 c = min(rgb8, vec3(255.0));
                c = (envMul >= 1.0) ? c + c * (envMul - 1.0) * (1.0 - c / 255.0) : c * envMul;
                rgb8 = clamp(c + min(add, vec3(255.0)) * (1.0 - c / 255.0), vec3(0.0), vec3(255.0));
            }
        }
    }

#endif   // DC_LEAN
    // ===== БЛЕСК ПРЕДМЕТОВ (12.10.2026, игрок: «оверлей поверх предметов, который раз в 5 секунд волной их выделяет, добавляет
    // немножко свечения, поблескивание, как в Resident Evil, чтобы предмет было легче найти»; GAME -> Item Highlight) =====
    // Предметы (секции таблицы типа 2), которые рисует наш обход комнаты, несут в v_glint место точки вдоль диагонали предмета
    // в виде камеры (1 — левый верхний край, 2 — правый нижний; pt_renderer.c rl_glint_*); раз в период по ним проходит полоса
    // света (glint.y — где она, glint.w — полуширина) и общий лёгкий отсвет (glint.z). Сложение «экраном»: светлое не выбеливается.
    if (sh.glint.x > 0.0 && v_glint > 0.5) {
        const float gd = (v_glint - 1.0 - sh.glint.y) / max(sh.glint.w, 1e-3);
        const float gk = sh.glint.x * (exp(-gd * gd) + 0.22 * sh.glint.z);
        const vec3 gc = min(rgb8, vec3(255.0));
        rgb8 = clamp(gc + vec3(255.0, 244.0, 214.0) * gk * (1.0 - 0.6 * gc / 255.0), vec3(0.0), vec3(255.0));
    }

    // ===== ПОДСВЕТКА ТЕКСТУРЫ ИЗ ПРИЛОЖЕНИЯ (29.09 поздно, игрок: «если выделить текстуру в редакторе — отдельным
    // инструментом, именно для пометки, — она будет дебагом мигать. Не ярко, просто чтобы видно было») ===== Бит 19 страницы
    // (gpu.c dc_tex_class, список dc_highlight_user.cfg — его пишет приложение, инструмент «Найти в игре»): мягкое мигание
    // тёплым цветом 1.2 Гц. rfc.x — время (с), rfc.y — сила (DC_HL_TEX, 0 — выкл). У 15-битных страниц биты 9..20 — глиф
    // шрифта, у рабицы (F_SUBST) — окно: им нет.
#ifndef DC_LEAN
    if (sh.rfc.y > 0.0 && (flags & F_TEXTURED) != 0 && (flags & F_SUBST) == 0 && ((v_info.x >> 19) & 1) != 0 &&
        ((v_info.x >> 7) & 3) != 2) {
        const float pulse = 0.5 + 0.5 * sin(sh.rfc.x * 7.5398);
        rgb8 = mix(rgb8, vec3(255.0, 222.0, 110.0), clamp(sh.rfc.y, 0.0, 1.0) * pulse);
    }
#endif

    // ===== СТЕКЛО (01.10 вечер, игрок, слот 26, ST507: «сделай нормальное стекло. Сейчас эти два элемента будто просто поверх
    // рисуются») ===== Капсула и пробирка в отсеках у игры — непрозрачный синий цилиндр и плоская «средняя» полупрозрачность
    // PS1, которая не зависит ни от угла, ни от света. Свой проход (конвейер 11, params.x = 2, флаг F_GLASS, после всего
    // непрозрачного, с проверкой глубины): прозрачность по Френелю — по центру видно то, что за стеклом, к краям плотнее;
    // цвет — тон текстуры с освещением сцены, блик ключевого света сверху-слева, отсвет окружения на скользящих углах; красные
    // метки капсулы почти непрозрачны. Выход — предумноженная альфа (смешивание S + D·(1 − α)).
    if (pass_blend == 2 && (flags & F_GLASS) != 0) {
        const vec3 tint = clamp(rgb8 / 255.0, 0.0, 1.0);
        const vec3 gN = v_nrm;
        const vec3 gV = (length(v_vpt) > 1e-3) ? normalize(-v_vpt) : vec3(0.0, 0.0, -1.0);
        const float ndv = clamp(abs(dot(gN, gV)), 0.0, 1.0);
        const float fres = pow(1.0 - ndv, 3.0);
        const vec3 al = clamp(alb8 / 255.0, 0.0, 1.0);           // метка — по цвету самой текстуры (материал листа его не трогает)
        const float mx = max(al.r, max(al.g, al.b)), mn = min(al.r, min(al.g, al.b));
        const float label = smoothstep(0.16, 0.34, mx - mn) * step(max(al.g, al.b) * 1.4, al.r);   // красные метки
        float ga = clamp(0.22 + 0.62 * fres, 0.0, 0.88);
        ga = max(ga, 0.92 * label);
        const vec3 gL = normalize(vec3(-0.45, -0.75, -0.48));   // вид: x вправо, y вниз, z вперёд — свет слева сверху, от камеры
        const float spec = pow(max(dot(gN, normalize(gL + gV)), 0.0), 32.0) * 0.55;   // грани плоские: блик мягкий, без белых квадратов
        const vec3 gR = reflect(-gV, gN);
        const float sky = clamp(-gR.y * 0.5 + 0.5, 0.0, 1.0);   // отражённый луч к потолку — светлее
        const vec3 env = mix(vec3(0.05, 0.06, 0.08), vec3(0.62, 0.68, 0.74), sky) * (0.25 + 0.75 * fres);
        const vec3 body = tint * (0.70 + 0.55 * fres);
        const vec3 gc = body * ga + env * 0.45 * (1.0 - label) + vec3(spec) * (1.0 - 0.6 * label);
        const bool gcOk = !notFinite(gc);                       // 06.12.2026: no black dot on the glass (finite8)
        out_color = vec4(clamp(gcOk ? gc : tint, 0.0, 1.0), clamp(ga, 0.0, 1.0));
        return;
    }
#endif

#if !defined(DC_FX_PASS) && !defined(DC_LEAN)
    // 03.12.2026: THE RIM LIGHT OF CHARACTERS (gfx.rim - sh.dtl.z; player: point 2, "Regina and the creatures do not sink into
    // dark rooms"). Along the silhouette - where the surface turns away from the camera - the character's own colours light up
    // a little, in the room's light around it mixed with a cool moonlike one (so it shows in the dark too). The game's
    // characters have flat faces; the normal is the face's blended with the direction from the character's vertical axis
    // (cs_build: the middle of its feet + the room's up), so the rim runs smoothly along the body, not face by face
    if (DC_X_RIM && sh.dtl.z > 0.0 && v_vpt.z > 1.0 && !blend_this && (flags & (F_ACTOR | F_CHAR)) != 0 && (flags & F_TWIN) == 0) {
        vec3 nAx = vec3(0.0);
        if (sh.csu.w > 0.5) {
            const vec3 up = sh.csu.xyz;
            const int nc = int(sh.csu.w + 0.5);
            float best = 1e30;
            for (int i = 0; i < 8; i++) {
                if (i >= nc) break;
                vec3 dv = v_vpt - sh.cs[2 * i].xyz;
                dv -= up * dot(dv, up);
                const float dd = dot(dv, dv);
                if (dd < best) { best = dd; nAx = dv; }
            }
            nAx = (best < 4.0e6 && best > 1.0) ? nAx * inversesqrt(best) : vec3(0.0);   // the nearest within 2000 units
        }
        const vec3 N = normalize(v_nrm + 1.8 * nAx);
        const float f = pow(1.0 - clamp(abs(dot(N, normalize(-v_vpt))), 0.0, 1.0), 3.0);
        const vec3 col = mix(vec3(0.60, 0.66, 0.78), clamp(g_col / 128.0, vec3(0.0), vec3(2.0)), 0.5);
        rgb8 = lightAdd(rgb8, alb8 * col * (1.6 * sh.dtl.z * f));
    }
    // 03.12.2026: THE DEPTH HAZE (gfx.depthfog - sh.dtl.w; player: point 4, aerial perspective): far 3D surfaces go a little
    // into the room's own light (sh.atm: its colour from the frame's vertex light, where it starts) - the room gets depth.
    // From atm.w on, up to 55 % x strength far away. Half-transparent: additive and subtractive ones fade out (they add or
    // take less), the half-and-half ones go to the haze's colour like the rest
    if (DC_X_FOG && sh.dtl.w > 0.0 && v_vpt.z > 1.0 && (flags & F_TWIN) == 0) {
        const float fz = sh.dtl.w * 0.55 * (1.0 - exp(-max(length(v_vpt) - sh.atm.w, 0.0) / 22000.0));
        const int abr = (v_info.x >> 5) & 3;
        if (blend_this && abr != 0) rgb8 *= 1.0 - fz;
        else rgb8 = mix(rgb8, sh.atm.xyz, fz);
    }
    // 30.11.2026: SSAO DARKENS THE ROOM'S LIGHT, NOT THE LIGHT ADDED ON TOP (params.w bit 1048576, DC_AO_LIT=0 - all of the
    // pixel, as before). The moon, flashes, light of the glowing textures, highlights and reflections went dark in corners
    // with the rest. The share of the room's light in the pixel goes into the mask's share (aoMaskOut); dc_ssao_comp takes
    // mix(1, ao, share) - so the pixel becomes room light x ao + the added light. At least 0.02: the mask 0.5 + 0.5 x share
    // stays clear of 0.5, the border between 3D and the flat interface (dc_ssao_z: m >= 0.5)
    if ((int(pc.params.w + 0.5) & 1048576) != 0) {
        const vec3 LWa = vec3(0.299, 0.587, 0.114);
        g_aoCell *= clamp(dot(litBase, LWa) / max(dot(rgb8, LWa), 1e-3), 0.02, 1.0);
    }
#endif
    rgb8 = finite8(rgb8, alb8, flags);         // 06.12.2026: no black dots (the target turns a NaN into black)
    if (notFinite1(g_aoCell)) g_aoCell = 1.0;               // and the mask's share: a NaN there hid the pixel from SSAO
    if ((int(pc.params.w + 0.5) & 1) != 0) {
        // true colour: full 8-bit output, no 5-bit quantization
#ifndef DC_FX_PASS
        // 30.11.2026: dither (dither8) - on what has depth and went through the light; not on copies of VRAM and raw texels
        if ((int(pc.params.w + 0.5) & 512) != 0 && v_vpt.z > 1.0 && (flags & (F_TWIN | F_RAW)) == 0)
            rgb8 = clamp(rgb8 + vec3(dither8(gl_FragCoord.xy)), vec3(0.0), vec3(255.0));
#endif
        out_color = vec4(rgb8 / 255.0, aoMaskOut());
    } else {
        // 5-bit truncation like the CPU path, back to normalized
        vec3 c5 = floor(rgb8 / 8.0);
        out_color = vec4(c5 / 31.0, aoMaskOut());
    }
}
