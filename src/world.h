/* world.h : monde ouvert genere proceduralement (aucune dependance graphique).
 *
 * Une grande carte de tuiles : pelouse, piste en boucle, dunes de sable,
 * plaques de boue, mare d'eau, rochers et palmiers (obstacles).
 * La piste suit une courbe fermee dont les points de passage servent
 * a la fois aux checkpoints du joueur et a la navigation de l'IA.
 * Meme graine = meme monde, sur tous les systemes. */
#ifndef OFFROAD_WORLD_H
#define OFFROAD_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#define WORLD_W 192
#define WORLD_H 144
#define TILE 64
#define ROAD_WAYPOINTS 64

typedef enum {
    T_GRASS,   /* pelouse           : base                     */
    T_ROAD,    /* piste             : rapide, adherente        */
    T_SAND,    /* dune              : lent, poussiere          */
    T_MUD,     /* boue              : tres lent, projete de boue */
    T_WATER,   /* mare              : quasi arret              */
    T_ROCK,    /* rocher            : obstacle solide          */
    T_PALM,    /* palmier           : obstacle solide          */
    T_START    /* ligne de depart   : damier                   */
} Tile;

typedef struct World World;

World *world_create(uint32_t seed);
void   world_destroy(World *w);

Tile world_tile(const World *w, int tx, int ty);
void world_set_tile(World *w, int tx, int ty, Tile t);
bool world_blocked(const World *w, int tx, int ty);       /* hors carte = bloque */

int  world_waypoint_count(void);
void world_waypoint(const World *w, int i, float *x, float *y);  /* pixels */

void world_start(const World *w, float *x, float *y, float *angle);

/* Grille de variations : texture legere des tuiles, stable d'une image a l'autre. */
uint32_t world_hash(int x, int y);

#endif /* OFFROAD_WORLD_H */
