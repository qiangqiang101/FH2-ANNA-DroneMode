// The game's HUD font (Anthem_B), read from the game's files (nothing of the game's is in the mod):
// media\ui\Fonts.zip in the game's Mount folder.
#pragma once

#include <string>
#include <vector>

namespace dronemode {

// Loads it (once; false if it isn't there or isn't as known). `game_dir`: the game's Mount folder.
bool font_load(const wchar_t* game_dir);

// It has every character of `text`.
bool font_has(const std::wstring& text);

// `text`'s width at `size` (its em, in pixels), kerned.
float font_width(const std::wstring& text, float size);

// `text`'s glyphs as triangles (x, y, three a triangle) at `size`, its first glyph's origin at
// (0, 0), y down; and how far out from them the glyphs' edges are (the triangles are inset).
void font_triangles(const std::wstring& text, float size, std::vector<float>* xy, float* grow);

constexpr float kFontAscent = 0.965f;   // of the em, above the baseline

} // namespace dronemode
