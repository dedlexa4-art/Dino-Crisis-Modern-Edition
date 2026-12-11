/* dc_reticle.h — перекрестие на SDL (см. dc_reticle.c).
 *
 * Отрисовка отделена от решения «рисовать ли и что именно»: решение остаётся
 * в main.cpp рядом с состоянием игры, сюда приходит уже готовое описание.
 * Так прицел перестал зависеть от Dear ImGui, а отладочные окна F2/F8/F9
 * можно выключать из релиза целиком, не трогая прицел.
 */

#ifndef DC_RETICLE_H
#define DC_RETICLE_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    DC_RET_CROSS = 0,   /* пистолет и всё неопознанное */
    DC_RET_DOT,         /* точка */
    DC_RET_ARCS,        /* дробовик: две дуги */
    DC_RET_RING,        /* гранатомёт: четыре диагонали */
    DC_RET_DART         /* транквилизатор: три штриха */
};

typedef struct {
    int   shape;        /* DC_RET_* */
    int   red;          /* красный вид: опция «красное перекрестие» или цель под прицелом */
    int   on_target;    /* под прицелом существо: штрих толще */
    int   locked;       /* сведение дошло до конца: ярче */
    float size;         /* hud.reticle_size */
    float open;         /* 1 - сведение: насколько разведён прицел */
    float focus_raw;    /* сырое сведение для дробовика (без ограничения 70 %) */
    float sg_park;      /* DC_SG_RETICLE: где припаркованы дуги дробовика */
    float sg_anim;      /* DC_SG_ANIM: размах их колебания */
} DcReticle;

void dc_reticle_draw(SDL_Renderer *r, const DcReticle *o);

/* 09.12.2026: the ammo counter by the crosshair, the ring of her health after a blow and the flash of a critical shot
 * (main.cpp dc_hud_frame decides, dc_hud_draw draws). The times are seconds of dc_hud_now(): the fades are worked out when
 * drawn, so the frames between the ticks move them on too */
typedef struct {
    /* the ammo counter */
    int    aim;          /* 1 - she aims now and the counter is wanted: it fades in; 0 - it fades out */
    double aim_t;        /* when `aim` last changed, 0 - never */
    float  aim_a0;       /* the counter's opacity at that moment */
    int    wclass;       /* the weapon it counts: 0x10 shotgun, 0x20 handgun, 0x30 grenade gun, 0 - none */
    int    loaded;       /* rounds in the weapon */
    int    kind;         /* what is loaded (the shotgun: 0 buckshot, 1 slug, 2..4 darts S/M/L, 5 poison) */
    float  size;         /* the crosshair's size (hud.reticle_size): how far from the centre the counter sits */
    /* the health ring */
    int    ring_on;      /* 1 - wanted and the living world is on the screen */
    int    hp, hpmax;    /* her health now */
    int    hp_from;      /* her health before the blow or the healing */
    double ev_t;         /* when the blow or the healing was seen, 0 - never */
    int    ev_heal;      /* 1 - healing, 0 - a blow */
    /* a critical shot */
    double crit_t;       /* when the last one landed, 0 - never */
} DcHud;
double dc_hud_now(void);
float  dc_hud_ammo_alpha(const DcHud *h, double now);   /* the counter's opacity at `now`, 0..1 */
void   dc_hud_draw(SDL_Renderer *r, const DcHud *h);

/* 13.10.2026: строка сообщения (квиксейвы) прежним системным шрифтом (Bahnschrift), размер и место - как в деве:
 * x, y - левый верхний угол строки в логическом пространстве рендерера, цвет 0..255 */
void dc_osd_text(SDL_Renderer *r, float x, float y, const char *s, int cr, int cg, int cb, int ca);

#ifdef __cplusplus
}
#endif

#endif /* DC_RETICLE_H */
