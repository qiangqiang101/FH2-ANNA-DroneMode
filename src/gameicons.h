// The game's own controller button pictures, read from the game's files (nothing of the game's is
// in the mod): media\ui\textures\data_bound\ControllerIcons.zip in the game's Mount folder.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dronemode {

struct Icon {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;   // premultiplied BGRA (0xAARRGGBB), rows top down
};

// `zip_path`: the zip; `name`: an entry, like "Controller_A.swatchbin". False if it isn't there or
// isn't a picture as known (32 bits a pixel in 8 x 8 tiles).
bool load_icon(const std::wstring& zip_path, const char* name, Icon* out);

// The zip in the game's Mount folder (the platform's game_dir; "" if it isn't known).
std::wstring icons_zip(const wchar_t* game_dir);

// An entry of a zip of the game's (`name` as the zip has it), inflated; false if it isn't there.
bool zip_file(const std::wstring& zip_path, const char* name, std::vector<uint8_t>& out);

} // namespace dronemode
