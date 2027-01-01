#include <ctype.h>
#include <stdio.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
#include "pieces.h"

static unsigned char *img[128];
static int width[128], height[128];

void load_pieces(void) {
    for (const char *p = "PNBRQKpnbrqk"; *p; p++) {
        char path[64];
        int i = *p, channels;
        snprintf(path, sizeof path, "/pieces/classic/%c%c.png",
                 isupper(i) ? 'w' : 'b', toupper(i));
        img[i] = stbi_load(path, &width[i], &height[i], &channels, 4);
        if (!img[i]) printf("Cannot load %s\n", path);
    }
}

uint32_t piece_pixel(char p, int x, int y, int size, uint32_t back) {
    int i = p;
    if (!img[i]) return back;
    unsigned char *s = img[i] +
        4 * (y * height[i] / size * width[i] + x * width[i] / size);
    int a = s[3];                       // 0 = see-through
    uint32_t out = 0;
    for (int c = 0; c < 3; c++) {
        int b = (back >> (16 - 8 * c)) & 255;
        out |= (uint32_t)((s[c] * a + b * (255 - a)) / 255) << (16 - 8 * c);
    }
    return out;
}