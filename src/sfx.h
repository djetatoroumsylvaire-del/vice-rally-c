#ifndef OFFROAD_SFX_H
#define OFFROAD_SFX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct Sfx Sfx;

Sfx *sfx_create(void);
void sfx_destroy(Sfx *s);

/* Boucle continue du moteur : régime 0..1 et charge (acceleration). */
void sfx_engine(Sfx *s, float rpm, float load);

/* One-shots d'événements. */
void sfx_skid(Sfx *s, float intensity);   /* appelé chaque frame quand ça dérape */
void sfx_crash(Sfx *s);
void sfx_checkpoint(Sfx *s);
void sfx_lap(Sfx *s);
void sfx_win(Sfx *s);
void sfx_countdown(Sfx *s, int n);        /* 3, 2, 1, 0 = GO */

#endif
