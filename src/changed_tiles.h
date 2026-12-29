#pragma once
// Sends only the parts of a picture that differ from what the screen already
// shows. The screen is split into tiles, and a short fingerprint of each is
// kept, so no second copy of the picture is needed.
#include <stdint.h>

static constexpr int TILE_W = 16, TILE_H = 8, TILE_COLS = 240 / TILE_W, TILE_ROWS = 240 / TILE_H;

struct TileMemory {
  bool known = false;
  uint32_t print[TILE_ROWS][TILE_COLS] = {};
};

// strip holds rows top .. top+rows-1, 240 pixels wide. send(x, y, w, h) is
// called for each run of changed tiles. The caller sets known once a whole
// picture has gone through.
template <typename Send>
static void changedTiles(TileMemory &m, const uint16_t *strip, int top, int rows, Send send) {
  for (int y = top; y < top + rows; y += TILE_H) {
    int from = -1;
    for (int col = 0; col <= TILE_COLS; col++) {
      bool changed = false;
      if (col < TILE_COLS) {
        uint32_t h = 2166136261u;
        for (int r = 0; r < TILE_H; r++) {
          const uint16_t *p = strip + (y - top + r) * 240 + col * TILE_W;
          for (int i = 0; i < TILE_W; i++) h = (h ^ p[i]) * 16777619u;
        }
        uint32_t &old = m.print[y / TILE_H][col];
        changed = !m.known || h != old;
        old = h;
      }
      if (changed && from < 0) from = col;
      else if (!changed && from >= 0) {
        send(from * TILE_W, y, (col - from) * TILE_W, TILE_H);
        from = -1;
      }
    }
  }
}
