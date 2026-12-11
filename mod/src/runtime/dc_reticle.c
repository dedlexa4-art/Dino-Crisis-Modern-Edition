/* dc_reticle.c — перекрестие средствами SDL, без Dear ImGui.
 *
 * Раньше прицел рисовался в foreground-список ImGui. Это тянуло чужую
 * библиотеку в релизную сборку ради единственной картинки, при том что
 * отладочные окна (F2/F8/F9) в релизе не нужны вовсе. Здесь та же геометрия
 * выложена на SDL_RenderGeometry — тем же способом, каким её рисовал сам
 * ImGui, так что вид не меняется.
 *
 * Логика не тронута: форма выбирается по оружию, прицел расходится и сходится
 * по кривой сведения, на цели краснеет и утолщается. Числа и коэффициенты
 * перенесены как есть — это подгонка игрока, а не свободные параметры.
 *
 * Координаты — в логическом пространстве рендерера (854x480 в широком кадре).
 * ImGui-версии приходилось знать про несовпадение своего 640x480 с этим
 * пространством; здесь такой поправки не нужно, центр берётся из самого
 * рендерера.
 */

#include <SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dc_reticle.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ── примитивы ────────────────────────────────────────────────────────────
 * SDL не умеет ни толстых линий, ни заливок по дуге, поэтому и то и другое
 * собирается из треугольников — ровно как это делает ImGui внутри себя. */

typedef struct { SDL_Color c; } RetCol;

static void tri_push(SDL_Vertex *v, int *n, float x, float y, SDL_Color c)
{
    v[*n].position.x = x; v[*n].position.y = y;
    v[*n].color = c;
    v[*n].tex_coord.x = 0.f; v[*n].tex_coord.y = 0.f;
    (*n)++;
}

/* Отрезок толщиной th: четырёхугольник из двух треугольников. */
static void ret_line(SDL_Renderer *r, float x0, float y0, float x1, float y1,
                     float th, SDL_Color c)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.0001f) return;
    float nx = -dy / len * th * 0.5f, ny = dx / len * th * 0.5f;
    SDL_Vertex v[6]; int n = 0;
    tri_push(v, &n, x0 + nx, y0 + ny, c);
    tri_push(v, &n, x1 + nx, y1 + ny, c);
    tri_push(v, &n, x1 - nx, y1 - ny, c);
    tri_push(v, &n, x0 + nx, y0 + ny, c);
    tri_push(v, &n, x1 - nx, y1 - ny, c);
    tri_push(v, &n, x0 - nx, y0 - ny, c);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

/* Залитый круг: веер треугольников. */
static void ret_disc(SDL_Renderer *r, float cx, float cy, float rad, int seg, SDL_Color c)
{
    if (seg < 6) seg = 6;
    if (seg > 32) seg = 32;
    SDL_Vertex v[32 * 3]; int n = 0;
    for (int i = 0; i < seg; i++) {
        float a0 = (float)(2.0 * M_PI) * (float)i / (float)seg;
        float a1 = (float)(2.0 * M_PI) * (float)(i + 1) / (float)seg;
        tri_push(v, &n, cx, cy, c);
        tri_push(v, &n, cx + cosf(a0) * rad, cy + sinf(a0) * rad, c);
        tri_push(v, &n, cx + cosf(a1) * rad, cy + sinf(a1) * rad, c);
    }
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

/* Дуга толщиной th от a0 до a1: ломаная из отрезков, как PathArcTo+PathStroke. */
static void ret_arc(SDL_Renderer *r, float cx, float cy, float rad,
                    float a0, float a1, int seg, float th, SDL_Color c)
{
    if (seg < 2) seg = 2;
    float px = cx + cosf(a0) * rad, py = cy + sinf(a0) * rad;
    for (int i = 1; i <= seg; i++) {
        float a = a0 + (a1 - a0) * (float)i / (float)seg;
        float x = cx + cosf(a) * rad, y = cy + sinf(a) * rad;
        ret_line(r, px, py, x, y, th, c);
        px = x; py = y;
    }
}

/* ── сама отрисовка ─────────────────────────────────────────────────────── */

void dc_reticle_draw(SDL_Renderer *r, const DcReticle *o)
{
    if (!r || !o) return;

    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw <= 0 || lh <= 0) SDL_GetRendererOutputSize(r, &lw, &lh);
    if (lw <= 0 || lh <= 0) return;
    const float cx = (float)lw * 0.5f, cy = (float)lh * 0.5f;

    SDL_BlendMode old_blend;
    SDL_GetRenderDrawBlendMode(r, &old_blend);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    SDL_Color col;
    if (o->red) { col.r = 255; col.g = 70;  col.b = 60;  col.a = o->locked ? 245 : 200; }
    else        { col.r = 235; col.g = 235; col.b = 235; col.a = o->locked ? 210 : 120; }

    const float rs   = o->size;
    const float open = o->open;
    const float tb   = o->on_target ? 0.5f : 0.0f;

    switch (o->shape) {
    case DC_RET_DOT:
        ret_disc(r, cx, cy, 1.6f, 20, col);
        break;

    case DC_RET_ARCS: {
        /* ДРОБОВИК: две встречные дуги «( )». Не сходится — урон дробовика
         * зависит от дистанции, а не от сведения, и анимация обещала бы
         * механику, которой в игре нет. Припаркована на половине хода, размах
         * колебания — пятая часть радиуса. */
        float R  = (rs * 1.55f + o->sg_park * rs * 2.60f) * (1.0f + o->sg_anim * (1.0f - o->focus_raw));
        float ha = 0.45f, th = 1.4f + tb;
        ret_arc(r, cx, cy, R, (float)M_PI - ha, (float)M_PI + ha, 12, th, col);
        ret_arc(r, cx, cy, R, -ha, ha, 12, th, col);
        break;
    }

    case DC_RET_RING: {
        /* ГРАНАТОМЁТ: четыре диагональных штриха и ничего больше — читается
         * как площадь, а не точка, и не закрывает цель. */
        float R = rs * 1.15f + open * rs * 1.60f;
        float ti = R, lt = rs * 0.70f, tht = 1.2f + tb;
        for (int k = 0; k < 4; k++) {
            float a = 0.78539816f + (float)k * 1.57079633f;
            float ax = cosf(a), ay = sinf(a);
            ret_line(r, cx + ax * ti, cy + ay * ti,
                        cx + ax * (ti + lt), cy + ay * (ti + lt), tht, col);
        }
        break;
    }

    case DC_RET_DART: {
        /* ТРАНКВИЛИЗАТОР: три штриха, нижнего нет — намеренно несимметричная
         * метка, чтобы не спутать с картечью. */
        float g = rs * 0.50f + open * rs * 1.40f;
        float lt = rs * 0.90f, ls = rs * 0.60f, th = 1.0f + tb;
        ret_line(r, cx, cy - g - lt, cx, cy - g, th, col);
        ret_line(r, cx - g - ls, cy, cx - g, cy, th, col);
        ret_line(r, cx + g, cy, cx + g + ls, cy, th, col);
        break;
    }

    default: {
        /* ПИСТОЛЕТ и всё неопознанное: крест из четырёх штрихов. */
        float g = rs * 0.55f + open * rs * 1.9f;
        float l = rs * 0.75f, th = 1.0f + tb;
        ret_line(r, cx - g - l, cy, cx - g, cy, th, col);
        ret_line(r, cx + g, cy, cx + g + l, cy, th, col);
        ret_line(r, cx, cy - g - l, cx, cy - g, th, col);
        ret_line(r, cx, cy + g, cx, cy + g + l, th, col);
        break;
    }
    }

    SDL_SetRenderDrawBlendMode(r, old_blend);
}

/* ── сообщения (квиксейвы): прежний шрифт, размер и место как в деве ───────
 * 13.10.2026 вечер, игрок: «верни старый шрифт, только размеры и положение
 * сделай такие же, как в деве». Шрифт прежний - системный Bahnschrift (нет его,
 * тогда Segoe UI, затем Arial: тот же поиск, что у слоя интерфейса в dc_font.c).
 * Он читается из папки шрифтов Windows и с модом не раздаётся, поэтому в
 * THIRD-PARTY.txt его нет. Размер и место - как в деве: там сообщения (dc_osd)
 * рисует Dear ImGui шрифтом по умолчанию 13 px в логическом пространстве
 * рендерера, последними в кадре, от x = 10 с шагом строк 17; заглавные у него
 * высотой 8 px, базовая линия на 11 ниже верха строки. Здесь заглавная H того
 * же роста на той же линии, в том же пространстве и в тот же момент кадра;
 * тень, цвет и угасание те же (main.cpp, правка release_edits.py). Знаки
 * растеризуются в пикселях экрана (на 1080p заглавная 18 px) и встают на целые
 * пиксели, поэтому растяжка холста их не мылит. Прежний вывод релиза - наш слой
 * 4:3 крупным кеглем с обводкой: крупнее, а в 16:9 сдвинут к центру кадра. */

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../deps/stb/stb_truetype.h"   /* stb_truetype v1.26, public domain: своя статическая копия, как в dc_font.c */

#define OSD_CAP   8.0f     /* рост заглавных в деве: H с 3 по 11 px от верха строки */
#define OSD_BASE 11.0f     /* базовая линия ниже верха строки */
#define OSD_N    95        /* знаки 32..126 */
#define OSD_ROW  2048      /* ширина атласа, дальше - следующий ряд */

static stbtt_fontinfo  s_osd_fi;            /* файл шрифта в памяти живёт до конца игры: s_osd_fi указывает в него */
static int             s_osd_font;          /* 0 - не искали, 1 - есть, -1 - нет ни одного */
static float           s_osd_capu;          /* рост заглавной H в единицах шрифта */

static int osd_font(void)
{
    static const char *const names[] = { "bahnschrift.ttf", "segoeui.ttf", "arial.ttf" };
    char win[260] = "C:/Windows";
    if (s_osd_font) return s_osd_font > 0;
    s_osd_font = -1;
    { const char *e = SDL_getenv("WINDIR"); if (e && *e) SDL_strlcpy(win, e, sizeof win); }   /* сразу к себе: буфер SDL общий */
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        char path[512];
        SDL_snprintf(path, sizeof path, "%s/Fonts/%s", win, names[i]);
        SDL_RWops *rw = SDL_RWFromFile(path, "rb");
        if (!rw) continue;
        const Sint64 n = SDL_RWsize(rw);
        unsigned char *buf = (n > 0 && n < ((Sint64)64 << 20)) ? (unsigned char *)malloc((size_t)n) : NULL;
        const size_t got = buf ? SDL_RWread(rw, buf, 1, (size_t)n) : 0;
        SDL_RWclose(rw);
        const int off = (buf && got == (size_t)n) ? stbtt_GetFontOffsetForIndex(buf, 0) : -1;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (off >= 0 && stbtt_InitFont(&s_osd_fi, buf, off) &&
            stbtt_GetCodepointBox(&s_osd_fi, 'H', &x0, &y0, &x1, &y1) && y1 > 0) {
            s_osd_capu = (float)y1; s_osd_font = 1;
            return 1;
        }
        free(buf);
    }
    return 0;
}

typedef struct { int ax, ay, x0, y0, w, h; float adv; } OsdGlyph;   /* x0, y0, w, h - пиксели экрана от пера и базовой линии */
/* 09.12.2026: an atlas of the signs for one height of the capitals - the toasts' (OSD_CAP) and the ammo counter's (HUD_CAP) */
#define HUD_CAP 10.0f      /* the ammo counter's capitals, logical pixels */
typedef struct {
    float         cap;                      /* рост заглавных, логические пиксели */
    OsdGlyph      g[OSD_N];
    SDL_Texture  *tex;
    SDL_Renderer *texr;
    float         k;                        /* под какой масштаб собран атлас */
    int           aw, ah;
} OsdAtlas;
static OsdAtlas s_osd_at = { .cap = OSD_CAP };
static OsdAtlas s_hud_at = { .cap = HUD_CAP };

/* Пикселей экрана в логическом пикселе - как SDL раскладывает логический холст по окну. */
static float osd_scale(SDL_Renderer *r)
{
    int ow = 0, oh = 0, lw = 0, lh = 0;
    float k = 1.0f;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw > 0 && lh > 0 && SDL_GetRendererOutputSize(r, &ow, &oh) == 0 && ow > 0 && oh > 0) {
        const float kx = (float)ow / (float)lw, ky = (float)oh / (float)lh;
        k = kx < ky ? kx : ky;
    } else {
        float sx = 1.0f, sy = 1.0f;
        SDL_RenderGetScale(r, &sx, &sy);
        if (sy > 0.0f) k = sy;
    }
    return k < 0.5f ? 0.5f : (k > 12.0f ? 12.0f : k);
}

/* Атлас знаков 32..126 в пикселях экрана: белый, альфа - покрытие; пересобирается при смене масштаба окна. */
static int atl_ready(OsdAtlas *a, SDL_Renderer *r, float k)
{
    if (a->tex && a->texr == r && fabsf(a->k - k) < 0.001f) return 1;
    if (a->tex) { SDL_DestroyTexture(a->tex); a->tex = NULL; }
    if (!osd_font()) return 0;
    const float sl = a->cap / s_osd_capu, sp = sl * k;      /* единицы шрифта -> логические пиксели, -> пиксели экрана */
    int W = 1, cx = 1, cy = 1, rowh = 0;                      /* знаки через пиксель, с пикселем по краям */
    for (int i = 0; i < OSD_N; i++) {
        OsdGlyph *g = &a->g[i];
        int adv = 0, lsb = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetCodepointHMetrics(&s_osd_fi, 32 + i, &adv, &lsb);
        stbtt_GetCodepointBitmapBox(&s_osd_fi, 32 + i, sp, sp, &x0, &y0, &x1, &y1);
        g->adv = (float)adv * sl; g->x0 = x0; g->y0 = y0; g->w = x1 - x0; g->h = y1 - y0; g->ax = g->ay = 0;
        if (g->w <= 0 || g->h <= 0) { g->w = g->h = 0; continue; }
        if (cx + g->w + 1 > OSD_ROW) { cx = 1; cy += rowh + 1; rowh = 0; }
        g->ax = cx; g->ay = cy;
        cx += g->w + 1;
        if (cx > W) W = cx;
        if (g->h > rowh) rowh = g->h;
    }
    const int H = cy + rowh + 1;
    unsigned char *cov = (unsigned char *)calloc((size_t)W * (size_t)H, 1);
    Uint32 *px = (Uint32 *)malloc((size_t)W * (size_t)H * sizeof(Uint32));
    if (!cov || !px) { free(cov); free(px); return 0; }
    for (int i = 0; i < OSD_N; i++)
        if (a->g[i].w > 0)
            stbtt_MakeCodepointBitmap(&s_osd_fi, cov + (size_t)a->g[i].ay * (size_t)W + (size_t)a->g[i].ax,
                                      a->g[i].w, a->g[i].h, W, sp, sp, 32 + i);
    for (size_t j = 0; j < (size_t)W * (size_t)H; j++)
        px[j] = ((Uint32)cov[j] << 24) | 0x00FFFFFFu;          /* ABGR8888: белый, альфа - покрытие знака */
    a->tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, W, H);
    if (a->tex) {
        SDL_UpdateTexture(a->tex, NULL, px, W * (int)sizeof(Uint32));
        SDL_SetTextureBlendMode(a->tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(a->tex, SDL_ScaleModeLinear);
        a->texr = r; a->k = k; a->aw = W; a->ah = H;
    }
    free(cov); free(px);
    return a->tex != NULL;
}

/* Строка от пера x на базовой линии base_l (логические пиксели); каждый знак - на целых пикселях экрана. */
static void atl_text(SDL_Renderer *r, const OsdAtlas *a, float k, float x, float base_l, const char *s, SDL_Color c)
{
    const float iw = 1.0f / (float)a->aw, ih = 1.0f / (float)a->ah, ik = 1.0f / k;
    const float base = floorf(base_l * k + 0.5f);                    /* базовая линия - на целом пикселе экрана */
    float pen = floorf(x);                                           /* перо от целого x, как у ImGui */
    SDL_Vertex v[6 * 64]; int n = 0;
    for (; *s; s++) {
        unsigned ch = (unsigned char)*s;
        if (ch == '\n' || ch == '\r') continue;
        if (ch < 32 || ch > 126) ch = '?';
        const OsdGlyph *g = &a->g[ch - 32];
        if (g->w > 0) {
            const float px0 = floorf(pen * k + 0.5f) + (float)g->x0, py0 = base + (float)g->y0;   /* знак - на целых пикселях */
            const float x1 = px0 * ik, y1 = py0 * ik, x2 = (px0 + (float)g->w) * ik, y2 = (py0 + (float)g->h) * ik;
            const float u1 = (float)g->ax * iw, v1 = (float)g->ay * ih;
            const float u2 = (float)(g->ax + g->w) * iw, v2 = (float)(g->ay + g->h) * ih;
            const float qx[6] = { x1, x2, x2, x1, x2, x1 }, qy[6] = { y1, y1, y2, y1, y2, y2 };
            const float qu[6] = { u1, u2, u2, u1, u2, u1 }, qv[6] = { v1, v1, v2, v1, v2, v2 };
            for (int q = 0; q < 6; q++) {
                v[n].position.x = qx[q]; v[n].position.y = qy[q];
                v[n].color = c;
                v[n].tex_coord.x = qu[q]; v[n].tex_coord.y = qv[q];
                n++;
            }
            if (n >= 6 * 64) { SDL_RenderGeometry(r, a->tex, v, n, NULL, 0); n = 0; }
        }
        pen += g->adv;
    }
    if (n) SDL_RenderGeometry(r, a->tex, v, n, NULL, 0);
}

/* Ширина строки в логических пикселях - сумма продвижений пера. */
static float atl_width(const OsdAtlas *a, const char *s)
{
    float w = 0.0f;
    for (; *s; s++) {
        unsigned ch = (unsigned char)*s;
        if (ch == '\n' || ch == '\r') continue;
        if (ch < 32 || ch > 126) ch = '?';
        w += a->g[ch - 32].adv;
    }
    return w;
}

void dc_osd_text(SDL_Renderer *r, float x, float y, const char *s, int cr, int cg, int cb, int ca)
{
    if (!r || !s || !*s || ca <= 0) return;
    const float k = osd_scale(r);
    if (!atl_ready(&s_osd_at, r, k)) return;
    if (ca > 255) ca = 255;
    SDL_Color c; c.r = (Uint8)cr; c.g = (Uint8)cg; c.b = (Uint8)cb; c.a = (Uint8)ca;
    atl_text(r, &s_osd_at, k, x, floorf(y) + OSD_BASE, s, c);
}

/* ── 09.12.2026: THE AMMO COUNTER, THE HEALTH RING, THE CRITICAL SHOT (player: "do the combat and shooting first") ──────
 * main.cpp dc_hud_frame decides what to show; here it is drawn, in the logical space of the renderer like the crosshair.
 *  * The counter: the rounds in her weapon to the right of the crosshair and a little below it, past the reach of its widest
 *    spread, in the toasts' font a size bigger (HUD_CAP; no font - seven segments), with a shadow; white, amber when few are
 *    left, red when it is empty. After the shotgun's number - its load: three pellets (buckshot), one heavy round (slug), a
 *    dart with one, two or three ticks (S, M, L), a green dart (poison). It fades in as the weapon comes up (0.12 s) and out
 *    when it goes down (0.35 s).
 *  * The ring: in the bottom right corner, her share of health clockwise from the top - green, turning amber towards 40 %
 *    and red towards 20 %. After a blow the ring swells a little, the part the blow took stays white for a moment and melts
 *    away; healing fills it in half a second with a white glow. Three seconds, then it fades. Soft edges: the band's colour
 *    falls to nothing over a fraction of a pixel on each side, so it is not jagged.
 *  * The critical shot: four gold strokes fly out from the crosshair with a gold ring, for 0.45 s. */
double dc_hud_now(void)
{
    return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
}

float dc_hud_ammo_alpha(const DcHud *h, double now)
{
    if (!h || h->aim_t <= 0.0) return 0.0f;
    const float t = (float)(now - h->aim_t);
    if (t <= 0.0f) return h->aim_a0;
    if (h->aim) {
        const float u = t / 0.12f;
        return u >= 1.0f ? 1.0f : h->aim_a0 + (1.0f - h->aim_a0) * u;
    }
    const float u = t / 0.35f;
    return u >= 1.0f ? 0.0f : h->aim_a0 * (1.0f - u);
}

/* A band of a ring from a0 to a1 (radians, clockwise on the screen), th thick, with soft edges: four circles of vertices -
 * the inner edge, the band, the outer edge - the outer two transparent, so the colour fades over fe pixels. One call, no
 * overlaps (a translucent colour stays even). */
static void hud_arc(SDL_Renderer *r, float cx, float cy, float rad, float th, float a0, float a1, SDL_Color c, float fe)
{
    if (a1 <= a0 || c.a == 0) return;
    int seg = (int)ceilf((a1 - a0) / (float)(2.0 * M_PI) * 72.0f);
    if (seg < 2) seg = 2;
    if (seg > 72) seg = 72;
    const float rr[4] = { rad - th * 0.5f - fe, rad - th * 0.5f, rad + th * 0.5f, rad + th * 0.5f + fe };
    SDL_Color cz = c; cz.a = 0;
    SDL_Vertex v[73 * 4];
    int idx[72 * 18];
    int nv = 0, ni = 0;
    for (int i = 0; i <= seg; i++) {
        const float a = a0 + (a1 - a0) * (float)i / (float)seg, ca = cosf(a), sa = sinf(a);
        for (int j = 0; j < 4; j++) {
            v[nv].position.x = cx + ca * rr[j]; v[nv].position.y = cy + sa * rr[j];
            v[nv].color = (j == 0 || j == 3) ? cz : c;
            v[nv].tex_coord.x = 0.f; v[nv].tex_coord.y = 0.f;
            nv++;
        }
        if (i > 0) {
            const int b = (i - 1) * 4, e = i * 4;
            for (int j = 0; j < 3; j++) {
                idx[ni++] = b + j; idx[ni++] = e + j;     idx[ni++] = e + j + 1;
                idx[ni++] = b + j; idx[ni++] = e + j + 1; idx[ni++] = b + j + 1;
            }
        }
    }
    SDL_RenderGeometry(r, NULL, v, nv, idx, ni);
}

/* A filled triangle. */
static void hud_tri(SDL_Renderer *r, float x0, float y0, float x1, float y1, float x2, float y2, SDL_Color c)
{
    SDL_Vertex v[3]; int n = 0;
    tri_push(v, &n, x0, y0, c);
    tri_push(v, &n, x1, y1, c);
    tri_push(v, &n, x2, y2, c);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

/* The digits of s as seven segments (no font found), h tall from the baseline; returns the width. */
static float hud_seg7(SDL_Renderer *r, float x, float base, float h, const char *s, SDL_Color c)
{
    static const unsigned char m[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };   /* a b c d e f g */
    const float w = h * 0.55f, th = h * 0.15f, top = base - h, mid = base - h * 0.5f, gap = h * 0.32f;
    float px = x;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') {
            const unsigned b = m[*s - '0'];
            if (b & 0x01) ret_line(r, px, top, px + w, top, th, c);
            if (b & 0x02) ret_line(r, px + w, top, px + w, mid, th, c);
            if (b & 0x04) ret_line(r, px + w, mid, px + w, base, th, c);
            if (b & 0x08) ret_line(r, px, base, px + w, base, th, c);
            if (b & 0x10) ret_line(r, px, mid, px, base, th, c);
            if (b & 0x20) ret_line(r, px, top, px, mid, th, c);
            if (b & 0x40) ret_line(r, px, mid, px + w, mid, th, c);
        }
        px += w + gap;
    }
    return px > x ? px - x - gap : 0.0f;
}

/* The shotgun's load after its number: x - where the mark begins, my - its middle, h - the digits' height. */
static void hud_load_mark(SDL_Renderer *r, float x, float my, float h, int kind, float a)
{
    const SDL_Color sh = { 0, 0, 0, (Uint8)(150.0f * a) };
    if (kind == 0 || kind == 1) {                            /* buckshot: three pellets; slug: one heavy round */
        const SDL_Color w = { 238, 238, 238, (Uint8)(225.0f * a) };
        if (kind == 0) {
            const float pr = h * 0.15f;
            const float px[3] = { x + pr, x + pr * 3.5f, x + pr * 2.25f }, py[3] = { my + pr * 1.1f, my + pr * 1.1f, my - pr * 1.1f };
            for (int i = 0; i < 3; i++) ret_disc(r, px[i] + 1.0f, py[i] + 1.0f, pr, 12, sh);
            for (int i = 0; i < 3; i++) ret_disc(r, px[i], py[i], pr, 12, w);
        } else {
            const float pr = h * 0.24f;
            ret_disc(r, x + pr + 1.0f, my + 1.0f, pr, 16, sh);
            ret_disc(r, x + pr, my, pr, 16, w);
        }
        return;
    }
    if (kind < 2 || kind > 5) return;                        /* not a load the shotgun is known to take */
    /* a dart pointing right: its fletching, its shaft, its tip; anaesthetic - cyan with one, two or three ticks for S, M, L;
     * poison - green */
    SDL_Color d;
    if (kind == 5) { d.r = 130; d.g = 235; d.b = 95; }
    else           { d.r = 95;  d.g = 215; d.b = 255; }
    d.a = (Uint8)(230.0f * a);
    const float L = h * 0.95f, f = h * 0.26f, tl = h * 0.28f, tw = h * 0.15f;
    for (int pass = 0; pass < 2; pass++) {
        const SDL_Color c = pass ? d : sh;
        const float o = pass ? 0.0f : 1.0f;
        ret_line(r, x + o, my + o, x + L - tl + o, my + o, 1.3f, c);
        ret_line(r, x + f + o, my + o, x + o, my - f + o, 1.1f, c);
        ret_line(r, x + f + o, my + o, x + o, my + f + o, 1.1f, c);
        hud_tri(r, x + L + o, my + o, x + L - tl + o, my - tw + o, x + L - tl + o, my + tw + o, c);
        for (int i = 0; i < kind - 1 && kind <= 4; i++) {
            const float tx = x + L + 3.0f + (float)i * 3.0f;
            ret_line(r, tx + o, my - h * 0.3f + o, tx + o, my + h * 0.3f + o, 1.4f, c);
        }
    }
}

static void hud_counter(SDL_Renderer *r, const DcHud *h, float cx, float cy, double now)
{
    const float a = dc_hud_ammo_alpha(h, now);
    if (a <= 0.004f || !h->wclass) return;
    const float rs = h->size > 0.0f ? h->size : 9.0f;
    const float x = cx + (rs * 3.6f > 26.0f ? rs * 3.6f : 26.0f);   /* past the widest spread of every crosshair */
    const float top = cy + (rs * 0.9f > 6.0f ? rs * 0.9f : 6.0f);
    const float base = top + HUD_CAP;
    const int n = h->loaded < 0 ? 0 : (h->loaded > 999 ? 999 : h->loaded);
    const int low = h->wclass == 0x20 ? 4 : (h->wclass == 0x10 ? 2 : 0);   /* the handgun's last four, the shotgun's last two */
    SDL_Color c;
    if (n == 0)        { c.r = 255; c.g = 80;  c.b = 64; }
    else if (n <= low) { c.r = 255; c.g = 190; c.b = 70; }
    else               { c.r = 238; c.g = 238; c.b = 238; }
    c.a = (Uint8)(235.0f * a);
    const SDL_Color sh = { 0, 0, 0, (Uint8)(170.0f * a) };
    char txt[8];
    SDL_snprintf(txt, sizeof txt, "%d", n);
    const float k = osd_scale(r);
    float w;
    if (atl_ready(&s_hud_at, r, k)) {
        atl_text(r, &s_hud_at, k, x + 1.0f, base + 1.0f, txt, sh);
        atl_text(r, &s_hud_at, k, x, base, txt, c);
        w = atl_width(&s_hud_at, txt);
    } else {
        hud_seg7(r, x + 1.0f, base + 1.0f, HUD_CAP, txt, sh);
        w = hud_seg7(r, x, base, HUD_CAP, txt, c);
    }
    if (h->wclass == 0x10) hud_load_mark(r, x + w + 3.0f, base - HUD_CAP * 0.5f, HUD_CAP, h->kind, a);
}

/* her share of health: green, amber towards 40 %, red towards 20 % */
static SDL_Color hud_hp_col(float f, float a)
{
    static const float G[3] = { 90.0f, 215.0f, 110.0f }, Y[3] = { 245.0f, 190.0f, 55.0f }, R[3] = { 235.0f, 60.0f, 50.0f };
    float c[3];
    for (int i = 0; i < 3; i++) {
        if (f >= 0.6f)      c[i] = G[i];
        else if (f >= 0.4f) c[i] = Y[i] + (G[i] - Y[i]) * (f - 0.4f) / 0.2f;
        else if (f >= 0.2f) c[i] = R[i] + (Y[i] - R[i]) * (f - 0.2f) / 0.2f;
        else                c[i] = R[i];
    }
    SDL_Color o;
    o.r = (Uint8)c[0]; o.g = (Uint8)c[1]; o.b = (Uint8)c[2];
    o.a = (Uint8)(255.0f * (a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a)));
    return o;
}

static void hud_ring(SDL_Renderer *r, const DcHud *h, float lw, float lh, double now)
{
    if (!h->ring_on || h->ev_t <= 0.0 || h->hpmax <= 0) return;
    const float t = (float)(now - h->ev_t);
    if (t < 0.0f || t >= 3.6f) return;
    const float a = t < 0.12f ? t / 0.12f : (t < 3.0f ? 1.0f : 1.0f - (t - 3.0f) / 0.6f);
    const float inv = 1.0f / (float)h->hpmax;
    float f = (float)h->hp * inv, f0 = (float)h->hp_from * inv;
    f = f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
    f0 = f0 < 0.0f ? 0.0f : (f0 > 1.0f ? 1.0f : f0);
    const float cx = lw - 30.0f, cy = lh - 30.0f, th = 3.2f, fe = 0.7f;
    const float top = -(float)M_PI * 0.5f, full = (float)(2.0 * M_PI);
    const int blow = !h->ev_heal && f0 > f, heal = h->ev_heal && f0 < f;
    float rad = 13.0f, shown = f;
    if (blow) rad *= 1.0f + 0.10f * expf(-t / 0.12f);                    /* a blow: the ring swells and settles */
    if (heal) {                                                          /* healing: it fills in half a second */
        const float u = t / 0.5f, e = u >= 1.0f ? 1.0f : 1.0f - (1.0f - u) * (1.0f - u);
        shown = f0 + (f - f0) * e;
    }
    const SDL_Color track = { 0, 0, 0, (Uint8)(110.0f * a) };
    hud_arc(r, cx, cy, rad, th + 2.0f, 0.0f, full, track, fe);
    hud_arc(r, cx, cy, rad, th, top, top + full * shown, hud_hp_col(f, 0.9f * a), fe);
    if (blow) {                                     /* the part the blow took: white 0.35 s, then it melts down in half a second */
        const float u = (t - 0.35f) / 0.5f, e = u <= 0.0f ? 0.0f : (u >= 1.0f ? 1.0f : u * u * (3.0f - 2.0f * u));
        const float fc = f0 + (f - f0) * e;
        if (fc > f + 0.001f) {
            const SDL_Color w = { 255, 255, 255, (Uint8)(220.0f * a) };
            hud_arc(r, cx, cy, rad, th, top + full * f, top + full * fc, w, fe);
        }
    }
    if (heal && t < 0.9f) {                         /* the part healing gave glows white a moment */
        const SDL_Color w = { 255, 255, 255, (Uint8)(150.0f * a * (1.0f - t / 0.9f)) };
        hud_arc(r, cx, cy, rad, th, top + full * f0, top + full * shown, w, fe);
    }
}

static void hud_crit(SDL_Renderer *r, const DcHud *h, float cx, float cy, double now)
{
    if (h->crit_t <= 0.0) return;
    const float t = (float)(now - h->crit_t);
    if (t < 0.0f || t >= 0.45f) return;
    const float u = t / 0.45f, a = (1.0f - u) * (1.0f - u);
    const float rs = h->size > 0.0f ? h->size : 9.0f;
    const SDL_Color g = { 255, 214, 92, (Uint8)(240.0f * a) };
    const float r0 = rs * (0.9f + 2.0f * sqrtf(u)), len = rs * (1.1f - 0.5f * u), th = 2.2f - 0.8f * u;
    for (int q = 0; q < 4; q++) {
        const float an = 0.78539816f + (float)q * 1.57079633f, ax = cosf(an), ay = sinf(an);
        ret_line(r, cx + ax * r0, cy + ay * r0, cx + ax * (r0 + len), cy + ay * (r0 + len), th, g);
    }
    SDL_Color g2 = g;
    g2.a = (Uint8)(150.0f * a);
    hud_arc(r, cx, cy, rs * (0.7f + 1.9f * u), 1.3f, 0.0f, (float)(2.0 * M_PI), g2, 0.6f);
}

void dc_hud_draw(SDL_Renderer *r, const DcHud *h)
{
    if (!r || !h) return;
    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw <= 0 || lh <= 0) SDL_GetRendererOutputSize(r, &lw, &lh);
    if (lw <= 0 || lh <= 0) return;
    const double now = dc_hud_now();
    SDL_BlendMode old_blend;
    SDL_GetRenderDrawBlendMode(r, &old_blend);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const float cx = (float)lw * 0.5f, cy = (float)lh * 0.5f;
    hud_crit(r, h, cx, cy, now);
    hud_counter(r, h, cx, cy, now);
    hud_ring(r, h, (float)lw, (float)lh, now);
    SDL_SetRenderDrawBlendMode(r, old_blend);
}
