#pragma once
#include <cstdint>
constexpr int BLACK = 0, WHITE = 1, YELLOW = 2, RED = 3;
extern uint8_t fb[30000];
void clear(int c = WHITE);
void pixel(int x, int y, int c);
void rect(int x, int y, int w, int h, int c);
void line(int x, int y, int xx, int yy, int c, int width = 1);
void circle(int x, int y, int r, int c);
void text(int x, int y, const char *s, int size = 22, int c = BLACK);
void chrome(const char *title, const char *hint, int page);
