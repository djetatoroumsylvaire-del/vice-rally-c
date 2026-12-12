#include "font.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>

#define GLYPH_W 5
#define GLYPH_H 7
#define GLYPH_STEP 6          /* 5 px + 1 px d'espacement */
#define ATLAS_COLS 16
#define ATLAS_ROWS 6          /* 96 glyphes : ASCII 32..127 */

/* Chaque glyphe = 7 lignes de 5 bits (bit 4 = colonne de gauche). */
static const unsigned short GLYPHS[95] = {
    0x0000, /* espace */
    0x4600, /* ! */
    0x2C00, /* " */
    0x7F60, /* # */
    0x6F40, /* $ */
    0x5AC0, /* % */
    0x6D80, /* & */
    0x2000, /* ' */
    0x2900, /* ( */
    0x0A40, /* ) */
    0x2E00, /* * */
    0x3C40, /* + */
    0x0C80, /* , */
    0x0F00, /* - */
    0x0800, /* . */
    0x2A80, /* / */
    0x3E20, /* 0 */
    0x2200, /* 1 */
    0x5C40, /* 2 */
    0x5440, /* 3 */
    0x2F00, /* 4 */
    0x5A80, /* 5 */
    0x7A80, /* 6 */
    0x4420, /* 7 */
    0x6A80, /* 8 */
    0x6A40, /* 9 */
    0x1100, /* : */
    0x0D00, /* ; */
    0x3100, /* < */
    0x0E00, /* = */
    0x4600, /* > */
    0x6C20, /* ? */
    0x6D20, /* @ */
    0x4AC0, /* A */
    0x6B80, /* B */
    0x7980, /* C */
    0x6B40, /* D */
    0x7980, /* E */
    0x7900, /* F */
    0x6A80, /* G */
    0x6F00, /* H */
    0x2A00, /* I */
    0x2900, /* J */
    0x6D40, /* K */
    0x7800, /* L */
    0x6600, /* M */
    0x6D00, /* N */
    0x6A80, /* O */
    0x7900, /* P */
    0x6AC0, /* Q */
    0x7980, /* R */
    0x6A80, /* S */
    0x2E00, /* T */
    0x7800, /* U */
    0x5600, /* V */
    0x7B00, /* W */
    0x4A80, /* X */
    0x4A40, /* Y */
    0x5A20, /* Z */
    0x2900, /* [ */
    0x5640, /* \ */
    0x0A40, /* ] */
    0x2400, /* ^ */
    0x0700, /* _ */
    0x4400, /* ` */
    0x4B00, /* a */
    0x7A00, /* b */
    0x6A00, /* c */
    0x6B00, /* d */
    0x7980, /* e */
    0x3900, /* f */
    0x6B80, /* g */
    0x7B00, /* h */
    0x2000, /* i */
    0x2600, /* j */
    0x6D40, /* k */
    0x7800, /* l */
    0x6E00, /* m */
    0x6D00, /* n */
    0x6A80, /* o */
    0x7900, /* p */
    0x6AC0, /* q */
    0x6B00, /* r */
    0x4A80, /* s */
    0x3A00, /* t */
    0x6A00, /* u */
    0x2600, /* v */
    0x7B00, /* w */
    0x4A80, /* x */
    0x4B40, /* y */
    0x5A20, /* z */
    0x2900, /* { */
    0x0800, /* | */
    0x0A40, /* } */
    0x2C00, /* ~ */
};

struct Font {
    SDL_Texture *atlas;
    int atlas_w, atlas_h;
};

Font *font_create(SDL_Renderer *ren)
{
    Font *f = calloc(1, sizeof *f);
    if (!f) return NULL;
    if (!ren) return NULL;

    const int w = ATLAS_COLS * GLYPH_STEP;
    const int h = ATLAS_ROWS * (GLYPH_H + 1);
    Uint32 *pixels = calloc((size_t)w * h, sizeof(Uint32));
    if (!pixels) { free(f); return NULL; }

    for (int g = 0; g < 95; ++g) {
        const int gx = (g % ATLAS_COLS) * GLYPH_STEP;
        const int gy = (g / ATLAS_COLS) * (GLYPH_H + 1);
        for (int row = 0; row < GLYPH_H; ++row) {
            const unsigned short bits = (unsigned short)(GLYPHS[g] >> ((GLYPH_H - 1 - row) * 5));
            for (int col = 0; col < GLYPH_W; ++col)
                if (bits & (0x10 >> col))
                    pixels[(size_t)(gy + row) * w + gx + col] = 0xFFFFFFFFu;
        }
    }

    f->atlas_w = w;
    f->atlas_h = h;
    SDL_Surface *surf = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_ABGR8888,
                                              pixels, w * (int)sizeof(Uint32));
    if (!surf) { free(pixels); free(f); return NULL; }
    f->atlas = SDL_CreateTextureFromSurface(ren, surf);
    SDL_DestroySurface(surf);
    free(pixels);
    if (!f->atlas) { free(f); return NULL; }
    SDL_SetTextureScaleMode(f->atlas, SDL_SCALEMODE_NEAREST);
    return f;
}

void font_destroy(Font *f)
{
    if (!f) return;
    if (f->atlas) SDL_DestroyTexture(f->atlas);
    free(f);
}

void font_draw(Font *f, SDL_Renderer *ren, float x, float y, const char *text, float scale,
               unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    if (!f || !f->atlas || !text) return;
    SDL_SetTextureColorMod(f->atlas, r, g, b);
    SDL_SetTextureAlphaMod(f->atlas, a);
    const SDL_FRect src = { 0, 0, (float)GLYPH_W, (float)GLYPH_H };
    float pen = x;
    for (const char *p = text; *p; ++p) {
        const unsigned char c = (unsigned char)*p;
        if (c == ' ') { pen += GLYPH_STEP * scale; continue; }
        if (c < 33 || c > 127) continue;
        const int gi = c - 33;
        const SDL_FRect dst = { pen, y, (float)GLYPH_W * scale, (float)GLYPH_H * scale };
        const SDL_FRect tile = {
            (float)((gi % ATLAS_COLS) * GLYPH_STEP),
            (float)((gi / ATLAS_COLS) * (GLYPH_H + 1)),
            (float)GLYPH_W, (float)GLYPH_H
        };
        SDL_RenderTexture(ren, f->atlas, &tile, &dst);
        pen += GLYPH_STEP * scale;
    }
    (void)src;
}

float font_width(const char *text, float scale)
{
    return (float)(text ? strlen(text) : 0) * GLYPH_STEP * scale;
}
