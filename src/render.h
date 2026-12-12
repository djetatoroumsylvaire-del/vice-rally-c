#ifndef OFFROAD_RENDER_H
#define OFFROAD_RENDER_H

#include <SDL3/SDL.h>

#include "car.h"
#include "font.h"
#include "race.h"
#include "sfx.h"
#include "world.h"

typedef struct Particles Particles;

typedef struct Renderer Renderer;

Renderer *render_create(SDL_Window *window);
void render_destroy(Renderer *ren);
Font *render_font(Renderer *ren);

Particles *particles_create(void);
void particles_destroy(Particles *p);
void particles_emit_dust(Particles *p, float x, float y, int n);
void particles_emit_splash(Particles *p, float x, float y, int n);
void particles_emit_smoke(Particles *p, float x, float y, int n);
void particles_update(Particles *p, float dt);

void render_frame(Renderer *ren, const World *w, const Race *r, const Car *player,
                  Font *font, Particles *parts, float shake);

#endif
