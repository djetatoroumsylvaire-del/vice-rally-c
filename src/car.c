#include "car.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Surface surface_for(Tile t)
{
    Surface s = { 1.0f, 1.0f, 340.0f, 0.55f };
    switch (t) {
    case T_ROAD:  s.grip = 0.92f; s.accel = 1.15f; s.max_speed = 400.0f; s.drag = 0.45f; break;
    case T_START: s.grip = 0.92f; s.accel = 1.15f; s.max_speed = 400.0f; s.drag = 0.45f; break;
    case T_GRASS: s.grip = 0.70f; s.accel = 0.85f; s.max_speed = 280.0f; s.drag = 1.10f; break;
    case T_SAND:  s.grip = 0.45f; s.accel = 0.60f; s.max_speed = 190.0f; s.drag = 1.80f; break;
    case T_MUD:   s.grip = 0.35f; s.accel = 0.45f; s.max_speed = 140.0f; s.drag = 2.60f; break;
    case T_WATER: s.grip = 0.20f; s.accel = 0.22f; s.max_speed =  70.0f; s.drag = 4.50f; break;
    default:      s.grip = 0.00f; s.accel = 0.00f; s.max_speed =   0.0f; s.drag = 12.0f; break;
    }
    return s;
}

Tile car_tile(const Car *c, const World *w)
{
    return world_tile(w, (int)(c->x / TILE), (int)(c->y / TILE));
}

void car_init(Car *c, const World *w)
{
    float x, y, a;
    world_start(w, &x, &y, &a);
    c->x = x;
    c->y = y;
    c->angle = a;
    c->vx = c->vy = 0.0f;
    c->angular_vel = 0.0f;
    c->steer = 0.0f;
    c->checkpoint = 1;
    c->lap = 0;
    c->race_time = 0.0f;
    c->last_split = 0.0f;
    c->off_track = 0.0f;
    c->finished = false;
}

float car_dist_to(const Car *c, float x, float y)
{
    const float dx = c->x - x, dy = c->y - y;
    return sqrtf(dx * dx + dy * dy);
}

static void collide(Car *c, const World *w)
{
    /* Vérifie les 9 tuiles autour : rebond amorti contre les obstacles. */
    const int tx = (int)(c->x / TILE), ty = (int)(c->y / TILE);
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            if (!world_blocked(w, tx + dx, ty + dy)) continue;
            const float ox = (float)(tx + dx) * TILE + TILE / 2.0f - c->x;
            const float oy = (float)(ty + dy) * TILE + TILE / 2.0f - c->y;
            const float dist = sqrtf(ox * ox + oy * oy);
            if (dist > TILE * 0.62f) continue;
            const float nx = ox / (dist > 0.001f ? dist : 1.0f);
            const float ny = oy / (dist > 0.001f ? dist : 1.0f);
            /* Pousse la voiture hors de l'obstacle. */
            c->x -= nx * (TILE * 0.62f - dist);
            c->y -= ny * (TILE * 0.62f - dist);
            /* Annule la composante de vitesse vers l'obstacle, amortit le reste. */
            const float vn = c->vx * nx + c->vy * ny;
            if (vn < 0.0f) {
                c->vx -= vn * nx * 1.4f;
                c->vy -= vn * ny * 1.4f;
                c->vx *= 0.55f;
                c->vy *= 0.55f;
                c->angular_vel *= 0.4f;
            }
        }
}

void car_update(Car *c, const World *w, float throttle, float brake, float steer, float dt)
{
    if (dt <= 0.0f) dt = 1.0f / 60.0f;
    if (dt > 0.1f) dt = 0.1f;

    const Surface s = surface_for(car_tile(c, w));

    /* Moteur et frein, projetes dans la direction du cap. */
    float ax = 0.0f, ay = 0.0f;
    if (!c->finished) {
        const float dirx = cosf(c->angle), diry = sinf(c->angle);
        const float fwd_speed = c->vx * dirx + c->vy * diry;
        float power = 0.0f;
        if (throttle > 0.0f) power = throttle * 620.0f * s.accel;
        else if (brake > 0.0f) {
            if (fwd_speed > 20.0f) power = -brake * 900.0f * s.accel;  /* freinage */
            else power = -brake * 340.0f * s.accel;                    /* marche arriere */
        }
        ax += dirx * power;
        ay += diry * power;
    }

    /* Frottement de roulement + resistance aerienne. */
    const float sp = sqrtf(c->vx * c->vx + c->vy * c->vy);
    if (sp > 0.001f) {
        const float roll = s.drag * 20.0f;
        const float airdrag = 0.60f * sp;
        const float decel = roll + airdrag;
        const float ns = sp - decel * dt;
        const float factor = ns > 0.0f ? ns / sp : 0.0f;
        c->vx *= factor;
        c->vy *= factor;
    }
    if (sp < s.max_speed) {
        c->vx += ax * dt;
        c->vy += ay * dt;
    }

    /* Traction / derive : la grip retire progressivement la vitesse laterale.
       Sur le sable ou la boue, la voiture glisse et part en tonneaux de crabe. */
    const float dirx = cosf(c->angle), diry = sinf(c->angle);
    const float fwd = c->vx * dirx + c->vy * diry;
    const float lat = c->vx * -diry + c->vy * dirx;
    const float keep_lat = lat * expf(-s.grip * 8.0f * dt);
    c->vx = dirx * fwd - diry * keep_lat;
    c->vy = diry * fwd + dirx * keep_lat;

    /* Direction : le braquage depende de la vitesse (pas de rotation sur place). */
    const float steer_target = steer * (1.0f - 0.55f * (fwd < 0 ? -fwd : fwd) / 400.0f);
    c->steer += (steer_target - c->steer) * fminf(1.0f, 9.0f * dt);
    const float steer_power = (fwd < 0 ? -1.0f : 1.0f) * (fwd < 0 ? -fwd : fwd) / 220.0f;
    if (steer_power > 0.004f)
        c->angular_vel += c->steer * fminf(steer_power, 1.0f) * 4.6f * s.grip * dt * 12.0f;
    c->angular_vel *= expf(-7.0f * dt);
    c->angle += c->angular_vel * dt;

    c->x += c->vx * dt;
    c->y += c->vy * dt;

    /* Bordure du monde. */
    if (c->x < 8.0f) { c->x = 8.0f; c->vx = 0.0f; }
    if (c->y < 8.0f) { c->y = 8.0f; c->vy = 0.0f; }
    if (c->x > (float)WORLD_W * TILE - 8.0f) { c->x = (float)WORLD_W * TILE - 8.0f; c->vx = 0.0f; }
    if (c->y > (float)WORLD_H * TILE - 8.0f) { c->y = (float)WORLD_H * TILE - 8.0f; c->vy = 0.0f; }

    collide(c, w);

    if (!c->finished) {
        c->race_time += dt;
        if (car_tile(c, w) != T_ROAD && car_tile(c, w) != T_START)
            c->off_track += dt;
    }
}
