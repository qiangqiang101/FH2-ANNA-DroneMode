// The drone's text in the game's language (see lang.h).
#include "lang.h"

#include "dronemode_l10n.inc"

#include <windows.h>

#include <atomic>
#include <cstring>

namespace dronemode {
namespace {

std::atomic<const FH2ModApi*> g_api{nullptr};
std::atomic<FH2Mod*> g_mod{nullptr};

// The language text is looked up in ("en", "pt-BR", "zh-Hant"...), or "en" before API 10.
const char* tag() {
    const FH2ModApi* api = g_api.load();
    const char* t        = FH2_L10N_HAS(api, language) ? api->language() : nullptr;
    return t && *t ? t : "en";
}

bool is(const char* t, const char* lang) {   // "zh-Hant" is "zh", "pt-BR" is "pt"
    const size_t n = std::strlen(lang);
    return !std::strncmp(t, lang, n) && (t[n] == 0 || t[n] == '-');
}

} // namespace

void lang_init(const FH2ModApi* api, FH2Mod* mod) {
    g_api = api;
    g_mod = mod;
    FH2_ADD_TRANSLATIONS(api, mod, dronemode_translations);
}

const FH2ModApi* l10n_api() { return g_api.load(); }
FH2Mod* l10n_mod() { return g_mod.load(); }

int lang_index() {
    unsigned h = 2166136261u;   // the tag's text, hashed (FNV-1a)
    for (const char* p = tag(); *p; ++p) h = (h ^ static_cast<unsigned char>(*p)) * 16777619u;
    return static_cast<int>(h & 0x7FFFFFFF);
}

const wchar_t* lang_font() {
    const char* t = tag();
    if (is(t, "zh")) return L"Microsoft JhengHei UI";
    if (is(t, "ja")) return L"Yu Gothic UI Semibold";
    if (is(t, "ko")) return L"Malgun Gothic";
    return L"Segoe UI Semibold";
}

std::wstring wide(const char* utf8) {
    if (!utf8 || !*utf8) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w.data(), n);
    return w;
}

} // namespace dronemode
