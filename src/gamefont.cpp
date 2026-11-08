// The game's HUD font (see gamefont.h).
//
// Anthem_B.vfont, in media\ui\Fonts.zip: the font's name at 0, the glyphs' count at 0x80 and the
// kerning pairs' at 0x8C; from 0xC0 a 28-byte record each glyph (code point, advance: a float, of
// the em; its vertices' and indices' counts); then the kerning pairs (12 bytes: left, right, a float
// of the em); then the glyphs' count again and each glyph's triangles (code point, vertex and index
// counts, the vertices: four half floats each, then the indices: u16s).
//
// A glyph's triangles are those inside it (a vertex's 4th half 1, its 3rd 0), inset from its edges
// by kGrow of the em, and a band round them that the game's shader fades its edges in (the others:
// a negative x there marks a curve's). Here the inside's triangles are drawn and grown by kGrow,
// which makes the edges the game's. x is 0.5 of the em to the right; y is up from the baseline.
#include "gamefont.h"
#include "gameicons.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace dronemode {
namespace {

constexpr float kGrow = 0.0283f;

struct Glyph {
    float advance = 0;
    std::vector<float> xy;   // the inside's triangles, in the em: x right, y up from the baseline
};
std::unordered_map<uint32_t, Glyph> g_glyphs;
std::unordered_map<uint64_t, float> g_kerning;   // (left << 32 | right) -> of the em
bool g_loaded = false;

uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
float f32(const uint8_t* p) {
    float f;
    std::memcpy(&f, p, 4);
    return f;
}
float half(const uint8_t* p) {
    const uint16_t h = static_cast<uint16_t>(p[0] | p[1] << 8);
    const int sign = h >> 15, exp = (h >> 10) & 31, man = h & 1023;
    float v;
    if (exp == 0)
        v = std::ldexp(static_cast<float>(man), -24);
    else if (exp == 31)
        v = man ? NAN : INFINITY;
    else
        v = std::ldexp(static_cast<float>(man | 1024), exp - 25);
    return sign ? -v : v;
}

bool parse(const std::vector<uint8_t>& d) {
    const size_t n = d.size();
    if (n < 0xC0 || std::memcmp(d.data(), "Anthem_B", 8)) return false;
    const uint32_t count = u32(&d[0x80]), kerns = u32(&d[0x8C]);
    if (!count || count > 4096 || kerns > 65536) return false;
    size_t at = 0xC0;
    if (at + static_cast<size_t>(count) * 28 > n) return false;
    std::unordered_map<uint32_t, float> advance;
    for (uint32_t k = 0; k < count; ++k, at += 28) advance[u32(&d[at])] = f32(&d[at + 4]);
    if (at + static_cast<size_t>(kerns) * 12 + 4 > n) return false;
    for (uint32_t k = 0; k < kerns; ++k, at += 12) g_kerning[static_cast<uint64_t>(u32(&d[at])) << 32 | u32(&d[at + 4])] = f32(&d[at + 8]);
    if (u32(&d[at]) != count) return false;
    at += 4;
    for (uint32_t k = 0; k < count; ++k) {
        if (at + 12 > n) return false;
        const uint32_t cp = u32(&d[at]), nv = u32(&d[at + 4]), ni = u32(&d[at + 8]);
        at += 12;
        if (nv > 65536 || ni > 196608 || at + static_cast<size_t>(nv) * 8 + static_cast<size_t>(ni) * 2 > n) return false;
        const uint8_t* v   = &d[at];
        const uint8_t* idx = &d[at + static_cast<size_t>(nv) * 8];
        at += static_cast<size_t>(nv) * 8 + static_cast<size_t>(ni) * 2;
        Glyph& g  = g_glyphs[cp];
        g.advance = advance.count(cp) ? advance[cp] : 0;
        auto inside = [&](unsigned i) { return half(v + i * 8 + 4) == 0 && std::fabs(half(v + i * 8 + 6) - 1) < 1e-3f; };
        for (uint32_t t = 0; t + 2 < ni; t += 3) {
            unsigned i[3];
            bool ok = true;
            for (int c = 0; c < 3; ++c) {
                i[c] = idx[(t + c) * 2] | idx[(t + c) * 2 + 1] << 8;
                ok   = ok && i[c] < nv && inside(i[c]);
            }
            if (!ok) continue;
            for (int c = 0; c < 3; ++c) g.xy.push_back(half(v + i[c] * 8) - 0.5f), g.xy.push_back(half(v + i[c] * 8 + 2));
        }
    }
    return at == n;
}

} // namespace

bool font_load(const wchar_t* game_dir) {
    static bool tried = false;
    if (tried) return g_loaded;
    tried = true;
    if (!game_dir || !*game_dir) return false;
    std::wstring zip(game_dir);
    if (zip.back() != L'\\' && zip.back() != L'/') zip += L'\\';
    zip += L"media\\ui\\Fonts.zip";
    std::vector<uint8_t> d;
    g_loaded = zip_file(zip, "Anthem_B.vfont", d) && parse(d) && g_glyphs.count(L'A');
    if (!g_loaded) g_glyphs.clear(), g_kerning.clear();
    return g_loaded;
}

bool font_has(const std::wstring& text) {
    if (!g_loaded) return false;
    for (wchar_t c : text)
        if (!g_glyphs.count(c)) return false;
    return true;
}

float font_width(const std::wstring& text, float size) {
    float x       = 0;
    uint32_t prev = 0;
    for (wchar_t c : text) {
        auto it = g_glyphs.find(c);
        if (it == g_glyphs.end()) continue;
        if (prev) {
            auto k = g_kerning.find(static_cast<uint64_t>(prev) << 32 | c);
            if (k != g_kerning.end()) x += k->second;
        }
        x += it->second.advance, prev = c;
    }
    return x * size;
}

void font_triangles(const std::wstring& text, float size, std::vector<float>* xy, float* grow) {
    xy->clear();
    *grow         = kGrow * size;
    float x       = 0;
    uint32_t prev = 0;
    for (wchar_t c : text) {
        auto it = g_glyphs.find(c);
        if (it == g_glyphs.end()) continue;
        if (prev) {
            auto k = g_kerning.find(static_cast<uint64_t>(prev) << 32 | c);
            if (k != g_kerning.end()) x += k->second;
        }
        const std::vector<float>& g = it->second.xy;
        for (size_t i = 0; i + 1 < g.size(); i += 2) xy->push_back((x + g[i]) * size), xy->push_back(-g[i + 1] * size);
        x += it->second.advance, prev = c;
    }
}

} // namespace dronemode
