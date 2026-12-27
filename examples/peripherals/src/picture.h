// The test picture: a white frame, colour bars, and a chip symbol.  RGB565.
#pragma once
#include <stdint.h>

static const int WIDTH = 64, HEIGHT = 48, LEFT = 20, TOP = 30;  // where it goes on the display

static uint16_t rgb(uint32_t c) { return (c >> 8 & 0xf800) | (c >> 5 & 0x07e0) | (c >> 3 & 0x1f); }

static uint16_t pixel(int x, int y) {
  static const uint32_t bars[] = {0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff};
  if (x == 0 || y == 0 || x == WIDTH - 1 || y == HEIGHT - 1) return rgb(0xffffff);
  bool body = x >= 22 && x < 42 && y >= 14 && y < 34, dot = x >= 25 && x < 28 && y >= 17 && y < 20;
  bool legs = y >= 14 && y < 34 && y % 4 < 2 && x >= 18 && x < 46;
  if (dot) return rgb(0xffffff);
  if (body) return rgb(0x202020);
  if (legs) return rgb(0xc0c0c0);
  return rgb(bars[(x - 1) * 6 / (WIDTH - 2)]);
}
