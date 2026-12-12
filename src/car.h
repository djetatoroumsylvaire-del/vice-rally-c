#ifndef OFFROAD_CAR_H
#define OFFROAD_CAR_H

#include <stdbool.h>
#include <stdint.h>

#include "world.h"

typedef struct {
    float x, y;              /* pixels monde (centre de la voiture) */
    float angle;             /* radians, 0 = vers la droite */
    float vx, vy;            /* vitesse px/s */
    float angular_vel;       /* rad/s */
    float steer;             /* -1..1 braquage lisse */
    int checkpoint;          /* prochain waypoint a franchir */
    int lap;
    float race_time;
    float last_split;
    float off_track;         /* duree cumulative hors piste (pour l'IA) */
    bool finished;
} Car;

/* Effets physiques par type de terrain. */
typedef struct {
    float grip;              /* 0..1 : part de la vitesse laterale annulee par seconde */
    float accel;             /* multiplicateur d'acceleration */
    float max_speed;         /* px/s */
    float drag;              /* frottement de roulement */
} Surface;

Surface surface_for(Tile t);

void car_init(Car *c, const World *w);
void car_update(Car *c, const World *w, float throttle, float brake, float steer, float dt);
Tile car_tile(const Car *c, const World *w);

/* Distance signee a un point de passage ; sert aux checkpoints et a l'IA. */
float car_dist_to(const Car *c, float x, float y);

#endif
