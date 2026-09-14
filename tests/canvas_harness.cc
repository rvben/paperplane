#include "canvas.h"
#include <cassert>
#include <cstdio>
int main() {
  clear();
  pixel(0, 0, BLACK);
  pixel(1, 0, WHITE);
  pixel(2, 0, YELLOW);
  pixel(3, 0, RED);
  assert(fb[0] == 0x1b);
  for (int y = -5; y < 306; y++)
    for (int x = -5; x < 406; x++)
      pixel(x, y, (x + y) & 3);
  chrome("Make room to focus.", "OK start/cancel  |  Hold OK: 5 / 25 min", 2);
  rect(16, 78, 368, 125, YELLOW);
  text(78, 74, "25:00", 86);
  text(20, 218, "Your next small masterpiece starts here.", 22);
  text(20, 248, "Minute updates. Sound at the finish.", 14);
  FILE *f = fopen("runtime/focus.bin", "wb");
  fwrite(fb, 1, 30000, f);
  fclose(f);
  return 0;
}
