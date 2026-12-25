#include "BookOrbitHomeTextCheck.h"

#ifdef SIMULATOR
#include <Logging.h>

#include <algorithm>
#include <string>
#include <vector>

#include "components/themes/BaseTheme.h"

namespace BookOrbitHomeTextCheck {
namespace {
struct Ink {
  Rect rect;
  std::string what;
};
bool active = false;
Rect bounds{0, 0, 0, 0};
std::string tileName;
std::vector<Ink> inks;

bool overlap(const Rect& a, const Rect& b) {
  return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}
}  // namespace

void begin(const Rect& tile, const char* name) {
  active = true;
  bounds = tile;
  tileName = name;
  inks.clear();
}

void add(const Rect& ink, const char* what) {
  if (!active || ink.width <= 0 || ink.height <= 0) return;
  // Three pixels clear of the frame, which the text would otherwise touch.
  constexpr int kClear = 3;
  if (ink.x < bounds.x + kClear || ink.y < bounds.y + kClear || ink.x + ink.width > bounds.x + bounds.width - kClear ||
      ink.y + ink.height > bounds.y + bounds.height - kClear) {
    LOG_INF("HOME", "OVERFLOW %s %dx%d: '%s' at %d,%d %dx%d leaves the tile", tileName.c_str(), bounds.width,
            bounds.height, what, ink.x - bounds.x, ink.y - bounds.y, ink.width, ink.height);
  }
  for (const Ink& other : inks) {
    if (!overlap(ink, other.rect)) continue;
    LOG_INF("HOME", "OVERFLOW %s %dx%d: '%s' runs into '%s'", tileName.c_str(), bounds.width, bounds.height, what,
            other.what.c_str());
  }
  inks.push_back({ink, what});
}

void end() { active = false; }
}  // namespace BookOrbitHomeTextCheck
#endif
