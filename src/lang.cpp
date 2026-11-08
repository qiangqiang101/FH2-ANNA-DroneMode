// The drone's text in the game's language (as FH2 ANNA's lang.cpp).
//
// The language: the string tables' manager ([game+0x3662990]) has the text language's code, an
// MSVC std::string ("EN", "DE", "CHT"...), at +0x30 (as Extra Options reads it). Czech and
// Hungarian stay English, as the game's own text does there (and FH2 ANNA's).
#include "lang.h"

#include <windows.h>

#include <atomic>
#include <cstring>

namespace dronemode {
namespace {

constexpr uintptr_t RVA_STRINGS = 0x3662990;

// The languages, in the table's order (English is the key itself; GB is English).
const char* const kCodes[] = {"BR", "DE", "FR", "ES", "MX", "IT", "JP", "KO", "CHT", "CZ", "HU", "PL", "RU", "NL"};
constexpr int kLangs       = sizeof kCodes / sizeof kCodes[0];

struct Text {
    const char* en;
    const char* t[kLangs];
};

// clang-format off
const Text kTexts[] = {
{"Drone Mode", {"Modo drone", "Drohnenmodus", "Mode drone", "Modo dron", "Modo dron", "Modalità drone", "ドローンモード", "드론 모드", "無人機模式", "Režim dronu", "Drón mód", "Tryb drona", "Режим дрона", "Dronemodus"}},
{"Move", {"Mover", "Bewegen", "Déplacer", "Mover", "Mover", "Muovi", "移動", "이동", "移動", "Pohyb", "Mozgás", "Ruch", "Движение", "Bewegen"}},
{"Look", {"Olhar", "Umsehen", "Regarder", "Mirar", "Mirar", "Guarda", "視点", "시점", "視角", "Rozhlížení", "Nézelődés", "Rozglądanie", "Обзор", "Rondkijken"}},
{"Down / Up", {"Descer / Subir", "Runter / Hoch", "Descendre / Monter", "Bajar / Subir", "Bajar / Subir", "Giù / Su", "下降 / 上昇", "하강 / 상승", "下降 / 上升", "Dolů / Nahoru", "Le / Fel", "W dół / W górę", "Вниз / Вверх", "Omlaag / Omhoog"}},
{"Faster", {"Mais rápido", "Schneller", "Plus vite", "Más rápido", "Más rápido", "Più veloce", "高速", "빠르게", "加速", "Rychleji", "Gyorsabban", "Szybciej", "Быстрее", "Sneller"}},
{"Zoom", {"Zoom", "Zoom", "Zoom", "Zoom", "Zoom", "Zoom", "ズーム", "줌", "縮放", "Přiblížení", "Nagyítás", "Przybliżenie", "Зум", "Zoomen"}},
{"Back to Car", {"Voltar ao carro", "Zurück zum Auto", "Retour à la voiture", "Volver al coche", "Volver al auto", "Torna all'auto", "車に戻る", "차로 돌아가기", "返回車輛", "Zpět k autu", "Vissza az autóhoz", "Wróć do samochodu", "К машине", "Terug naar auto"}},
{"Radio Off", {"Rádio desligado", "Radio aus", "Radio éteinte", "Radio apagada", "Radio apagado", "Radio spenta", "ラジオオフ", "라디오 끄기", "關閉電台", "Rádio vypnuto", "Rádió ki", "Radio wyłączone", "Радио выключено", "Radio uit"}},
{"Radio", {"Rádio", "Radio", "Radio", "Radio", "Radio", "Radio", "ラジオ", "라디오", "電台", "Rádio", "Rádió", "Radio", "Радио", "Radio"}},
{"Look at Car", {"Olhar para o carro", "Auto anvisieren", "Viser la voiture", "Mirar al coche", "Mirar al auto", "Guarda l'auto", "車を注視", "차 바라보기", "注視車輛", "Sledovat auto", "Autó követése", "Patrz na samochód", "Смотреть на машину", "Kijk naar auto"}},
{"Hide UI", {"Ocultar interface", "UI ausblenden", "Masquer l'interface", "Ocultar interfaz", "Ocultar interfaz", "Nascondi interfaccia", "UIを非表示", "UI 숨기기", "隱藏介面", "Skrýt rozhraní", "Felület elrejtése", "Ukryj interfejs", "Скрыть интерфейс", "UI verbergen"}},
{"Exit", {"Sair", "Beenden", "Quitter", "Salir", "Salir", "Esci", "終了", "나가기", "離開", "Konec", "Kilépés", "Wyjdź", "Выход", "Afsluiten"}},
{"Drone: invert look", {"Drone: inverter olhar", "Drohne: Blick umkehren", "Drone : inverser le regard", "Dron: invertir vista", "Dron: invertir vista", "Drone: inverti visuale", "ドローン: 視点を反転", "드론: 시점 반전", "無人機：反轉視角", "Dron: obrátit pohled", "Drón: nézet megfordítása", "Dron: odwróć rozglądanie", "Дрон: инверсия обзора", "Drone: kijken omkeren"}},
{"Drone: collide with the world", {"Drone: colidir com o mundo", "Drohne: Kollision mit der Welt", "Drone : collisions avec le décor", "Dron: colisionar con el mundo", "Dron: colisionar con el mundo", "Drone: collisioni con il mondo", "ドローン: 地形との衝突", "드론: 지형 충돌", "無人機：與場景碰撞", "Dron: kolize se světem", "Drón: ütközés a világgal", "Dron: kolizje z otoczeniem", "Дрон: столкновения с миром", "Drone: botsen met de wereld"}},
{"Off: the drone flies through the ground and buildings.",
 {"Desligado: o drone atravessa o chão e os prédios.", "Aus: Die Drohne fliegt durch Boden und Gebäude.", "Désactivé : le drone traverse le sol et les bâtiments.",
  "Desactivado: el dron atraviesa el suelo y los edificios.", "Desactivado: el dron atraviesa el suelo y los edificios.", "Disattivato: il drone attraversa il terreno e gli edifici.",
  "オフ: ドローンが地面や建物をすり抜けます。", "끄기: 드론이 지면과 건물을 통과합니다.", "關閉：無人機會穿過地面和建築物。",
  "Vypnuto: dron proletí zemí i budovami.", "Ki: a drón átrepül a talajon és az épületeken.", "Wyłączone: dron przelatuje przez ziemię i budynki.",
  "Выкл.: дрон пролетает сквозь землю и здания.", "Uit: de drone vliegt door de grond en gebouwen."}},
{"Right stick up looks down while flying the drone.",
 {"Com o drone, o analógico direito para cima olha para baixo.", "Mit der Drohne schaut der rechte Stick nach oben nach unten.", "Avec le drone, le stick droit vers le haut regarde vers le bas.",
  "Con el dron, el stick derecho hacia arriba mira hacia abajo.", "Con el dron, la palanca derecha hacia arriba mira hacia abajo.", "Con il drone, la levetta destra in su guarda in giù.",
  "ドローン操作中、右スティックを上に倒すと下を向きます。", "드론 비행 중 오른쪽 스틱을 위로 하면 아래를 봅니다.", "操作無人機時，右類比搖桿向上會往下看。",
  "S dronem se pravou páčkou nahoru díváte dolů.", "Drónnal a jobb kar felfelé lefelé néz.", "Z dronem prawa gałka w górę patrzy w dół.",
  "В режиме дрона правый стик вверх смотрит вниз.", "Met de drone kijkt de rechterstick omhoog naar beneden."}},
};
// clang-format on

bool english_there(int i) { return !std::strcmp(kCodes[i], "CZ") || !std::strcmp(kCodes[i], "HU"); }

std::wstring g_ini;
std::atomic<int> g_saved{-1};          // the language last seen (an index, -1 English), from the ini
std::atomic<uint8_t*> g_base{nullptr};

template <class T> bool peek(const void* p, T* out) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!p || VirtualQuery(p, &mbi, sizeof mbi) != sizeof mbi || mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
        static_cast<const char*>(p) + sizeof(T) > static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize)
        return false;
    std::memcpy(out, p, sizeof(T));
    return true;
}

// The game's text language: an index into kCodes, -1 English, -2 not known yet.
int game_language() {
    uint8_t* base = g_base.load();
    uint8_t* manager;
    struct {
        char text[16];
        std::size_t count, capacity;
    } name;
    if (!base || !peek(base + RVA_STRINGS, &manager) || !peek(manager + 0x30, &name)) return -2;
    if (name.capacity != 15 || name.count < 2 || name.count > 3 || name.text[name.count]) return -2;
    for (int i = 0; i < kLangs; ++i)
        if (!_stricmp(name.text, kCodes[i])) return english_there(i) ? -1 : i;
    return -1;   // EN, GB, DEV, LOC
}

int language() {
    const int now = game_language();
    if (now == -2) return g_saved.load();
    if (now != g_saved.exchange(now) && !g_ini.empty())   // for the Mods page and ANNA's entry next time
        WritePrivateProfileStringW(L"Language", L"Last", now < 0 ? L"EN" : wide(kCodes[now]).c_str(), g_ini.c_str());
    return now;
}

} // namespace

void lang_init(const std::wstring& ini) {
    g_ini           = ini;
    wchar_t code[8] = {};
    GetPrivateProfileStringW(L"Language", L"Last", L"EN", code, 8, ini.c_str());
    int saved = -1;
    for (int i = 0; i < kLangs; ++i)
        if (!_wcsicmp(code, wide(kCodes[i]).c_str()) && !english_there(i)) saved = i;
    g_saved = saved;
}

void lang_set_base(uint8_t* game_base) { g_base = game_base; }

const char* tr(const char* english) {
    if (!english) return english;
    const int l = language();
    if (l < 0) return english;
    for (const Text& t : kTexts)
        if (!std::strcmp(t.en, english)) return t.t[l];
    return english;
}

int lang_index() { return language(); }

const wchar_t* lang_font() {
    const int l = language();
    if (l < 0) return L"Segoe UI Semibold";
    const char* code = kCodes[l];
    if (!std::strcmp(code, "CHT")) return L"Microsoft JhengHei UI";
    if (!std::strcmp(code, "JP")) return L"Yu Gothic UI Semibold";
    if (!std::strcmp(code, "KO")) return L"Malgun Gothic";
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
