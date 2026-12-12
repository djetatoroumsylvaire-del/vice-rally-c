#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "car.h"
#include "font.h"
#include "race.h"
#include "render.h"
#include "sfx.h"
#include "world.h"

typedef enum {
    SCREEN_MENU = 0,
    SCREEN_GAME,
} Screen;

typedef struct {
    int selection;       /* 0 = Course, 1 = Balade libre */
    int laps;            /* 1, 2, 3 */
    int opponents;       /* 0..3 */
} Menu;

static void draw_menu(SDL_Window *win, Font *font, const Menu *m)
{
    SDL_Renderer *renderer = SDL_GetRenderer(win);

    /* Fond tropical : ciel, soleil, pelouse — adapte a la taille reelle. */
    int win_w = 1280, win_h = 720;
    SDL_GetWindowSize(win, &win_w, &win_h);
    float scale = win_w / 1280.0f < win_h / 720.0f ? win_w / 1280.0f : win_h / 720.0f;
    if (scale < 0.5f) scale = 0.5f;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    const SDL_FRect grass = { 0, 0, (float)win_w, (float)win_h };
    SDL_SetRenderDrawColor(renderer, 18, 60, 30, 255);
    SDL_RenderFillRect(renderer, &grass);
    const SDL_FRect sky = { 0, 0, (float)win_w, 260 * scale };
    SDL_SetRenderDrawColor(renderer, 60, 140, 200, 255);
    SDL_RenderFillRect(renderer, &sky);
    const SDL_FRect sun = { (float)win_w - 200 * scale - 20, 50 * scale, 110 * scale, 110 * scale };
    SDL_SetRenderDrawColor(renderer, 255, 210, 90, 255);
    SDL_RenderFillRect(renderer, &sun);

    /* Titre */
    const char *title = "OFFROAD RUSH";
    const float ts = 9.0f * scale;
    const float tw = font_width(title, ts);
    font_draw(font, renderer, ((float)win_w - tw) / 2, 70 * scale, title, ts, 255, 220, 60, 255);
    const char *sub = "Course tout-terrain style GTA6 - C + SDL3";
    const float ss = 3.0f * scale;
    const float sw = font_width(sub, ss);
    font_draw(font, renderer, ((float)win_w - sw) / 2, 160 * scale, sub, ss, 220, 230, 240, 255);

    /* Options */
    const char *items[3] = { "COURSE", "BALADE LIBRE", "" };
    char laps_buf[32];
    SDL_snprintf(laps_buf, sizeof laps_buf, "TOURS : <%d>", m->laps);
    char opp_buf[32];
    SDL_snprintf(opp_buf, sizeof opp_buf, "ADVERSAIRES : <%d>", m->opponents);

    const float oy = 330 * scale;
    for (int i = 0; i < 2; ++i) {
        const bool sel = m->selection == i;
        const float sc = 5.0f * scale;
        const float w = font_width(items[i], sc);
        font_draw(font, renderer, ((float)win_w - w) / 2, oy + i * 70 * scale, items[i], sc,
                  sel ? 255 : 160, sel ? 200 : 170, sel ? 60 : 180, 255);
    }
    {
        const bool sel = m->selection == 2;
        const float sc = 4.0f * scale;
        const float w1 = font_width(laps_buf, sc);
        font_draw(font, renderer, ((float)win_w - w1) / 2 - 160 * scale, oy + 150 * scale,
                  laps_buf, sc, sel ? 255 : 170, sel ? 160 : 170, sel ? 60 : 190, 255);
        const float w2 = font_width(opp_buf, sc);
        font_draw(font, renderer, ((float)win_w - w2) / 2 + 160 * scale, oy + 150 * scale,
                  opp_buf, sc, sel ? 255 : 170, sel ? 160 : 170, sel ? 60 : 190, 255);
    }

    const char *help = "ENTREE : valider   FLECHES : naviguer   ECHAP : quitter";
    const float hs = 3.0f * scale;
    const float hw = font_width(help, hs);
    font_draw(font, renderer, ((float)win_w - hw) / 2, (float)win_h - 60 * scale,
              help, hs, 200, 210, 200, 220);
}

static void set_fullscreen_window(SDL_Window *win, bool fullscreen)
{
    SDL_SetWindowFullscreen(win, fullscreen);
}

/* Affiche l'erreur en boite de dialogue ET sur stderr (visible dans PowerShell). */
static void fatal(const char *title, const char *detail)
{
    char msg[512];
    SDL_snprintf(msg, sizeof msg, "%s\n\n%s", title, detail ? detail : "");
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Offroad Rush", msg, NULL);
    fprintf(stderr, "%s: %s\n", title, detail ? detail : "");
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        fatal("Impossible d'initialiser SDL3", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("Offroad Rush", 1280, 720,
                                       SDL_WINDOW_RESIZABLE);
    if (!win) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Offroad Rush",
                                 "Creation de la fenetre impossible.", NULL);
        fprintf(stderr, "Window error: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    Renderer *ren = render_create(win);
    if (!ren) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Offroad Rush",
                                 "Creation du moteur de rendu impossible.", win);
        fprintf(stderr, "Renderer error: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    Font *font = render_font(ren);
    if (!font) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Offroad Rush",
                                 "Creation de la police impossible.", win);
        render_destroy(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    Sfx *sfx = sfx_create();
    if (!sfx) SDL_Log("Audio indisponible (le jeu continue sans son) : %s", SDL_GetError());

    const uint32_t seed = (uint32_t)time(NULL);
    World *world = world_create(seed);
    Race race = { 0 };
    Menu menu = { 0, 2, 2 };
    Screen screen = SCREEN_MENU;
    GameMode mode = MODE_RACE;

    Particles *parts = particles_create();

    Uint64 last = SDL_GetPerformanceCounter();
    float countdown_last_int = -1;
    float crash_cooldown = 0.0f;
    bool running = true;
    bool fullscreen = false;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) running = false;
            else if (ev.type == SDL_EVENT_KEY_DOWN) {
                const bool f11_f = ev.key.scancode == SDL_SCANCODE_F11;
                if (f11_f) { fullscreen = !fullscreen; set_fullscreen_window(win, fullscreen); }
                if (screen == SCREEN_MENU) {
                    if (ev.key.scancode == SDL_SCANCODE_ESCAPE) running = false;
                    else if (ev.key.scancode == SDL_SCANCODE_UP || ev.key.scancode == SDL_SCANCODE_W)
                        menu.selection = (menu.selection + 2) % 3;
                    else if (ev.key.scancode == SDL_SCANCODE_DOWN || ev.key.scancode == SDL_SCANCODE_S)
                        menu.selection = (menu.selection + 1) % 3;
                    else if (ev.key.scancode == SDL_SCANCODE_LEFT || ev.key.scancode == SDL_SCANCODE_A) {
                        if (menu.selection == 2) {
                            if (SDL_GetModState() & SDL_KMOD_LSHIFT) { if (menu.laps < 5) menu.laps++; }
                            else if (menu.opponents > 0) menu.opponents--;
                        } else if (menu.laps > 1) menu.laps--;
                    } else if (ev.key.scancode == SDL_SCANCODE_RIGHT || ev.key.scancode == SDL_SCANCODE_D) {
                        if (menu.selection == 2) {
                            if (SDL_GetModState() & SDL_KMOD_LSHIFT) { if (menu.laps > 1) menu.laps--; }
                            else if (menu.opponents < 3) menu.opponents++;
                        } else if (menu.laps < 5) menu.laps++;
                    } else if (ev.key.scancode == SDL_SCANCODE_RETURN || ev.key.scancode == SDL_SCANCODE_KP_ENTER) {
                        mode = menu.selection == 1 ? MODE_FREE_ROAM : MODE_RACE;
                        race_init(&race, world, mode, menu.laps, menu.opponents);
                        countdown_last_int = -1;
                        screen = SCREEN_GAME;
                    }
                } else {
                    if (ev.key.scancode == SDL_SCANCODE_ESCAPE || ev.key.scancode == SDL_SCANCODE_M)
                        screen = SCREEN_MENU;
                    else if (ev.key.scancode == SDL_SCANCODE_R && race.finished)
                        race_init(&race, world, mode, menu.laps, menu.opponents);
                }
            }
        }

        const Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;
        if (dt > 0.05f) dt = 0.05f;

        if (screen == SCREEN_MENU) {
            SDL_SetRenderDrawColor(SDL_GetRenderer(win), 18, 60, 30, 255);
            SDL_RenderClear(SDL_GetRenderer(win));
            draw_menu(win, font, &menu);
            SDL_RenderPresent(SDL_GetRenderer(win));
            if (sfx) sfx_engine(sfx, 0.06f, 0.0f);
            continue;
        }

        /* ---- Entrées de conduite : ZQSD + WASD + flèches ---- */
        const bool *keys = SDL_GetKeyboardState(NULL);
        float throttle = 0.0f, brake = 0.0f, steer = 0.0f;
        if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_Z]) throttle = 1.0f;
        if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) brake = 1.0f;
        if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_Q]) steer -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) steer += 1.0f;

        race_update(&race, world, throttle, brake, steer, dt);
        particles_update(parts, dt);

        /* Effets : poussière / éclaboussures / fumée + tremblement caméra. */
        const Car *player = race_player(&race);
        const Tile pt = car_tile(player, world);
        const float speed = sqrtf(player->vx * player->vx + player->vy * player->vy);
        float shake = 0.0f;
        if (race.started && !player->finished) {
            if (pt == T_SAND && speed > 60.0f) {
                particles_emit_dust(parts, player->x, player->y, 2);
                shake = speed / 45.0f;
            } else if (pt == T_MUD && speed > 40.0f) {
                particles_emit_dust(parts, player->x, player->y, 2);
                shake = speed / 30.0f;
            } else if (pt == T_WATER && speed > 20.0f) {
                particles_emit_splash(parts, player->x, player->y, 3);
                shake = 1.2f;
            } else if (pt == T_GRASS && speed > 150.0f) {
                particles_emit_dust(parts, player->x, player->y, 1);
            }
        }

        /* Audio : moteur + dérapage. */
        if (sfx) {
            const float rpm = speed / 400.0f;
            sfx_engine(sfx, rpm, throttle * 0.6f);
            const float lat = fabsf(player->vx * -sinf(player->angle) + player->vy * cosf(player->angle));
            const float skid = lat / 160.0f * (speed > 40.0f ? 1.0f : 0.0f);
            sfx_skid(sfx, skid > 1.0f ? 1.0f : skid);
        }

        /* Sons d'événements (avec anti-spam). */
        {
            static float prev_speed = 0.0f;
            if (crash_cooldown > 0.0f) crash_cooldown -= dt;
            if (prev_speed - speed > 240.0f * dt && speed > 30.0f && crash_cooldown <= 0.0f) {
                if (sfx) sfx_crash(sfx);
                crash_cooldown = 0.6f;
            }
            prev_speed = speed;

            if (race.countdown > 0.0f) {
                const int n = (int)(race.countdown - 0.5f);
                if (n != (int)countdown_last_int) {
                    countdown_last_int = (float)n;
                    if (sfx) sfx_countdown(sfx, n);
                }
            }
            if (race.cars[0].last_split > 0.0f) {
                race.cars[0].last_split = 0.0f;
                if (sfx) { if (race.cars[0].finished) sfx_win(sfx); else sfx_lap(sfx); }
            }
        }

        render_frame(ren, world, &race, player, font, parts, shake);
        SDL_RenderPresent(SDL_GetRenderer(win));
    }

    particles_destroy(parts);
    world_destroy(world);
    if (sfx) sfx_destroy(sfx);
    font_destroy(font);
    render_destroy(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
