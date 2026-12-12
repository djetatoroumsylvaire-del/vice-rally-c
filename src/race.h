#ifndef OFFROAD_RACE_H
#define OFFROAD_RACE_H

#include <stdbool.h>

#include "car.h"
#include "world.h"

#define MAX_CARS 5

typedef enum {
    MODE_FREE_ROAM = 0,
    MODE_RACE,
} GameMode;

typedef struct {
    GameMode mode;
    int laps;
    bool started;
    bool finished;
    int player_rank;
    float countdown;         /* 3..2..1..GO */
    Car cars[MAX_CARS];
    int car_count;
    int total_checkpoints;
} Race;

void race_init(Race *r, World *w, GameMode mode, int laps, int opponents);
void race_update(Race *r, World *w, float throttle, float brake, float steer, float dt);
void race_update_ai(Race *r, const World *w, int car_index, float *throttle,
                    float *brake, float *steer);
Car *race_player(Race *r);

#endif
