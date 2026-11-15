// The drone's text in the game's language, through the platform's translations (API 10, platform
// 2.9.0): l10n/*.po, built in as src/dronemode_l10n.inc (docs/translating.md in the platform). On
// an older platform it's all English.
//
// Text is marked where it's used, so platform/tools/l10n/extract.py finds it:
//     FH2_TR(dronemode::l10n_api(), dronemode::l10n_mod(), "row.InvertLook.label", "Drone: invert look")
// When you add or change one, run (from the repo):
//     python platform/tools/l10n/extract.py --domain ANNADroneMode src
//     python platform/tools/l10n/po2inc.py src/dronemode_l10n.inc dronemode_translations l10n/*.po
#pragma once

#include "fh2mod.h"
#include "fh2mod_l10n.h"

#include <string>

namespace dronemode {

// Right after register_mod: hands the platform the translations.
void lang_init(const FH2ModApi* api, FH2Mod* mod);
const FH2ModApi* l10n_api();
FH2Mod* l10n_mod();

std::wstring wide(const char* utf8);

int lang_index();            // the language now, as a number that changes with it (for redrawing)
const wchar_t* lang_font();  // a Windows font with its letters, for the help bar

} // namespace dronemode
