#ifndef OFFROAD_FONT_H
#define OFFROAD_FONT_H

/* Police bitmap 5x7 dessinee en code : zero asset externe.
   Rendu via SDL_RenderTexture avec une texture-atlas generee a l'init. */
typedef struct SDL_Renderer SDL_Renderer;
typedef struct Font Font;

Font *font_create(SDL_Renderer *ren);
void font_destroy(Font *f);
/* ren = renderer passe a font_create. */
void font_draw(Font *f, SDL_Renderer *ren, float x, float y, const char *text,
               float scale, unsigned char r, unsigned char g, unsigned char b,
               unsigned char a);
float font_width(const char *text, float scale);

#endif
