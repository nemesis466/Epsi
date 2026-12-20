#ifndef GFX_H
#define GFX_H
#include <stdint.h>

#define SCREEN_W 1920
#define SCREEN_H 1080

int  gfx_init(void);                 /* 0 = ok */
void gfx_rect(int x, int y, int w, int h, uint32_t argb);
void gfx_text(int x, int y, int scale, uint32_t argb, const char *s);
int  gfx_text_width(int scale, const char *s);
void gfx_flip(void);                 /* показать кадр и перейти к следующему буферу */
#endif
