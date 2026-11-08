// The drone's text in the game's language (as FH2 ANNA's lang.cpp: the text language the game or
// Extra Options chose, read from the game's string tables' manager).
#pragma once

#include <cstdint>
#include <string>

namespace dronemode {

// The ini the language seen last is kept in (for what's written before the game has a language:
// the Mods page row, ANNA's entry as it's added): from fh2mod_init.
void lang_init(const std::wstring& ini);
void lang_set_base(uint8_t* game_base);   // once the game's code is up: from then on the game's language

// `english` in the language now (or the one seen last, before the game has one); itself when
// there's no translation.
const char* tr(const char* english);
std::wstring wide(const char* utf8);

int lang_index();            // the language now: -1 English, else an index of its own
const wchar_t* lang_font();  // a font with its letters, for the help bar

} // namespace dronemode
