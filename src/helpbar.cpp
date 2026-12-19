// The drone's button help, as the game's photo mode shows its own (UI.zip:
// Resources/Anthem/Global_DefaultStyles.xaml's ControllerButtonControl, Shared_Bars.xaml's
// A_ControlTemplate_ButtonBar): along the bottom left, 74 from the left and 60 up (in 1080p's
// units, scaled to the window), each button's 32-high picture, 6 apart from its words (22 high,
// #F5F5F5), 24 to the next one, a shadow 3 down and right under both; behind them a soft dark
// shade along the bottom.
//
// The buttons are the game's own pictures (gameicons.cpp, from the game's files), drawn 32 high
// as the bar does, their shadow the same picture in the shadow's colour; without them, shapes
// like them. While a keyboard mod says the keyboard's in use (dronemode.h's DroneModeHelpKeys),
// its keys' pictures are drawn instead, as high and as wide as they are, and a mouse for the mouse.
//
// The game's UI is hidden while the drone flies (it's all drawn or none of it), so the bar isn't
// the game's: it's a window of its own, over the game's and passing everything through to it (as
// ShowFPS draws its counter), shown while the game's window is in front.
//
// The radio: the game's own banner is part of its hidden HUD, so while the drone flies a change of
// station or song pops up here instead, laid out as the game's (UI.zip: Scenes/Anthem/A_Hud.xaml's
// HUDStatusRadio, Controls/HUDRadioControl.xaml): at the right, 118 in and 350 up; the station
// (the game shows its logo, 196 x 96; here its name), then 12 down the song (#FFFF4B) and 6 down
// the artist (#F5F5F5), each 26 high on a glass box (#19FFFFFF, 9 either side, 38 high). It fades
// in over half a second and goes after four (as the game's storyboard). Its words are in the
// game's HUD font (gamefont.cpp), or, with letters that font hasn't, the language's.
#include "helpbar.h"
#include "game.h"
#include "gamefont.h"
#include "gameicons.h"
#include "lang.h"

#include <windows.h>
#include <objidl.h>   // GDI+ wants IStream and PROPID, which WIN32_LEAN_AND_MEAN leaves out

#include <algorithm>
namespace Gdiplus {
using std::max;
using std::min;
} // namespace Gdiplus
#include <gdiplus.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

namespace dronemode {
namespace {

using namespace Gdiplus;

enum class Glyph { A, B, X, Y, LB, RB, LT, RT, LS, RS, DpadUpDown, View, DpadLeftRight };
struct Item {
    Glyph glyphs[2];
    int count;
    const char* (*words)();   // in the game's language
};
const Item kItems[] = {
    // L10N(max=20): the button help along the bottom while the drone flies, as photo mode's: keep them short
    {{Glyph::LS}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.move", "Move"); }},
    {{Glyph::RS}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.look", "Look"); }},
    {{Glyph::LT, Glyph::RT}, 2, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.down_up", "Down / Up"); }},
    {{Glyph::RB}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.faster", "Faster"); }},
    {{Glyph::DpadUpDown}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.zoom", "Zoom"); }},
    {{Glyph::DpadLeftRight}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.radio", "Radio"); }},
    {{Glyph::Y}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.back_to_car", "Back to Car"); }},
    {{Glyph::A}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.look_at_car", "Look at Car"); }},
    {{Glyph::View}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.hide_ui", "Hide UI"); }},
    {{Glyph::B}, 1, [] { return FH2_TR(l10n_api(), l10n_mod(), "help.exit", "Exit"); }},
};
constexpr int kItemCount = sizeof kItems / sizeof kItems[0];
static_assert(kItemCount == DRONEMODE_HELP_COUNT, "the items are dronemode.h's DRONEMODE_HELP_*");

constexpr float kLeft = 74, kBottom = 60, kIcon = 32, kIconGap = 6, kItemGap = 24, kText = 22, kShadow = 3, kShade = 220;
constexpr float kWindow = 560;   // the window's height: the button help, and the radio above it
const Color kWhite(255, 0xF5, 0xF5, 0xF5);
const Color kShadowColor(150, 0, 0, 0);
const Color kDark(255, 0x26, 0x26, 0x26);

// The game's pictures for each Glyph, in its order (loaded once, on the window's thread).
const char* const kIconNames[] = {"Controller_A.swatchbin", "Controller_B.swatchbin", "Controller_X.swatchbin", "Controller_Y.swatchbin",
                                  "Controller_LB.swatchbin", "Controller_RB.swatchbin", "Controller_LT.swatchbin", "Controller_RT.swatchbin",
                                  "Controller_LeftThumb.swatchbin", "Controller_RightThumb.swatchbin", "Controller_DPadUpDown.swatchbin",
                                  "Controller_VIEW.swatchbin", "Controller_DPadLeftRight.swatchbin"};
constexpr int kGlyphs = sizeof kIconNames / sizeof kIconNames[0];
Icon g_icons[kGlyphs];
Bitmap* g_bitmaps[kGlyphs] = {};
std::wstring g_game_dir;
void (*g_log)(const char*) = nullptr;

void load_icons() {
    const std::wstring zip = icons_zip(g_game_dir.c_str());
    int loaded = 0;
    for (int i = 0; i < kGlyphs; ++i)
        if (!zip.empty() && load_icon(zip, kIconNames[i], &g_icons[i]))
            g_bitmaps[i] = new Bitmap(g_icons[i].width, g_icons[i].height, g_icons[i].width * 4, PixelFormat32bppPARGB,
                                      reinterpret_cast<BYTE*>(g_icons[i].pixels.data())),
            ++loaded;
    if (g_log) {
        char line[700];
        std::snprintf(line, sizeof line, "help bar: %d of the game's %d button pictures from %ls%s", loaded, kGlyphs, zip.empty() ? L"(the game's folder isn't known)" : zip.c_str(),
                      loaded < kGlyphs ? " (the rest drawn)" : "");
        g_log(line);
        g_log(font_load(g_game_dir.c_str()) ? "help bar: the game's HUD font (Anthem_B) from Fonts.zip"
                                            : "help bar: the game's HUD font isn't as known: the radio's in Windows' fonts");
    }
}

std::atomic<bool> g_shown{false};    // the drone's flying
std::atomic<const DroneModeHelpKeys*> g_keys{nullptr};   // a keyboard mod's keys (dronemode.h)
std::atomic<bool> g_help{false};     // and the button help's on

constexpr DWORD kRadioMs = 4000, kRadioIn = 500, kRadioOut = 300;
std::mutex g_radio_mx;
std::wstring g_station, g_track, g_artist;   // the radio's, under g_radio_mx
std::atomic<DWORD> g_radio_at{0};
std::atomic<int> g_radio_version{0};
// The radio's banner: 0 gone, 1 shown, fading in and out between.
float radio_alpha() {
    if (!g_radio_version.load()) return 0;
    const DWORD t = GetTickCount() - g_radio_at.load();
    if (t >= kRadioMs) return 0;
    const float in = t < kRadioIn ? static_cast<float>(t) / kRadioIn : 1.0f;
    const float out = kRadioMs - t < kRadioOut ? static_cast<float>(kRadioMs - t) / kRadioOut : 1.0f;
    return in < out ? in : out;
}
std::atomic<bool> g_started{false};
HWND g_window = nullptr;

// ---- drawing ------------------------------------------------------------------------------------
void rounded(GraphicsPath& p, float x, float y, float w, float h, float r) {
    const float d = r * 2;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

void centred(Graphics& g, const wchar_t* text, float size, const Color& colour, float cx, float cy) {
    FontFamily family(L"Segoe UI");
    Font font(&family, size, FontStyleBold, UnitPixel);
    StringFormat f;
    f.SetAlignment(StringAlignmentCenter);
    f.SetLineAlignment(StringAlignmentCenter);
    SolidBrush b(colour);
    g.DrawString(text, -1, &font, RectF(cx - size * 2, cy - size, size * 4, size * 2), &f, &b);
}

// A glyph's width, in its height's units.
float glyph_width(Glyph k) {
    if (g_bitmaps[static_cast<int>(k)]) return 1.0f;   // the game's: all square
    switch (k) {
    case Glyph::LB:
    case Glyph::RB: return 1.45f;
    case Glyph::LT:
    case Glyph::RT: return 0.9f;
    default: return 1.0f;
    }
}

// One button's picture at (x, y), `d` high; `shadow`: only its shape, in the shadow's colour.
void glyph(Graphics& g, Glyph k, float x, float y, float d, bool shadow) {
    if (Bitmap* picture = g_bitmaps[static_cast<int>(k)]) {
        ImageAttributes tint;
        if (shadow) {   // the picture's shape, in the shadow's colour
            ColorMatrix m = {{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, kShadowColor.GetA() / 255.0f, 0}, {0, 0, 0, 0, 1}}};
            tint.SetColorMatrix(&m);
        }
        g.DrawImage(picture, RectF(x, y, d, d), 0, 0, static_cast<REAL>(picture->GetWidth()), static_cast<REAL>(picture->GetHeight()), UnitPixel,
                    shadow ? &tint : nullptr);
        return;
    }
    const float cx = x + d * glyph_width(k) / 2, cy = y + d / 2;
    auto fill      = [&](const Color& c) { return SolidBrush(shadow ? kShadowColor : c); };
    switch (k) {
    case Glyph::A:
    case Glyph::B:
    case Glyph::X:
    case Glyph::Y: {
        static const Color face[] = {Color(255, 0x5D, 0xB2, 0x3A), Color(255, 0xD8, 0x3A, 0x2E), Color(255, 0x2E, 0x7F, 0xD6), Color(255, 0xEB, 0xB4, 0x1C)};
        static const wchar_t* letter[] = {L"A", L"B", L"X", L"Y"};
        const int i = static_cast<int>(k);
        SolidBrush b = fill(face[i]);
        g.FillEllipse(&b, x, y, d, d);
        if (!shadow) centred(g, letter[i], d * 0.56f, kWhite, cx, cy + d * 0.02f);
        break;
    }
    case Glyph::LB:
    case Glyph::RB: {
        const float w = d * glyph_width(k), h = d * 0.62f;
        GraphicsPath p;
        rounded(p, x, cy - h / 2, w, h, h * 0.3f);
        SolidBrush b = fill(kWhite);
        g.FillPath(&b, &p);
        if (!shadow) centred(g, k == Glyph::LB ? L"LB" : L"RB", h * 0.62f, kDark, cx, cy);
        break;
    }
    case Glyph::LT:
    case Glyph::RT: {
        const float w = d * glyph_width(k);
        GraphicsPath p;
        rounded(p, x, y, w, d, w * 0.38f);
        SolidBrush b = fill(kWhite);
        g.FillPath(&b, &p);
        if (!shadow) centred(g, k == Glyph::LT ? L"LT" : L"RT", d * 0.36f, kDark, cx, cy + d * 0.08f);
        break;
    }
    case Glyph::LS:
    case Glyph::RS:
    case Glyph::View: {
        SolidBrush b = fill(kDark);
        g.FillEllipse(&b, x, y, d, d);
        if (shadow) break;
        Pen ring(kWhite, d * 0.07f);
        g.DrawEllipse(&ring, x + d * 0.05f, y + d * 0.05f, d * 0.9f, d * 0.9f);
        if (k != Glyph::View) {
            centred(g, k == Glyph::LS ? L"L" : L"R", d * 0.5f, kWhite, cx, cy);
            break;
        }
        // the View button: two windows, one over the other
        Pen line(kWhite, d * 0.06f);
        const float s = d * 0.3f;
        g.DrawRectangle(&line, cx - s * 0.75f, cy - s * 0.75f, s, s * 0.8f);
        SolidBrush back(kDark);
        g.FillRectangle(&back, cx - s * 0.25f, cy - s * 0.15f, s, s * 0.8f);
        g.DrawRectangle(&line, cx - s * 0.25f, cy - s * 0.15f, s, s * 0.8f);
        break;
    }
    case Glyph::DpadUpDown:
    case Glyph::DpadLeftRight: {
        const float arm = d * 0.34f;
        GraphicsPath p;
        rounded(p, cx - arm / 2, y, arm, d, arm * 0.25f);
        rounded(p, x, cy - arm / 2, d, arm, arm * 0.25f);
        p.SetFillMode(FillModeWinding);
        SolidBrush b = fill(Color(255, 0x9A, 0x9A, 0x9A));
        g.FillPath(&b, &p);
        if (shadow) break;
        // up and down lit (or left and right)
        SolidBrush lit(kWhite);
        GraphicsPath up, down;
        if (k == Glyph::DpadUpDown) {
            rounded(up, cx - arm / 2, y, arm, d * 0.36f, arm * 0.25f);
            rounded(down, cx - arm / 2, y + d * 0.64f, arm, d * 0.36f, arm * 0.25f);
        } else {
            rounded(up, x, cy - arm / 2, d * 0.36f, arm, arm * 0.25f);
            rounded(down, x + d * 0.64f, cy - arm / 2, d * 0.36f, arm, arm * 0.25f);
        }
        g.FillPath(&lit, &up);
        g.FillPath(&lit, &down);
        break;
    }
    }
}

// ---- words in the game's font, or the language's --------------------------------------------------
// The glyphs (gamefont.cpp: triangles, grown to their edges) opaque in a picture of their own, then
// that drawn tinted, for the shadow and the words: drawn straight, the grown edges and the
// triangles they overlap would show through each other where they're see-through.
struct Words {
    const FontFamily& family;   // for those the game's font hasn't the letters of
    float size;                 // the em, in pixels
    bool bold;
};

// A keyboard mod's picture: its width at `d` high.
float picture_width(const DroneModePicture& p, float d) {
    if (p.kind == DRONEMODE_PICTURE_KEY) return p.height > 0 ? d * p.width / p.height : d;
    return d * 0.7f;   // a mouse
}

// A keyboard mod's picture at (x, y), `d` high; `shadow`: only its shape, in the shadow's colour.
void picture(Graphics& g, const DroneModePicture& p, float x, float y, float d, bool shadow) {
    if (p.kind == DRONEMODE_PICTURE_KEY) {
        if (!p.pixels || p.width <= 0 || p.height <= 0) return;
        Bitmap bmp(p.width, p.height, p.width * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(const_cast<uint32_t*>(p.pixels)));
        ImageAttributes tint;
        if (shadow) {
            ColorMatrix m = {{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, kShadowColor.GetA() / 255.0f, 0}, {0, 0, 0, 0, 1}}};
            tint.SetColorMatrix(&m);
        }
        g.DrawImage(&bmp, RectF(x, y, picture_width(p, d), d), 0, 0, static_cast<REAL>(p.width), static_cast<REAL>(p.height), UnitPixel,
                    shadow ? &tint : nullptr);
        return;
    }
    // a mouse: its body, the line between its buttons, its wheel; what's used in the dark
    const float w = picture_width(p, d), mx = x + w * 0.08f, mw = w * 0.84f, my = y + d * 0.04f, mh = d * 0.92f;
    GraphicsPath body;
    rounded(body, mx, my, mw, mh, mw * 0.48f);
    SolidBrush light(shadow ? kShadowColor : kWhite), dark(shadow ? kShadowColor : kDark);
    g.FillPath(&light, &body);
    if (shadow) return;
    const float split = my + mh * 0.42f, cx = mx + mw / 2;
    if (p.kind == DRONEMODE_PICTURE_MOUSE_LEFT || p.kind == DRONEMODE_PICTURE_MOUSE_RIGHT) {   // the button, filled
        Region in(&body);
        in.Intersect(RectF(p.kind == DRONEMODE_PICTURE_MOUSE_LEFT ? mx : cx, my, mw / 2, split - my));
        g.FillRegion(&dark, &in);
    }
    Pen line(kDark, d * 0.05f);
    g.DrawLine(&line, mx, split, mx + mw, split);
    g.DrawLine(&line, cx, my, cx, split);
    const float ww = mw * 0.2f, wh = mh * 0.2f;
    GraphicsPath wheel;
    rounded(wheel, cx - ww / 2, my + mh * 0.12f, ww, wh, ww * 0.45f);
    if (p.kind == DRONEMODE_PICTURE_MOUSE_WHEEL) g.FillPath(&dark, &wheel);
    else {
        g.FillPath(&light, &wheel);
        g.DrawPath(&line, &wheel);
    }
    if (p.kind == DRONEMODE_PICTURE_MOUSE) {   // moved: arrows either side, below the buttons
        const float ay = my + mh * 0.72f, a = mw * 0.13f;
        PointF l[] = {PointF(cx - a * 2.2f, ay), PointF(cx - a * 0.9f, ay - a), PointF(cx - a * 0.9f, ay + a)};
        PointF r[] = {PointF(cx + a * 2.2f, ay), PointF(cx + a * 0.9f, ay - a), PointF(cx + a * 0.9f, ay + a)};
        g.FillPolygon(&dark, l, 3);
        g.FillPolygon(&dark, r, 3);
    }
}

float words_width(Graphics& g, const Words& w, const std::wstring& t) {
    if (font_has(t)) return font_width(t, w.size);
    Font font(&w.family, w.size, w.bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    RectF box;
    g.MeasureString(t.c_str(), -1, &font, PointF(0, 0), StringFormat::GenericTypographic(), &box);
    return box.Width;
}

// The mask's colour: white's as `c` (straight), its alpha by c's.
void tint(ImageAttributes& a, const Color& c) {
    ColorMatrix m = {{{0, 0, 0, 0, 0},
                      {0, 0, 0, 0, 0},
                      {0, 0, 0, 0, 0},
                      {0, 0, 0, c.GetA() / 255.0f, 0},
                      {c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, 0, 1}}};
    a.SetColorMatrix(&m);
}

// `t` from `x`, its baseline at `baseline`; its shadow `off` down and right.
void draw_words(Graphics& g, const Words& w, const std::wstring& t, float x, float baseline, const Color& colour, const Color& shadow, float off) {
    if (t.empty()) return;
    const bool game_font = font_has(t);
    const float width = words_width(g, w, t), pad = 2 + w.size * 0.1f;
    const int bw = static_cast<int>(width + 2 * pad) + 1, bh = static_cast<int>(w.size * 1.4f + 2 * pad) + 1;
    const float ox = pad, oy = pad + w.size * kFontAscent;   // the baseline's start, in the mask
    Bitmap mask(bw, bh, PixelFormat32bppPARGB);
    {
        Graphics m(&mask);
        m.SetSmoothingMode(SmoothingModeAntiAlias);
        m.SetTextRenderingHint(TextRenderingHintAntiAlias);
        m.SetPixelOffsetMode(PixelOffsetModeHalf);
        SolidBrush white(Color(255, 255, 255, 255));
        if (game_font) {
            std::vector<float> xy;
            float grow;
            font_triangles(t, w.size, &xy, &grow);
            GraphicsPath p(FillModeWinding);
            for (size_t i = 0; i + 5 < xy.size(); i += 6) {
                const PointF tri[3] = {{ox + xy[i], oy + xy[i + 1]}, {ox + xy[i + 2], oy + xy[i + 3]}, {ox + xy[i + 4], oy + xy[i + 5]}};
                p.AddPolygon(tri, 3);
            }
            m.FillPath(&white, &p);
            Pen edge(Color(255, 255, 255, 255), 2 * grow);
            edge.SetLineJoin(LineJoinRound);
            m.DrawPath(&edge, &p);
        } else {
            Font font(&w.family, w.size, w.bold ? FontStyleBold : FontStyleRegular, UnitPixel);
            const int style = w.bold ? FontStyleBold : FontStyleRegular;
            const float ascent = w.size * w.family.GetCellAscent(style) / w.family.GetEmHeight(style);
            m.DrawString(t.c_str(), -1, &font, PointF(ox, oy - ascent), StringFormat::GenericTypographic(), &white);
        }
    }
    ImageAttributes as_shadow, as_words;
    tint(as_shadow, shadow);
    tint(as_words, colour);
    const float left = x - ox, top = baseline - oy;
    g.DrawImage(&mask, RectF(left + off, top + off, static_cast<REAL>(bw), static_cast<REAL>(bh)), 0, 0, static_cast<REAL>(bw), static_cast<REAL>(bh),
                UnitPixel, &as_shadow);
    g.DrawImage(&mask, RectF(left, top, static_cast<REAL>(bw), static_cast<REAL>(bh)), 0, 0, static_cast<REAL>(bw), static_cast<REAL>(bh), UnitPixel,
                &as_words);
}

// The radio's banner, as the game's (see the top), its opacity `alpha`; the window's `w` x `h`.
void draw_radio(Graphics& g, const FontFamily& family, float w, float h, float s, float alpha) {
    std::wstring station, track, artist;
    {
        std::lock_guard<std::mutex> lock(g_radio_mx);
        station = g_station, track = g_track, artist = g_artist;
    }
    auto fade = [&](const Color& c) { return Color(static_cast<BYTE>(c.GetA() * alpha), c.GetR(), c.GetG(), c.GetB()); };
    const Words text{family, 26 * s, false}, name{family, 44 * s, true};
    SolidBrush glass(fade(Color(0x19, 255, 255, 255)));
    const Color shadow = fade(kShadowColor);
    const float right = w - 118 * s, bottom = h - 350 * s, off = 2 * s, pad = 9 * s, row = 38 * s;
    // a line on its glass box, the box's bottom at `y` (the words 3 down from its top, 30 high)
    auto boxed = [&](const std::wstring& t, const Color& colour, float y) {
        const float bw = (std::min)(words_width(g, text, t), 800 * s) + 2 * pad, x = right - bw;
        GraphicsPath p;
        rounded(p, x, y - row, bw, row, 5 * s);
        g.FillPath(&glass, &p);
        draw_words(g, text, t, x + pad, y - row + 3 * s + text.size * kFontAscent, fade(colour), shadow, off);
    };
    float y = bottom;
    if (!artist.empty()) boxed(artist, kWhite, y);
    y -= row + 6 * s;   // the game keeps the artist's place without one (Hidden, not Collapsed)
    // L10N(max=30): the radio's banner with the radio off, as the game's
    // the song in the HUD's colour: FH2's yellow, Fast & Furious's blue (its Global_Colors.xaml's A_Color_HUD_AlternateText)
    boxed(track.empty() ? wide(FH2_TR(l10n_api(), l10n_mod(), "radio.off", "Radio Off")) : track,
          g_ff ? Color(255, 0x2D, 0xB2, 0xFF) : Color(255, 0xFF, 0xFF, 0x4B), y);
    y -= row + 12 * s;
    // the station, where the game has its logo (96 high): its name, at the right, along the bottom
    if (!station.empty()) draw_words(g, name, station, right - words_width(g, name, station), y - 12 * s, fade(kWhite), shadow, off);
}

// The window into a w x h premultiplied picture, scaled by `s`: the button help if `help`, the
// radio's banner at `radio`'s opacity.
void draw(uint32_t* pixels, int w, int h, float s, bool help, float radio, bool keys) {
    std::memset(pixels, 0, static_cast<size_t>(w) * h * 4);
    Bitmap bmp(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE*>(pixels));
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);

    FontFamily family(lang_font());   // one with the language's letters (GDI+ doesn't fall back to another)
    FontFamily fallback(L"Segoe UI");
    const FontFamily& letters = family.IsAvailable() ? family : fallback;
    if (radio > 0) draw_radio(g, letters, static_cast<float>(w), static_cast<float>(h), s, radio);
    if (!help) return;

    // the shade along the bottom: clear at its top, darkest at the bottom
    const float shade_top = h - kShade * s;
    LinearGradientBrush shade(PointF(0, shade_top - 1), PointF(0, static_cast<float>(h)), Color(0, 0, 0, 0), Color(120, 0, 0, 0));
    g.FillRectangle(&shade, 0.0f, shade_top, static_cast<float>(w), kShade * s);
    Font font(&letters, kText * s, FontStyleRegular, UnitPixel);
    StringFormat f;
    f.SetLineAlignment(StringAlignmentCenter);
    f.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush words(kWhite), words_shadow(kShadowColor);

    const float d = kIcon * s, top = h - (kBottom + kIcon) * s, mid = top + d / 2, off = kShadow * s;
    float x = kLeft * s;
    const DroneModeHelpKeys* provider = keys ? g_keys.load() : nullptr;
    for (int n = 0; n < kItemCount; ++n) {
        const Item& item = kItems[n];
        DroneModePicture pics[4] = {};
        const int count = provider ? (std::min)((std::max)(provider->pictures(n, pics, 4), 0), 4) : 0;
        for (int i = 0; i < count; ++i) {   // the keyboard's
            picture(g, pics[i], x + off, top + off, d, true);
            picture(g, pics[i], x, top, d, false);
            x += picture_width(pics[i], d) + (i + 1 < count ? 4 * s : 0);
        }
        for (int i = 0; i < item.count && !count; ++i) {   // or the pad's
            glyph(g, item.glyphs[i], x + off, top + off, d, true);
            glyph(g, item.glyphs[i], x, top, d, false);
            x += d * glyph_width(item.glyphs[i]) + (i + 1 < item.count ? 4 * s : 0);
        }
        x += kIconGap * s;
        RectF box;
        const std::wstring text = wide(item.words());
        g.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &f, &box);
        g.DrawString(text.c_str(), -1, &font, RectF(x + off, mid - box.Height / 2 + off, box.Width + 4, box.Height), &f, &words_shadow);
        g.DrawString(text.c_str(), -1, &font, RectF(x, mid - box.Height / 2, box.Width + 4, box.Height), &f, &words);
        x += box.Width + kItemGap * s;
    }
}

// ---- the window ---------------------------------------------------------------------------------
struct Find {
    DWORD pid;
    HWND best;
    long area;
};
BOOL CALLBACK find_game(HWND w, LPARAM l) {
    auto* f   = reinterpret_cast<Find*>(l);
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid || w == g_window || !IsWindowVisible(w) || IsIconic(w) || (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_LAYERED)) return TRUE;
    RECT r;
    if (GetClientRect(w, &r) && (r.right - r.left) * (r.bottom - r.top) > f->area) f->area = (r.right - r.left) * (r.bottom - r.top), f->best = w;
    return TRUE;
}

HWND game_window() {
    static HWND game = nullptr;
    if (!game || !IsWindow(game)) {
        Find f{GetCurrentProcessId(), nullptr, 0};
        EnumWindows(find_game, reinterpret_cast<LPARAM>(&f));
        game = f.best;
    }
    return game;
}

void tick() {
    static int drawn_w = 0, drawn_h = 0, drawn_lang = -3, drawn_radio = -1, drawn_what = -1;   // what's drawn
    static uint32_t drawn_keys = ~0u;
    HWND game    = game_window();
    HWND front   = GetForegroundWindow();
    DWORD pid    = 0;
    if (front) GetWindowThreadProcessId(front, &pid);
    RECT client{};
    const bool help = g_help.load();
    const float radio = radio_alpha();
    const bool show = g_shown.load() && (help || radio > 0) && game && !IsIconic(game) && pid == GetCurrentProcessId() && GetClientRect(game, &client) &&
                      client.right > 0 && client.bottom > 0;
    if (!show) {
        if (IsWindowVisible(g_window)) ShowWindow(g_window, SW_HIDE);
        return;
    }
    const float s = client.bottom / 1080.0f;
    const int w = client.right, h = static_cast<int>(kWindow * s);
    POINT at{0, client.bottom - h};
    ClientToScreen(game, &at);
    // what: the help, and the radio's opacity in 16 steps (redrawn as it fades)
    const int lang = lang_index(), version = g_radio_version.load(), what = (help ? 1 : 0) | static_cast<int>(radio * 16 + 0.5f) << 1;
    const DroneModeHelpKeys* provider = g_keys.load();
    const uint32_t keys = provider && help ? provider->shown() : 0;   // the keyboard's pictures, and which
    if (w != drawn_w || h != drawn_h || lang != drawn_lang || version != drawn_radio || what != drawn_what || keys != drawn_keys ||
        !IsWindowVisible(g_window)) {
        HDC screen = GetDC(nullptr);
        HDC mem    = CreateCompatibleDC(screen);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize        = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth       = w;
        bi.bmiHeader.biHeight      = -h;
        bi.bmiHeader.biPlanes      = 1;
        bi.bmiHeader.biBitCount    = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits                 = nullptr;
        if (HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0)) {
            HGDIOBJ old = SelectObject(mem, dib);
            draw(static_cast<uint32_t*>(bits), w, h, s, help, radio, keys != 0);
            POINT from{0, 0};
            SIZE size{w, h};
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(g_window, screen, &at, &size, mem, &from, 0, &blend, ULW_ALPHA);
            SelectObject(mem, old);
            DeleteObject(dib);
            drawn_w = w, drawn_h = h, drawn_lang = lang, drawn_radio = version, drawn_what = what, drawn_keys = keys;
        }
        DeleteDC(mem);
        ReleaseDC(nullptr, screen);
    }
    SetWindowPos(g_window, HWND_TOPMOST, at.x, at.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER) {
        tick();
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

DWORD WINAPI thread(LPVOID) {
    ULONG_PTR token = 0;
    GdiplusStartupInput in;
    if (GdiplusStartup(&token, &in, nullptr) != Ok) return 0;
    load_icons();
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&thread), &self);
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof wc;
    wc.lpfnWndProc   = proc;
    wc.hInstance     = self;
    wc.lpszClassName = L"ANNADroneMode_HelpBar";
    RegisterClassExW(&wc);
    g_window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, wc.lpszClassName,
                               L"ANNA Drone Mode help", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, self, nullptr);
    if (!g_window) return 0;
    SetTimer(g_window, 1, 50, nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return 0;
}

} // namespace

void helpbar_start(const wchar_t* game_dir, void (*log)(const char* line)) {
    if (g_started.exchange(true)) return;
    g_game_dir = game_dir ? game_dir : L"";
    g_log      = log;
    if (HANDLE t = CreateThread(nullptr, 0, thread, nullptr, 0, nullptr)) CloseHandle(t);
}

void helpbar_show(bool flying, bool help) {
    if (!flying && g_shown.load()) g_radio_at = GetTickCount() - kRadioMs;   // over: the radio's banner with it
    g_shown = flying;
    g_help  = help;
}

void helpbar_keys(const DroneModeHelpKeys* keys) { g_keys = keys && keys->size >= sizeof(DroneModeHelpKeys) ? keys : nullptr; }

void helpbar_radio(const char* station, const char* track, const char* artist) {
    const bool off = !std::strcmp(station, "StationOff");   // the game's name for the radio off
    {
        std::lock_guard<std::mutex> lock(g_radio_mx);
        g_station = off ? L"" : wide(station);
        g_track   = off ? L"" : wide(track);
        g_artist  = off ? L"" : wide(artist);
    }
    g_radio_at = GetTickCount();
    ++g_radio_version;
}

} // namespace dronemode
