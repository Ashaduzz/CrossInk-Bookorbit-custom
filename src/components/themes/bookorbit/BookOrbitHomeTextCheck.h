#pragma once

#ifdef SIMULATOR
struct Rect;

// The simulator's check that a tile's words, figures, icons and covers stay inside it and
// clear of each other: it logs "OVERFLOW" lines, which the home_tile_text scenario looks for.
// BookOrbitHomeTiles reports what it draws between begin() and end().
namespace BookOrbitHomeTextCheck {
void begin(const Rect& tile, const char* name);
void add(const Rect& ink, const char* what);
void end();
}  // namespace BookOrbitHomeTextCheck
#endif
