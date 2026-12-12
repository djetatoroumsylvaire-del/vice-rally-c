#include "world.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct World {
    Tile tiles[WORLD_W * WORLD_H];
    float wx[ROAD_WAYPOINTS], wy[ROAD_WAYPOINTS];
    float start_x, start_y, start_angle;
};

/* ---- Hachage et bruit ------------------------------------------------- */
uint32_t world_hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static float hash01(int x, int y)
{
    return (float)(world_hash(x, y) % 1000u) / 1000.0f;
}

/* Bruit de valeur : moyenne bilineaire d'une grille grossiere. */
static float noise(int x, int y, int cell, uint32_t seed)
{
    const int gx = x / cell, gy = y / cell;
    const float fx = (float)(x % cell) / cell, fy = (float)(y % cell) / cell;
    const float a = hash01((int)(seed + gx * 7919), gy * 104729);
    const float b = hash01((int)(seed + (gx + 1) * 7919), gy * 104729);
    const float c = hash01((int)(seed + gx * 7919), (gy + 1) * 104729);
    const float d = hash01((int)(seed + (gx + 1) * 7919), (gy + 1) * 104729);
    const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const float top = a + (b - a) * sx, bot = c + (d - c) * sx;
    return top + (bot - top) * sy;
}

/* ---- Creation --------------------------------------------------------- */
static Tile tile_at(const World *w, int x, int y)
{
    return w->tiles[y * WORLD_W + x];
}

static void set_tile(World *w, int x, int y, Tile t)
{
    if (x >= 0 && y >= 0 && x < WORLD_W && y < WORLD_H)
        w->tiles[y * WORLD_W + x] = t;
}

World *world_create(uint32_t seed)
{
    World *w = calloc(1, sizeof *w);
    if (!w) return NULL;

    /* 1. Terrains de base : sable, pelouse, boue, mare. */
    for (int y = 0; y < WORLD_H; ++y)
        for (int x = 0; x < WORLD_W; ++x) {
            const float sand = noise(x, y, 14, seed + 11);
            const float mud = noise(x, y, 7, seed + 37);
            Tile t = T_GRASS;
            if (sand < 0.36f) t = T_SAND;
            if (mud < 0.14f && t == T_GRASS) t = T_MUD;
            w->tiles[y * WORLD_W + x] = t;
        }

    /* Mare d'eau : deux zones rondes. */
    const int ponds[2][4] = {
        { (int)(WORLD_W * 0.22f), (int)(WORLD_H * 0.78f), 11, seed },
        { (int)(WORLD_W * 0.80f), (int)(WORLD_H * 0.24f), 9,  seed + 3 },
    };
    for (int p = 0; p < 2; ++p)
        for (int y = ponds[p][1] - ponds[p][2]; y <= ponds[p][1] + ponds[p][2]; ++y)
            for (int x = ponds[p][0] - ponds[p][2]; x <= ponds[p][0] + ponds[p][2]; ++x)
                if (x >= 0 && y >= 0 && x < WORLD_W && y < WORLD_H) {
                    const float dx = (float)(x - ponds[p][0]);
                    const float dy = (float)(y - ponds[p][1]);
                    if (dx * dx + dy * dy < (float)ponds[p][2] * ponds[p][2] * 0.85f)
                        set_tile(w, x, y, T_WATER);
                }

    /* 2. Piste en boucle : courbe fermee a harmoniques, gravee dans le sable. */
    const float cx = WORLD_W * 0.5f, cy = WORLD_H * 0.5f;
    const float rx = WORLD_W * 0.34f, ry = WORLD_H * 0.33f;
    const float p1 = (float)(seed % 628) / 100.0f, p2 = (float)((seed * 7) % 628) / 100.0f;
    const float p3 = (float)((seed * 13) % 628) / 100.0f, p4 = (float)((seed * 29) % 628) / 100.0f;
    for (int i = 0; i < ROAD_WAYPOINTS; ++i) {
        const float t = (float)i / ROAD_WAYPOINTS * 2.0f * (float)M_PI;
        const float wx = cx + cosf(t) * (rx + sinf(3 * t + p1) * 9 + sinf(7 * t + p2) * 4);
        const float wy = cy + sinf(t) * (ry + sinf(2 * t + p3) * 7 + sinf(5 * t + p4) * 5);
        w->wx[i] = wx * TILE;
        w->wy[i] = wy * TILE;
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                if (dx * dx + dy * dy <= 5)                       /* rayon ~2,2 tuiles */
                    set_tile(w, (int)wx + dx, (int)wy + dy, T_ROAD);
    }

    /* 3. Ligne de depart : damier autour du point de passage 0. */
    {
        const int sx = (int)(w->wx[0] / TILE), sy = (int)(w->wy[0] / TILE);
        const int nx = (int)(w->wx[1] / TILE) - sx, ny = (int)(w->wy[1] / TILE) - sy;
        for (int d = -1; d <= 1; ++d) {
            const int tx = sx + ny * d, ty = sy - nx * d;       /* perpendiculaire a la piste */
            for (int e = -2; e <= 2; ++e)
                set_tile(w, tx + nx * e, ty + ny * e, T_START);
        }
        w->start_x = w->wx[0];
        w->start_y = w->wy[0];
        const float ax = w->wx[1] - w->wx[0], ay = w->wy[1] - w->wy[0];
        w->start_angle = atanf(ay / (ax == 0 ? 0.0001f : ax) + (ax < 0 ? (float)M_PI : 0));
        if (ax < 0) w->start_angle = atanf(ay / ax) + (float)M_PI;
        else        w->start_angle = atanf(ay / ax);
    }

    /* 4. Obstacles : palmiers sur le sable, rochers sur la pelouse, jamais sur la piste. */
    for (int y = 2; y < WORLD_H - 2; ++y)
        for (int x = 2; x < WORLD_W - 2; ++x) {
            const Tile t = tile_at(w, x, y);
            if (t != T_GRASS && t != T_SAND) continue;
            float nearest = 1e9f;
            for (int i = 0; i < ROAD_WAYPOINTS; i += 2) {
                const float dx = x - w->wx[i] / TILE, dy = y - w->wy[i] / TILE;
                const float d = dx * dx + dy * dy;
                if (d < nearest) nearest = d;
            }
            if (nearest < 25.0f) continue;                       /* marge autour de la piste */
            const float r = hash01(x * 31 + (int)seed, y * 17);
            if (t == T_SAND && r < 0.030f) set_tile(w, x, y, T_PALM);
            else if (t == T_GRASS && r < 0.018f) set_tile(w, x, y, T_ROCK);
        }

    return w;
}

void world_destroy(World *w)
{
    free(w);
}

Tile world_tile(const World *w, int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= WORLD_W || ty >= WORLD_H) return T_ROCK;
    return w->tiles[ty * WORLD_W + tx];
}

void world_set_tile(World *w, int tx, int ty, Tile t)
{
    set_tile(w, tx, ty, t);
}

bool world_blocked(const World *w, int tx, int ty)
{
    const Tile t = world_tile(w, tx, ty);
    return t == T_ROCK || t == T_PALM;
}

int world_waypoint_count(void)
{
    return ROAD_WAYPOINTS;
}

void world_waypoint(const World *w, int i, float *x, float *y)
{
    i = ((i % ROAD_WAYPOINTS) + ROAD_WAYPOINTS) % ROAD_WAYPOINTS;
    if (x) *x = w->wx[i];
    if (y) *y = w->wy[i];
}

void world_start(const World *w, float *x, float *y, float *angle)
{
    if (x) *x = w->start_x;
    if (y) *y = w->start_y;
    if (angle) *angle = w->start_angle;
}
