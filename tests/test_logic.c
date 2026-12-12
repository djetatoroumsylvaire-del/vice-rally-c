#include "../src/car.h"
#include "../src/race.h"
#include "../src/world.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("  ECHEC ligne %d : %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void test_world_creation(void)
{
    printf("world : creation et contenu\n");
    World *w = world_create(42);
    CHECK(w != NULL);

    int counts[8] = { 0 };
    for (int y = 0; y < WORLD_H; ++y)
        for (int x = 0; x < WORLD_W; ++x)
            counts[world_tile(w, x, y)]++;

    CHECK(counts[T_ROAD] > WORLD_W * WORLD_H / 50);
    CHECK(counts[T_GRASS] > 0);
    CHECK(counts[T_SAND] > 0);
    CHECK(counts[T_WATER] > 0);
    CHECK(counts[T_ROCK] > 0);
    CHECK(counts[T_PALM] > 0);
    CHECK(counts[T_START] > 0);
    CHECK(counts[T_MUD] >= 0);

    world_destroy(w);
}

static void test_world_determinism(void)
{
    printf("world : meme graine = meme monde\n");
    World *a = world_create(1234), *b = world_create(1234);
    int same = 1;
    for (int y = 0; y < WORLD_H && same; ++y)
        for (int x = 0; x < WORLD_W; ++x)
            if (world_tile(a, x, y) != world_tile(b, x, y)) { same = 0; break; }
    CHECK(same);
    world_destroy(a);

    World *c = world_create(999);
    int diff = 0;
    for (int y = 0; y < WORLD_H && !diff; ++y)
        for (int x = 0; x < WORLD_W; ++x)
            if (world_tile(b, x, y) != world_tile(c, x, y)) { diff = 1; break; }
    CHECK(diff); /* graines differentes -> mondes differents */
    world_destroy(c);
    world_destroy(b);
}

static void test_world_bounds(void)
{
    printf("world : bornes et acces hors carte\n");
    World *w = world_create(7);
    CHECK(world_tile(w, -1, -1) == T_ROCK);
    CHECK(world_tile(w, WORLD_W, WORLD_H) == T_ROCK);
    CHECK(world_tile(w, 0, 0) != (Tile)-1);
    world_destroy(w);
}

static void test_waypoints(void)
{
    printf("world : points de passage\n");
    World *w = world_create(42);
    CHECK(world_waypoint_count() == ROAD_WAYPOINTS);
    float x = -1, y = -1;
    world_waypoint(w, 0, &x, &y);
    CHECK(x > 0 && y > 0);
    /* index negatif et depassement : rebouclage sans crash */
    float x2 = -1, y2 = -1;
    world_waypoint(w, ROAD_WAYPOINTS, &x2, &y2);
    CHECK(x2 == x && y2 == y);
    world_waypoint(w, -1, &x2, &y2);
    CHECK(x2 > 0 && y2 > 0);
    world_destroy(w);
}

static void test_car_starts_on_start_line(void)
{
    printf("car : depart sur la ligne\n");
    World *w = world_create(42);
    Car c;
    car_init(&c, w);
    float sx, sy;
    world_start(w, &sx, &sy, NULL);
    CHECK(fabsf(c.x - sx) < 1.0f);
    CHECK(fabsf(c.y - sy) < 1.0f);
    CHECK(c.vx == 0.0f && c.vy == 0.0f);
    CHECK(c.lap == 0);
    world_destroy(w);
}

static void test_car_drives_forward(void)
{
    printf("car : acceleration et deplacement\n");
    World *w = world_create(42);
    Car c;
    car_init(&c, w);
    const float x0 = c.x, y0 = c.y;
    for (int i = 0; i < 120; ++i)
        car_update(&c, w, 1.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    const float dx = c.x - x0, dy = c.y - y0;
    CHECK(sqrtf(dx * dx + dy * dy) > 100.0f);
    world_destroy(w);
}

static void test_car_stops_without_input(void)
{
    printf("car : freinage naturel\n");
    World *w = world_create(42);
    Car c;
    car_init(&c, w);
    for (int i = 0; i < 180; ++i)
        car_update(&c, w, 1.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    for (int i = 0; i < 400; ++i)
        car_update(&c, w, 0.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    const float sp = sqrtf(c.vx * c.vx + c.vy * c.vy);
    CHECK(sp < 5.0f);
    world_destroy(w);
}

static void test_surface_order(void)
{
    printf("car : surfaces, de la plus rapide a la plus lente\n");
    const Surface road = surface_for(T_ROAD);
    const Surface grass = surface_for(T_GRASS);
    const Surface sand = surface_for(T_SAND);
    const Surface mud = surface_for(T_MUD);
    const Surface water = surface_for(T_WATER);
    CHECK(road.max_speed > grass.max_speed);
    CHECK(grass.max_speed > sand.max_speed);
    CHECK(sand.max_speed > mud.max_speed);
    CHECK(mud.max_speed > water.max_speed);
    CHECK(road.grip > sand.grip);
    CHECK(surface_for(T_ROCK).max_speed == 0.0f);
}

static void test_car_blocked_by_rock(void)
{
    printf("car : collision avec un rocher\n");
    World *w = world_create(42);

    /* Place un rocher devant le depart, sur la piste. */
    float sx, sy, sa;
    world_start(w, &sx, &sy, &sa);
    const int tx = (int)(sx / TILE) + 2, ty = (int)(sy / TILE);
    const Tile saved = world_tile(w, tx, ty);
    world_set_tile(w, tx, ty, T_ROCK);

    Car c;
    car_init(&c, w);
    for (int i = 0; i < 240; ++i)
        car_update(&c, w, 1.0f, 0.0f, 0.0f, 1.0f / 60.0f);

    /* La voiture ne doit jamais entrer dans la tuile du rocher. */
    CHECK(world_tile(w, (int)(c.x / TILE), (int)(c.y / TILE)) != T_ROCK);

    world_set_tile(w, tx, ty, saved);
    world_destroy(w);
}

static void test_car_never_leaves_world(void)
{
    printf("car : bornes du monde respectees\n");
    World *w = world_create(42);
    Car c;
    car_init(&c, w);
    for (int i = 0; i < 600; ++i) {
        const float steer = (i % 7 < 3) ? -1.0f : 1.0f;
        car_update(&c, w, 1.0f, 0.0f, steer, 1.0f / 60.0f);
        CHECK(c.x >= 0.0f && c.x < WORLD_W * TILE);
        CHECK(c.y >= 0.0f && c.y < WORLD_H * TILE);
        if (failures) break;
    }
    world_destroy(w);
}

static void test_race_checkpoints_and_laps(void)
{
    printf("race : checkpoints et tours\n");
    World *w = world_create(42);
    Race r;
    race_init(&r, w, MODE_RACE, 1, 0);
    Car *p = race_player(&r);

    CHECK(r.car_count == 1);
    CHECK(r.countdown > 0.0f);

    /* Simule le passage de tous les checkpoints en teleportant la voiture. */
    while (r.countdown > 0.0f)
        race_update(&r, w, 0.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    for (int i = 0; i < ROAD_WAYPOINTS * 2 && !p->finished; ++i) {
        float wx, wy;
        world_waypoint(w, p->checkpoint, &wx, &wy);
        p->x = wx;
        p->y = wy;
        race_update(&r, w, 0.2f, 0.0f, 0.0f, 1.0f / 60.0f);
    }
    CHECK(p->lap >= 1);
    CHECK(p->finished);
    CHECK(p->race_time > 0.0f);
    world_destroy(w);
}

static void test_race_countdown_blocks(void)
{
    printf("race : decompte avant le depart\n");
    World *w = world_create(42);
    Race r;
    race_init(&r, w, MODE_RACE, 2, 1);
    Car *p = race_player(&r);
    const float x0 = p->x, y0 = p->y;

    /* Pendant le decompte, la voiture ne doit pas rouler. */
    while (r.countdown > 0.0f)
        race_update(&r, w, 1.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(r.started);
    CHECK(fabsf(p->x - x0) < 2.0f);
    CHECK(fabsf(p->y - y0) < 2.0f);
    world_destroy(w);
}

static void test_race_ai_moves(void)
{
    printf("race : l'IA roule apres le depart\n");
    World *w = world_create(42);
    Race r;
    race_init(&r, w, MODE_RACE, 2, 1);
    while (r.countdown > 0.0f)
        race_update(&r, w, 0.0f, 1.0f, 0.0f, 1.0f / 60.0f);
    const float x0 = r.cars[1].x, y0 = r.cars[1].y;
    for (int i = 0; i < 300; ++i)
        race_update(&r, w, 0.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    const float dx = r.cars[1].x - x0, dy = r.cars[1].y - y0;
    CHECK(sqrtf(dx * dx + dy * dy) > 50.0f);
    world_destroy(w);
}

static void test_race_ai_checkpoint_progress(void)
{
    printf("race : l'IA avance ses checkpoints\n");
    World *w = world_create(42);
    Race r;
    race_init(&r, w, MODE_RACE, 2, 1);
    while (r.countdown > 0.0f)
        race_update(&r, w, 0.0f, 1.0f, 0.0f, 1.0f / 60.0f);
    const int start_cp = r.cars[1].checkpoint;
    for (int i = 0; i < 1800 && r.cars[1].checkpoint == start_cp; ++i)
        race_update(&r, w, 0.0f, 0.0f, 0.0f, 1.0f / 60.0f);
    CHECK(r.cars[1].checkpoint != start_cp);
    world_destroy(w);
}

static void test_free_roam_mode(void)
{
    printf("race : balade libre sans decompte ni classement\n");
    World *w = world_create(42);
    Race r;
    race_init(&r, w, MODE_FREE_ROAM, 1, 2);
    CHECK(r.mode == MODE_FREE_ROAM);
    CHECK(r.car_count == 1);
    CHECK(r.countdown == 0.0f);
    CHECK(r.started);
    world_destroy(w);
}

int main(void)
{
    test_world_creation();
    test_world_determinism();
    test_world_bounds();
    test_waypoints();
    test_car_starts_on_start_line();
    test_car_drives_forward();
    test_car_stops_without_input();
    test_surface_order();
    test_car_blocked_by_rock();
    test_car_never_leaves_world();
    test_race_checkpoints_and_laps();
    test_race_countdown_blocks();
    test_race_ai_moves();
    test_race_ai_checkpoint_progress();
    test_free_roam_mode();

    if (failures == 0) {
        printf("\nTous les tests passent.\n");
        return 0;
    }
    printf("\n%d echec(s).\n", failures);
    return 1;
}
