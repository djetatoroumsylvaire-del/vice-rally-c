#include "font.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>

#define GLYPH_W 5
#define GLYPH_H 7
#define GLYPH_STEP 6          /* 5 px + 1 px d'espacement */
#define ATLAS_COLS 16
#define ATLAS_ROWS 6          /* 96 glyphes : ASCII 32..127 */

/* Chaque glyphe = 7 lignes de 5 bits (bit 4 = colonne de gauche), 35 bits au total. */
static const unsigned long long GLYPHS[95] = {
    0x0108421004ull, 0x0294000000ull, 0x0295F57D4Aull, 0x011F4717C4ull, 0x0672222273ull, 0x032544524Dull,
    0x0108000000ull, 0x0088842082ull, 0x0208210888ull, 0x0009575480ull, 0x00084F9080ull, 0x0000021100ull,
    0x00000F8000ull, 0x0000000004ull, 0x0044222110ull, 0x03A33AE62Eull, 0x011842108Eull, 0x03A211111Full,
    0x07C441062Eull, 0x008CA97C42ull, 0x07E1E0862Eull, 0x01910F462Eull, 0x07C2221084ull, 0x03A317462Eull,
    0x03A317844Cull, 0x0008401080ull, 0x0008401088ull, 0x0088882082ull, 0x0001F07C00ull, 0x0208208888ull,
    0x03A2111004ull, 0x03A37ADE0Eull, 0x011518FE31ull, 0x07A31F463Eull, 0x03A308422Eull, 0x07A318C63Eull,
    0x07E10F421Full, 0x07E10F4210ull, 0x03A30BC62Eull, 0x04631FC631ull, 0x038842108Eull, 0x01C4210A4Cull,
    0x04654C5251ull, 0x042108421Full, 0x04775AC631ull, 0x047359C631ull, 0x03A318C62Eull, 0x07A31F4210ull,
    0x03A318D64Dull, 0x07A31F5251ull, 0x03E107043Eull, 0x07C8421084ull, 0x046318C62Eull, 0x046318C544ull,
    0x04631AD6AAull, 0x0462A22A31ull, 0x0462A21084ull, 0x07C222221Full, 0x0188421086ull, 0x0410820841ull,
    0x030842108Cull, 0x0115100000ull, 0x000000001Full, 0x0208000000ull, 0x0000E0BE2Full, 0x0421E8C63Eull,
    0x0000F8420Full, 0x0042F8C62Full, 0x0000E8FE0Eull, 0x01928E2108ull, 0x001F18BC3Eull, 0x0421E8C631ull,
    0x0100421084ull, 0x0080210A4Cull, 0x04212A6292ull, 0x030842108Eull, 0x0001AAD631ull, 0x0001E8C631ull,
    0x0000E8C62Eull, 0x0001E8C7D0ull, 0x0000F8C5E1ull, 0x00016CC210ull, 0x0000F8383Eull, 0x0211C42126ull,
    0x000118C62Full, 0x000118C544ull, 0x000118D6AAull, 0x0001151151ull, 0x000118BC3Eull, 0x0001F1111Full,
    0x0088441082ull, 0x0108421084ull, 0x0208411088ull, 0x0000990000ull, 0x0000000000ull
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
            const unsigned long long bits = GLYPHS[g] >> ((GLYPH_H - 1 - row) * 5);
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
