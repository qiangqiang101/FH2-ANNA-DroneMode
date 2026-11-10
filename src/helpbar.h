// The drone's button help: a bar at the bottom of the screen, as the game's photo mode has.
#pragma once

#include "dronemode.h"

namespace dronemode {

// Its window's thread (once). `game_dir`: the game's Mount folder, for its button pictures; `log`:
// a line for the log (how they loaded), from that thread.
void helpbar_start(const wchar_t* game_dir, void (*log)(const char* line));
// Any thread: it follows within a few frames. `flying`: the drone has the screen (the game's HUD
// is hidden); `help`: the button help shows too.
void helpbar_show(bool flying, bool help);
// The radio's station and what's playing (UTF-8), popped up for a few seconds while it flies, as
// the game's HUD does when the station or the song changes. Any thread.
void helpbar_radio(const char* station, const char* track, const char* artist);
// A keyboard mod's keys to show instead of the pad's buttons (dronemode.h), or null. Any thread.
void helpbar_keys(const DroneModeHelpKeys* keys);

} // namespace dronemode
