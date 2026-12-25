#pragma once

class GfxRenderer;

namespace BookType {
inline int titleFont(const GfxRenderer&, int bookFontId, const char*) { return bookFontId; }
}  // namespace BookType
