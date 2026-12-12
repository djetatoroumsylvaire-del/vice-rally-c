#include "race.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Car *race_player(Race *r)
{
    return &r->cars[0];
}

void race_init(Race *r, World *w, GameMode mode, int laps, int opponents)
{
    r->mode = mode;
    r->laps = laps;
    r->started = mode == MODE_FREE_ROAM;
    r->finished = false;
    r->player_rank = 1;
    r->countdown = mode == MODE_RACE ? 3.5f : 0.0f;
    r->car_count = 1 + (mode == MODE_RACE ? opponents : 0);
    if (r->car_count > MAX_CARS) r->car_count = MAX_CARS;
    r->total_checkpoints = world_waypoint_count();

    for (int i = 0; i < r->car_count; ++i) {
        Car *c = &r->cars[i];
        car_init(c, w);
        if (i > 0) {
            /* Décale les IA derrière la ligne de départ, côte à côte. */
            float nx, ny;
            world_waypoint(w, r->total_checkpoints - 1, &nx, &ny);
            world_start(w, &c->x, &c->y, &c->angle);
            const float bx = c->x - nx, by = c->y - ny;
            const float bl = sqrtf(bx * bx + by * by);
            if (bl > 0.001f) {
                const float px = -by / bl, py = bx / bl;
                const float off = (i % 2 == 0 ? -1.0f : 1.0f) * (float)((i + 1) / 2) * 26.0f;
                c->x += px * off;
                c->y += py * off;
            }
        }
        c->checkpoint = 1;
        c->lap = 0;
        c->race_time = 0.0f;
        c->finished = false;
    }
}

/* ---- IA : suit les waypoints, ralentit dans les virages serrés --------- */
void race_update_ai(Race *r, const World *w, int idx, float *throttle,
                    float *brake, float *steer)
{
    (void)r;
    Car *c = &r->cars[idx];
    *throttle = 0.0f;
    *brake = 0.0f;
    *steer = 0.0f;

    float tx, ty;
    world_waypoint(w, c->checkpoint, &tx, &ty);
    float dx = tx - c->x, dy = ty - c->y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < TILE * 1.2f) {
        c->checkpoint = (c->checkpoint + 1) % r->total_checkpoints;
        world_waypoint(w, c->checkpoint, &tx, &ty);
        dx = tx - c->x;
        dy = ty - c->y;
        dist = sqrtf(dx * dx + dy * dy);
    }

    const float target = atan2f(dy, dx);
    float diff = target - c->angle;
    while (diff > (float)M_PI) diff -= 2.0f * (float)M_PI;
    while (diff < -(float)M_PI) diff += 2.0f * (float)M_PI;
    *steer = diff * 2.2f;
    if (*steer > 1.0f) *steer = 1.0f;
    if (*steer < -1.0f) *steer = -1.0f;

    /* Ralentit si le prochain virage est serré ou si le cap est très écarté. */
    const float abs_diff = diff < 0 ? -diff : diff;
    const float speed = sqrtf(c->vx * c->vx + c->vy * c->vy);
    float next_tx, next_ty;
    world_waypoint(w, (c->checkpoint + 1) % r->total_checkpoints, &next_tx, &next_ty);
    const float ndx = next_tx - tx, ndy = next_ty - ty;
    const float nang = atan2f(ndy, ndx);
    float ndiff = nang - target;
    while (ndiff > (float)M_PI) ndiff -= 2.0f * (float)M_PI;
    while (ndiff < -(float)M_PI) ndiff += 2.0f * (float)M_PI;
    const float curve = ndiff < 0 ? -ndiff : ndiff;

    if (abs_diff > 1.6f && speed > 120.0f) *brake = 1.0f;
    else if (curve > 1.1f && speed > 260.0f) *brake = 0.6f;
    else *throttle = 1.0f;

    /* Si bloquée hors piste, recule un peu. */
    if (c->off_track > 1.2f && speed < 40.0f) {
        *throttle = 0.0f;
        *brake = 1.0f;
        if (c->off_track > 1.8f) c->off_track = 0.0f;
    }
}

static bool passed(const Car *c, float wx, float wy)
{
    const float dx = c->x - wx, dy = c->y - wy;
    return dx * dx + dy * dy < (TILE * 0.95f) * (TILE * 0.95f);
}

void race_update(Race *r, World *w, float throttle, float brake, float steer, float dt)
{
    if (r->countdown > 0.0f) {
        r->countdown -= dt;
        if (r->countdown <= 0.0f) r->started = true;
    }
    if (!r->started && r->countdown <= 0.0f) r->started = true;

    const bool can_drive = r->started && !r->finished;

    for (int i = 0; i < r->car_count; ++i) {
        Car *c = &r->cars[i];
        float th = throttle, br = brake, st = steer;
        if (i > 0) race_update_ai(r, w, i, &th, &br, &st);
        if (!can_drive) { th = 0.0f; br = 0.0f; st = 0.0f; }
        car_update(c, w, th, br, st, dt);

        /* Checkpoints et tours. */
        if (r->started && !c->finished) {
            float wx, wy;
            world_waypoint(w, c->checkpoint, &wx, &wy);
            if (passed(c, wx, wy)) {
                c->checkpoint++;
                if (c->checkpoint >= r->total_checkpoints) {
                    c->checkpoint = 0;
                    c->lap++;
                    c->last_split = c->race_time;
                    if (c->lap >= r->laps) c->finished = true;
                }
            }
        }
    }

    /* Classement : tours puis checkpoints puis temps. */
    r->player_rank = 1;
    for (int i = 1; i < r->car_count; ++i) {
        const Car *p = &r->cars[0], *o = &r->cars[i];
        if (o->lap > p->lap ||
            (o->lap == p->lap && o->checkpoint > p->checkpoint) ||
            (o->lap == p->lap && o->checkpoint == p->checkpoint && o->finished && !p->finished))
            r->player_rank++;
    }
    if (r->cars[0].finished && !r->finished) r->finished = true;
}
