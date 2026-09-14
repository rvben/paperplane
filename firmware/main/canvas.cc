#include "canvas.h"
#include "fonts.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(ESP_PLATFORM)
#include "esp_attr.h"
EXT_RAM_BSS_ATTR
#endif
uint8_t fb[30000];
void clear(int c) { memset(fb, c * 85, sizeof(fb)); }
void pixel(int x, int y, int c) {
  if (x < 0 || x >= 400 || y < 0 || y >= 300)
    return;
  int i = y * 100 + x / 4, s = 6 - (x % 4) * 2;
  fb[i] = (fb[i] & ~(3 << s)) | ((c & 3) << s);
}
void rect(int x, int y, int w, int h, int c) {
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++)
      pixel(xx, yy, c);
}
void line(int x, int y, int xx, int yy, int c, int width) {
  int dx = abs(xx - x), sx = x < xx ? 1 : -1, dy = -abs(yy - y),
      sy = y < yy ? 1 : -1, e = dx + dy;
  while (true) {
    rect(x, y, width, width, c);
    if (x == xx && y == yy)
      break;
    int e2 = 2 * e;
    if (e2 >= dy) {
      e += dy;
      x += sx;
    }
    if (e2 <= dx) {
      e += dx;
      y += sy;
    }
  }
}
void circle(int x, int y, int r, int c) {
  for (int yy = -r; yy <= r; yy++)
    for (int xx = -r; xx <= r; xx++)
      if (xx * xx + yy * yy <= r * r)
        pixel(x + xx, y + yy, c);
}
void text(int x, int y, const char *s, int size, int c) {
  const uint8_t *data = font22;
  const Glyph *glyph = glyph22;
  int h = 27;
  if (size == 14) {
    data = font14;
    glyph = glyph14;
    h = 19;
  } else if (size == 38) {
    data = font38;
    glyph = glyph38;
    h = 43;
  } else if (size == 86) {
    data = font86;
    glyph = glyph86;
    h = 91;
  }
  for (; *s; s++) {
    int n = (unsigned char)*s;
    if (n < 32 || n > 126)
      n = '?';
    auto g = glyph[n - 32];
    int stride = (g.width + 7) / 8;
    for (int yy = 0; yy < h; yy++)
      for (int xx = 0; xx < g.width; xx++)
        if (data[g.offset + yy * stride + xx / 8] & (1 << (7 - xx % 8)))
          pixel(x + xx, y + yy, c);
    x += g.width;
  }
}
void chrome(const char *title, const char *hint, int page) {
  clear();
  text(16, 8, title, 38);
  line(16, 62, 384, 62, BLACK, 2);
  line(16, 272, 384, 272, BLACK);
  text(16, 279, hint, 14);
  char n[24];
  snprintf(n, sizeof(n), "%d/8", page + 1);
  text(353, 278, n, 14);
}
