#include "render.h"

#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_PARTICLES 900

typedef struct {
    float x, y, vx, vy, life, max_life, size;
    unsigned char r, g, b, a;
} Particle;

struct Particles {
    Particle p[MAX_PARTICLES];
    int count;
};

Particles *particles_create(void)
{
    return calloc(1, sizeof(Particles));
}

void particles_destroy(Particles *p) { free(p); }

static void emit(Particles *p, float x, float y, float vx, float vy,
                 float life, float size, unsigned char r, unsigned char g,
                 unsigned char b, unsigned char a)
{
    if (p->count >= MAX_PARTICLES) return;
    Particle *q = &p->p[p->count++];
    q->x = x; q->y = y; q->vx = vx; q->vy = vy;
    q->life = q->max_life = life; q->size = size;
    q->r = r; q->g = g; q->b = b; q->a = a;
}

void particles_emit_dust(Particles *p, float x, float y, int n)
{
    for (int i = 0; i < n; ++i)
        emit(p, x, y,
             ((float)rand() / RAND_MAX - 0.5f) * 60.0f,
             ((float)rand() / RAND_MAX - 0.5f) * 60.0f,
             0.5f + (float)rand() / RAND_MAX * 0.4f,
             3.0f + (float)rand() / RAND_MAX * 4.0f,
             194, 178, 128, 160);
}

void particles_emit_splash(Particles *p, float x, float y, int n)
{
    for (int i = 0; i < n; ++i)
        emit(p, x, y,
             ((float)rand() / RAND_MAX - 0.5f) * 140.0f,
             ((float)rand() / RAND_MAX - 0.5f) * 140.0f,
             0.4f + (float)rand() / RAND_MAX * 0.3f,
             2.0f + (float)rand() / RAND_MAX * 3.0f,
             120, 170, 230, 200);
}

void particles_emit_smoke(Particles *p, float x, float y, int n)
{
    for (int i = 0; i < n; ++i)
        emit(p, x, y,
             ((float)rand() / RAND_MAX - 0.5f) * 40.0f - 20.0f,
             ((float)rand() / RAND_MAX - 0.5f) * 40.0f,
             0.7f + (float)rand() / RAND_MAX * 0.5f,
             4.0f + (float)rand() / RAND_MAX * 5.0f,
             70, 70, 70, 140);
}

void particles_update(Particles *p, float dt)
{
    int out = 0;
    for (int i = 0; i < p->count; ++i) {
        Particle *q = &p->p[i];
        q->life -= dt;
        if (q->life <= 0.0f) continue;
        q->x += q->vx * dt;
        q->y += q->vy * dt;
        q->vx *= 1.0f - 1.6f * dt;
        q->vy *= 1.0f - 1.6f * dt;
        p->p[out++] = *q;
    }
    p->count = out;
}

/* ------------------------------------------------------------------ */

struct Renderer {
    SDL_Renderer *ren;
    float cam_x, cam_y;
    int win_w, win_h;
    float skid_marks[MAX_PARTICLES * 2];   /* paires x,y recentes */
    int skid_count;
};

Renderer *render_create(SDL_Window *window)
{
    Renderer *ren = calloc(1, sizeof *ren);
    if (!ren) return NULL;
    ren->ren = SDL_CreateRenderer(window, NULL);
    if (!ren->ren) { free(ren); return NULL; }
    SDL_SetRenderDrawBlendMode(ren->ren, SDL_BLENDMODE_BLEND);
    SDL_GetWindowSize(window, &ren->win_w, &ren->win_h);
    return ren;
}

void render_destroy(Renderer *ren)
{
    if (!ren) return;
    if (ren->ren) SDL_DestroyRenderer(ren->ren);
    free(ren);
}

Font *render_font(Renderer *ren)
{
    return font_create(ren ? ren->ren : NULL);
}

static void add_skid(Renderer *ren, float x, float y)
{
    const int max = (int)(sizeof(ren->skid_marks) / sizeof(float)) / 2;
    if (ren->skid_count >= max)
        ren->skid_count = 0;    /* boucle sur la mémoire des traces */
    ren->skid_marks[ren->skid_count * 2] = x;
    ren->skid_marks[ren->skid_count * 2 + 1] = y;
    ren->skid_count++;
}

static void camera_follow(Renderer *ren, const Car *c, float dt)
{
    const float lead = 90.0f;   /* regarde devant la voiture */
    const float tx = c->x + cosf(c->angle) * lead;
    const float ty = c->y + sinf(c->angle) * lead;
    const float k = fminf(1.0f, 4.0f * dt);
    ren->cam_x += (tx - ren->cam_x) * k;
    ren->cam_y += (ty - ren->cam_y) * k;
}

static void world_to_screen(const Renderer *ren, float wx, float wy, float *sx, float *sy)
{
    *sx = wx - ren->cam_x + (float)ren->win_w / 2.0f;
    *sy = wy - ren->cam_y + (float)ren->win_h / 2.0f;
}

static SDL_FColor tile_color(Tile t)
{
    switch (t) {
    case T_ROAD:  return (SDL_FColor){ 0.28f, 0.27f, 0.26f, 1.0f };
    case T_START: return (SDL_FColor){ 0.85f, 0.85f, 0.85f, 1.0f };
    case T_GRASS: return (SDL_FColor){ 0.36f, 0.62f, 0.28f, 1.0f };
    case T_SAND:  return (SDL_FColor){ 0.86f, 0.78f, 0.52f, 1.0f };
    case T_MUD:   return (SDL_FColor){ 0.42f, 0.33f, 0.22f, 1.0f };
    case T_WATER: return (SDL_FColor){ 0.22f, 0.48f, 0.78f, 1.0f };
    case T_ROCK:  return (SDL_FColor){ 0.48f, 0.46f, 0.44f, 1.0f };
    default:      return (SDL_FColor){ 0.10f, 0.42f, 0.20f, 1.0f };
    }
}

static void draw_world(const Renderer *ren, const World *w)
{
    const int x0 = (int)(ren->cam_x - ren->win_w / 2) / TILE - 1;
    const int y0 = (int)(ren->cam_y - ren->win_h / 2) / TILE - 1;
    const int x1 = x0 + ren->win_w / TILE + 3;
    const int y1 = y0 + ren->win_h / TILE + 3;

    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx) {
            const Tile t = world_tile(w, tx, ty);
            const SDL_FColor col = tile_color(t);
            float sx, sy;
            world_to_screen(ren, (float)tx * TILE, (float)ty * TILE, &sx, &sy);
            const SDL_FRect rc = { sx, sy, (float)TILE, (float)TILE };
            SDL_SetRenderDrawColor(ren->ren,
                                   (Uint8)(col.r * 255), (Uint8)(col.g * 255),
                                   (Uint8)(col.b * 255), 255);
            SDL_RenderFillRect(ren->ren, &rc);

            /* Variété de texture : damier léger sur la route, rides sur le sable. */
            if (t == T_ROAD) {
                const SDL_FRect dash = { sx + TILE / 2 - 3, sy + 6, 6, TILE / 3 };
                SDL_SetRenderDrawColor(ren->ren, 210, 200, 90, 70);
                SDL_RenderFillRect(ren->ren, &dash);
                const SDL_FRect dash2 = { sx + TILE / 2 - 3, sy + TILE / 2 + 8, 6, TILE / 3 };
                SDL_RenderFillRect(ren->ren, &dash2);
            } else if (t == T_GRASS) {
                const uint32_t h = world_hash(tx, ty);
                if (h % 5 == 0) {
                    const SDL_FRect blade = { sx + (float)(h % 40) + 8, sy + (float)((h / 40) % 40) + 8, 3, 8 };
                    SDL_SetRenderDrawColor(ren->ren, 60, 130, 55, 255);
                    SDL_RenderFillRect(ren->ren, &blade);
                }
            } else if (t == T_SAND) {
                const uint32_t h = world_hash(tx * 3, ty * 7);
                if (h % 4 == 0) {
                    const SDL_FRect dot = { sx + (float)(h % 48), sy + (float)((h / 48) % 48), 4, 3 };
                    SDL_SetRenderDrawColor(ren->ren, 200, 180, 110, 255);
                    SDL_RenderFillRect(ren->ren, &dot);
                }
            } else if (t == T_START) {
                const int checker = ((tx + ty) % 2 == 0);
                if (!checker) {
                    SDL_SetRenderDrawColor(ren->ren, 25, 25, 25, 255);
                    SDL_RenderFillRect(ren->ren, &rc);
                }
            }

            /* Obstacles dessinés par-dessus la tuile. */
            if (t == T_ROCK) {
                const SDL_FRect body = { sx + 8, sy + 10, TILE - 16, TILE - 20 };
                SDL_SetRenderDrawColor(ren->ren, 120, 115, 110, 255);
                SDL_RenderFillRect(ren->ren, &body);
                const SDL_FRect top = { sx + 14, sy + 6, TILE - 28, 10 };
                SDL_SetRenderDrawColor(ren->ren, 150, 145, 140, 255);
                SDL_RenderFillRect(ren->ren, &top);
            } else if (t == T_PALM) {
                const SDL_FRect trunk = { sx + TILE / 2 - 4, sy + 18, 8, TILE - 22 };
                SDL_SetRenderDrawColor(ren->ren, 110, 80, 50, 255);
                SDL_RenderFillRect(ren->ren, &trunk);
                const SDL_FRect leaves = { sx + 4, sy + 2, TILE - 8, 20 };
                SDL_SetRenderDrawColor(ren->ren, 30, 130, 55, 255);
                SDL_RenderFillRect(ren->ren, &leaves);
                const SDL_FRect leaves2 = { sx + 10, sy - 2, TILE - 20, 14 };
                SDL_SetRenderDrawColor(ren->ren, 45, 150, 65, 255);
                SDL_RenderFillRect(ren->ren, &leaves2);
            }
        }
}

static void draw_car(const Renderer *ren, const Car *c, int idx)
{
    float sx, sy;
    world_to_screen(ren, c->x, c->y, &sx, &sy);

    SDL_SetRenderDrawColor(ren->ren, 20, 20, 20, 90);
    const SDL_FRect shadow = { sx - 20, sy - 14, 40, 30 };
    SDL_RenderFillRect(ren->ren, &shadow);

    /* Corps tourné : on approxime avec 3 rectangles alignés sur l'axe du cap. */
    const float ca = cosf(c->angle), sa = sinf(c->angle);
    SDL_FColor body;
    if (idx == 0)      body = (SDL_FColor){ 0.95f, 0.25f, 0.20f, 1.0f }; /* rouge joueur */
    else if (idx == 1) body = (SDL_FColor){ 0.20f, 0.45f, 0.95f, 1.0f };
    else if (idx == 2) body = (SDL_FColor){ 0.95f, 0.80f, 0.15f, 1.0f };
    else if (idx == 3) body = (SDL_FColor){ 0.30f, 0.80f, 0.40f, 1.0f };
    else               body = (SDL_FColor){ 0.85f, 0.85f, 0.85f, 1.0f };

    const float len = 34.0f, wid = 19.0f;
    const SDL_Vertex v[6] = {
        { { sx + ca *  len - sa * wid, sy + sa *  len + ca * wid }, body, { 0, 0 } },
        { { sx + ca *  len + sa * wid, sy + sa *  len - ca * wid }, body, { 0, 0 } },
        { { sx - ca *  len + sa * wid, sy - sa *  len - ca * wid }, body, { 0, 0 } },
        { { sx + ca *  len - sa * wid, sy + sa *  len + ca * wid }, body, { 0, 0 } },
        { { sx - ca *  len + sa * wid, sy - sa *  len - ca * wid }, body, { 0, 0 } },
        { { sx - ca *  len - sa * wid, sy - sa *  len + ca * wid }, body, { 0, 0 } },
    };
    SDL_RenderGeometry(ren->ren, NULL, v, 6, NULL, 0);

    /* Pare-brise + toit */
    const float cx2 = sx - ca * 2.0f, cy2 = sy - sa * 2.0f;
    const SDL_Vertex win[6] = {
        { { cx2 + ca * 8 - sa * 12, cy2 + sa * 8 + ca * 12 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
        { { cx2 + ca * 8 + sa * 12, cy2 + sa * 8 - ca * 12 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
        { { cx2 - ca * 6 + sa * 13, cy2 - sa * 6 - ca * 13 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
        { { cx2 + ca * 8 - sa * 12, cy2 + sa * 8 + ca * 12 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
        { { cx2 - ca * 6 + sa * 13, cy2 - sa * 6 - ca * 13 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
        { { cx2 - ca * 6 - sa * 13, cy2 - sa * 6 + ca * 13 }, { 0.15f, 0.25f, 0.35f, 1 } , { 0, 0 } },
    };
    SDL_RenderGeometry(ren->ren, NULL, win, 6, NULL, 0);

    /* Phares avant */
    for (int s = -1; s <= 1; s += 2) {
        const float hx = sx + ca * 30 - sa * s * 10;
        const float hy = sy + sa * 30 + ca * s * 10;
        const SDL_FRect hl = { hx - 3, hy - 3, 6, 6 };
        SDL_SetRenderDrawColor(ren->ren, 255, 240, 160, 255);
        SDL_RenderFillRect(ren->ren, &hl);
    }
}

static void draw_particles(const Renderer *ren, const Particles *p)
{
    for (int i = 0; i < p->count; ++i) {
        const Particle *q = &p->p[i];
        float sx, sy;
        world_to_screen(ren, q->x, q->y, &sx, &sy);
        const float alpha = q->life / q->max_life;
        const float size = q->size * (0.6f + 0.8f * alpha);
        SDL_SetRenderDrawColor(ren->ren, q->r, q->g, q->b, (Uint8)(q->a * alpha));
        const SDL_FRect rc = { sx - size / 2, sy - size / 2, size, size };
        SDL_RenderFillRect(ren->ren, &rc);
    }
}

static void draw_skids(const Renderer *ren)
{
    SDL_SetRenderDrawColor(ren->ren, 40, 35, 30, 90);
    for (int i = 0; i < ren->skid_count; ++i) {
        float sx, sy;
        world_to_screen(ren, ren->skid_marks[i * 2], ren->skid_marks[i * 2 + 1], &sx, &sy);
        const SDL_FRect rc = { sx - 2, sy - 2, 4, 4 };
        SDL_RenderFillRect(ren->ren, &rc);
    }
}

static void draw_minimap(const Renderer *ren, const World *w, const Race *r)
{
    const int mm_w = 150, mm_h = 112, pad = 10;
    const int ox = ren->win_w - mm_w - pad, oy = pad;
    const float kx = (float)mm_w / (WORLD_W * TILE);
    const float ky = (float)mm_h / (WORLD_H * TILE);

    SDL_SetRenderDrawColor(ren->ren, 15, 18, 15, 200);
    const SDL_FRect bg = { (float)ox, (float)oy, (float)mm_w, (float)mm_h };
    SDL_RenderFillRect(ren->ren, &bg);

    for (int ty = 0; ty < WORLD_H; ty += 2)
        for (int tx = 0; tx < WORLD_W; tx += 2) {
            const Tile t = world_tile(w, tx, ty);
            if (t == T_ROAD || t == T_START) {
                const SDL_FRect rc = { ox + tx * TILE * kx, oy + ty * TILE * ky,
                                       TILE * kx * 2, TILE * ky * 2 };
                SDL_SetRenderDrawColor(ren->ren, 200, 200, 90, 255);
                SDL_RenderFillRect(ren->ren, &rc);
            } else if (t == T_WATER) {
                const SDL_FRect rc = { ox + tx * TILE * kx, oy + ty * TILE * ky,
                                       TILE * kx * 2, TILE * ky * 2 };
                SDL_SetRenderDrawColor(ren->ren, 60, 110, 200, 255);
                SDL_RenderFillRect(ren->ren, &rc);
            }
        }

    for (int i = 0; i < r->car_count; ++i) {
        const Car *c = &r->cars[i];
        const SDL_FRect rc = { ox + c->x * kx - 2, oy + c->y * ky - 2, 4, 4 };
        SDL_SetRenderDrawColor(ren->ren, i == 0 ? 255 : 60,
                               i == 0 ? 60 : (i == 1 ? 120 : (i == 2 ? 200 : 220)),
                               i == 0 ? 40 : 255, 255);
        SDL_RenderFillRect(ren->ren, &rc);
    }
    const SDL_FRect border = { (float)ox, (float)oy, (float)mm_w, (float)mm_h };
    SDL_SetRenderDrawColor(ren->ren, 240, 240, 240, 120);
    SDL_RenderRect(ren->ren, &border);
}

static void format_time(char *buf, size_t n, float t)
{
    const int total = (int)(t * 100.0f);
    SDL_snprintf(buf, n, "%d.%02d.%02d", total / 6000, (total / 100) % 60, total % 100);
}

void render_frame(Renderer *ren, const World *w, const Race *r, const Car *player,
                  Font *font, Particles *parts, float shake)
{
    /* Camera : suit le joueur, avec tremblement hors piste. */
    camera_follow(ren, player, 1.0f / 60.0f);
    if (shake > 0.0f) {
        ren->cam_x += ((float)rand() / RAND_MAX - 0.5f) * shake;
        ren->cam_y += ((float)rand() / RAND_MAX - 0.5f) * shake;
    }

    /* Ciel / fond hors-monde. */
    SDL_SetRenderDrawColor(ren->ren, 18, 20, 24, 255);
    SDL_RenderClear(ren->ren);

    draw_world(ren, w);
    draw_skids(ren);
    draw_particles(ren, parts);

    for (int i = 1; i < r->car_count; ++i)
        draw_car(ren, &r->cars[i], i);
    draw_car(ren, &r->cars[0], 0);

    draw_minimap(ren, w, r);

    /* HUD */
    char buf[64];
    format_time(buf, sizeof buf, player->race_time);
    const float sc = 3.0f;
    font_draw(font, ren->ren, 14, 12, "TEMPS", sc, 255, 255, 255, 200);
    font_draw(font, ren->ren, 14, 12 + 9 * sc, buf, sc, 255, 220, 90, 255);

    if (r->mode == MODE_RACE) {
        SDL_snprintf(buf, sizeof buf, "TOUR %d/%d", player->lap + 1 < r->laps ? player->lap + 1 : r->laps, r->laps);
        font_draw(font, ren->ren, 14, (float)ren->win_h - 30, buf, sc, 255, 255, 255, 230);
        SDL_snprintf(buf, sizeof buf, "POS %d/%d", r->player_rank, r->car_count);
        font_draw(font, ren->ren, 200, (float)ren->win_h - 30, buf, sc, 120, 220, 255, 230);
    } else {
        font_draw(font, ren->ren, 14, (float)ren->win_h - 30, "BALADE LIBRE", sc, 120, 220, 255, 230);
    }

    /* Décompte au départ. */
    if (r->countdown > 0.0f) {
        const int n = (int)(r->countdown - 0.5f);
        const char *msg = n >= 3 ? "3" : n == 2 ? "2" : n == 1 ? "1" : "GO !";
        const float big = 8.0f;
        const float wpx = font_width(msg, big);
        font_draw(font, ren->ren, ((float)ren->win_w - wpx) / 2, (float)ren->win_h / 2 - 40,
                  msg, big, n <= 0 ? 120 : 255, n <= 0 ? 255 : 90, n <= 0 ? 80 : 60, 255);
    }

    /* Victoire. */
    if (r->finished && r->mode == MODE_RACE) {
        const char *msg = r->player_rank == 1 ? "VICTOIRE !" : "TERMINE !";
        const float big = 7.0f;
        const float wpx = font_width(msg, big);
        font_draw(font, ren->ren, ((float)ren->win_w - wpx) / 2, 60, msg, big, 255, 220, 60, 255);
        SDL_snprintf(buf, sizeof buf, "RANG %d  TEMPS ", r->player_rank);
        char tbuf[32];
        format_time(tbuf, sizeof tbuf, player->race_time);
        SDL_strlcat(buf, tbuf, sizeof buf);
        const float wpx2 = font_width(buf, 3.0f);
        font_draw(font, ren->ren, ((float)ren->win_w - wpx2) / 2, 130, buf, 3.0f, 255, 255, 255, 255);
    }
}
