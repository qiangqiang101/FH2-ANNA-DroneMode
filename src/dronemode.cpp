// ANNA Drone Mode: "Drone Mode" in FH2 ANNA's menu. The camera leaves the car and flies on the
// controller.
//
//   Left stick     fly (where the camera looks)     RT / LT     up / down
//   Right stick    look round                       RB          held: faster
//   D-pad up/down  zoom in / out                    Y           back to the car
//   A              look at the car (on / off; the right stick turns it off)
//   D-pad left/right  the game's radio: the station before / after
//   View           the button help off / on         B or Start  the drone's over
//
// A keyboard and mouse mod (FH2Mouse) adds its keys and mouse through the drone's interface
// (include/dronemode.h): asked once a frame while it flies, on top of the pad.
//
// The game's HUD is hidden while it flies; the button help (helpbar.cpp) shows along the bottom.
// The car brakes to a stop and stays put, unless FH2 ANNA's autodrive (the AI) is driving it:
// then it drives on, and the drone's carried along with it.
//
// What's known (24 Nov 2015 build):
//  - The cockpit cameras (driver, hood, bumper: vtables 0x2E78120, 0x2E77EA8, 0x2E703B0) share an
//    update (0x103C590: camera, dt, reset) that puts the camera at the car each frame: its
//    position at +0x1A0 (doubles: x, y, z, w), the way it looks at +0x1C0 (floats). The drone's
//    are written after it.
//  - Their view (0x1034360: camera, out) makes the view matrix from those with the game's look-to
//    (0x9A8280: out, eye, direction, up; vectorcall) and the car's up. The drone's takes the
//    world's up, so the horizon stays level whatever the car's parked on.
//  - Their field of view (0x10340F0: camera) is divided by the zoom.
//  - The world's collision: after a camera's view, the director (its update's end, 0xFE61C0) asks
//    the camera's vtable +0x238 (drawn as from outside), and if it says so calls its +0x230
//    (0x103EF50 for the cockpit cameras: camera, ?, ?, fov, view matrix, position as doubles),
//    which moves the camera out of the ground and buildings and makes the view again from there.
//    The drone's +0x238 says "outside" (for the car), so the chase cameras' collision is the
//    drone's too; with the Mods page's "collide with the world" off, 0x103EF50 is skipped for it.
//  - Their vtables' slots that say how the car's drawn: +0x238 as from outside (theirs 0, the
//    chase cameras' 1), +0x1B8 the car at all (the driver's and hood's read +0x219, which the game
//    clears when the right stick looks round; the bumper's 0), +0x1D0 the inside instead (the
//    driver's 1) (as FH2 Camera Mods found them: when Camera Mods has put its own functions in
//    those slots, outside the platform, the drone hooks its functions instead); +0x1C8 (the hood's 1, the others' 0) and +0x200,
//    the kind of view (an int: the hood's and bumper's 1, the driver's 2, the chase cameras' 3):
//    with only the first three the car's drawn as from its cockpit, without its wheels or the
//    parts under it. While the drone has the camera they all say what the chase cameras' do.
//  - The camera director: the primary view (the player manager 0x34ABA60 +0x48, +0x98, +0x2D0,
//    the first) gives it with its vtable +0x38 (vtable 0x2C6C840). Its camera shown is at +0x208;
//    its groups (+0x188 .. +0x190, 64 bytes each) have theirs at +0x30; the current group is
//    0x399FF0(director + 0x1B0), and 0xFE5780(director, group) changes it (group 13: the replay's
//    shots, FH2 ANNA's autodrive cinematic camera). From a chase camera the drone changes to a
//    group whose camera is a cockpit one, and back once it's over.
//  - The input update (0x1075490, once a frame from the main loop): the current player's input
//    at [0x365D7C8] +0xAB28, its context queue (a std::deque at +0x38: {proxy, blocks, capacity,
//    start, count}, two 8-byte entries a block) with the permissions at entry +4. Bit 1 at the
//    front: the game takes driving input. The drone takes that bit while it flies, so the car
//    takes no input, and gives it back when it's over or another context (the pause, a menu)
//    comes in front. The pad is read with XInput.
//  - The car's controls go round the input the drone takes (0xFB3FF0's reads of the pedals
//    aren't the player's car's), so the car's stopped through its physics instead: its body
//    (car target +0x4BE8) keeps its velocity at body -0x350 (a float[4]); its vtable +0x288
//    (0x12CDCF0) reads it, +0x290 (0x12E3CF0) sets it (and the speed, body +0xE28). While the drone
//    flies, each frame the car's sideways velocity (x, z) is taken down by kBrake m/s a second till
//    it's still, then held still; up and down is the car's own, so it stays on the ground.
//    The car's speed: the camera's target (+8; a predicted
//    target, vtable 0x2E79540, has the car's at its +8) is the car's (vtable 0x2C5CE28 or
//    0x2E6B348), whose +0x10 is 0xF646B0(target, float[4]): its velocity.
//  - The radio: 0x660E50(radio UI, direction) changes the station (1 the next, 0 the one before;
//    a std::map of stations at +0x68), as the game's own 0xC9FAA0 does. The radio UI is a
//    shared_ptr from 0x766C70([game+0x34C0F40], out). The game's D-pad left / right is driving
//    input, which the drone holds, so the drone changes the station itself.
//  - The radio's banner: HudStatusRadioManager::OnSystemEvent (0x7835B0: manager, event, code,
//    payload); event 0x10, about every frame, has the station at manager +0x48, the song +0x08
//    and the artist +0x28 (MSVC std::strings). The banner's in the HUD the drone hides, so a
//    change while it flies pops up in the button help's window instead.
//  - The UI draws through Application::Render's wait (0x1140ED0), draw (0x15B51A0) and present
//    (0x15B5110); with the HUD off they let go of what they're handed and draw nothing (as FH2
//    ANNA's cinematic camera does; the two hooks chain).
#include "dronemode.h"
#include "fh2anna.h"
#include "fh2mod.h"
#include "helpbar.h"
#include "lang.h"

#include <windows.h>

#include <immintrin.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

#include "game.h"

using dronemode::at;
using dronemode::code_end;
using dronemode::ff;

namespace {

const FH2ModApi* g_api = nullptr;
FH2Mod* g_mod          = nullptr;
uint8_t* g_base        = nullptr;

// The game's function at FH2's `rva`, in the running game (game.h's at()); null if Fast & Furious's isn't known.
template <class F> F game(uintptr_t fh2) { return reinterpret_cast<F>(at(fh2)); }

bool readable(const void* p, std::size_t n) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!p || VirtualQuery(p, &mbi, sizeof mbi) != sizeof mbi || mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    return static_cast<const char*>(p) + n <= static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
}

void logf(const char* fmt, ...) {
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    g_api->log(g_mod, line);
}

template <class T> bool get(const void* p, T* out) {
    if (!p || !readable(p, sizeof(T))) return false;
    *out = *static_cast<const T*>(p);
    return true;
}

constexpr uintptr_t RVA_VT_DRIVER      = 0x2E78120;
constexpr uintptr_t RVA_VT_HOOD        = 0x2E77EA8;
constexpr uintptr_t RVA_VT_BUMPER      = 0x2E703B0;
constexpr uintptr_t RVA_MOUNTED_UPDATE = 0x103C590;   // (camera, dt, reset)
constexpr uintptr_t RVA_MOUNTED_VIEW   = 0x1034360;   // (camera, out matrix)
constexpr uintptr_t RVA_MOUNTED_FOV    = 0x10340F0;   // float (camera)
constexpr uintptr_t RVA_MOUNTED_COLLIDE = 0x103EF50;  // vtable +0x230: (camera, ?, ?, fov, view matrix, position): out of the world
constexpr uintptr_t RVA_LOOK_TO        = 0x9A8280;    // vectorcall (out, eye, direction, up)
constexpr uintptr_t RVA_PLAYER_MANAGER = 0x34ABA60;
constexpr uintptr_t RVA_DIRECTOR_VT    = 0x2C6C840;
constexpr uintptr_t RVA_CURRENT_GROUP  = 0x399FF0;    // int* (director + 0x1B0)
constexpr uintptr_t RVA_SET_GROUP      = 0xFE5780;    // (director, group)
constexpr uintptr_t RVA_INPUT_UPDATE   = 0x1075490;   // (inputs, dt)
constexpr uintptr_t RVA_INPUTS         = 0x365D7C8;
constexpr uintptr_t RVA_UI_WAIT        = 0x1140ED0;   // (renderer, surface, parameters)
constexpr uintptr_t RVA_UI_DRAW        = 0x15B51A0;   // (application, screen, transform)
constexpr uintptr_t RVA_UI_PRESENT     = 0x15B5110;   // (application, transform)
constexpr uintptr_t RVA_FREE_OBJECT    = 0x257730;
constexpr uintptr_t RVA_RADIO_UIS      = 0x34C0F40;   // the WorldManager pointer: 0x766C70 finds the radio UI in it
constexpr uintptr_t RVA_GET_RADIO_UI   = 0x766C70;    // (it, shared_ptr out)
constexpr uintptr_t RVA_CHANGE_STATION = 0x660E50;    // (radio UI, direction: 1 the next, 0 the one before)
constexpr uintptr_t RVA_HUD_RADIO      = 0x7835B0;    // HudStatusRadioManager::OnSystemEvent (manager, event, code, payload)
constexpr uintptr_t RVA_BODY_GET_VELOCITY = 0x12CDCF0;   // the body's vtable +0x288: (body, float[4] out)
constexpr uintptr_t RVA_BODY_SET_VELOCITY = 0x12E3CF0;   // ... +0x290: (body, const float[4])
constexpr uintptr_t BODY_VELOCITY = 0x350;               // at body - 0x350
constexpr uintptr_t RVA_CAR_VT     = 0x2C5CB80;   // the car; its target (vtable 0x2C5CE28) at car +0x20
constexpr uintptr_t RVA_CAR_VT_2   = 0x2E6B0A0;   // the other car (in races and events; 0xF514C0 makes it), its target (0x2E6B348) at +0x20
constexpr uintptr_t CAR_TARGET     = 0x20, CAR_DRIVER_MODE = 0x4D30;   // an int: 1 the player, 0 the AI (FH2 ANNA's autodrive)
constexpr float kBrake = 25;   // metres a second, each second: about 2.5 g
constexpr uintptr_t RVA_GET_VELOCITY   = 0xF646B0;    // (car target, float[4] out)
constexpr uintptr_t RVA_TARGET_PREDICTED_VT = 0x2E79540;
constexpr uintptr_t RVA_TARGET_CAR_VT  = 0x2C5CE28, RVA_TARGET_PLAYER_CAR_VT = 0x2E6B348;
constexpr float kStoppedSpeed = 0.3f;   // metres a second: slower, it's held still
constexpr uintptr_t CAM_POS = 0x1A0, CAM_DIR = 0x1C0;
constexpr uintptr_t DIRECTOR_ACTIVE = 0x208, DIRECTOR_GROUPS = 0x188, DIRECTOR_GROUPS_END = 0x190;
// The current player's input: +0xAB28 in FH2, +0xB8A8 in Fast & Furious (each player's input is bigger there).
uintptr_t inputs_current() { return ff<uintptr_t>(0xAB28, 0xB8A8); }
constexpr uintptr_t INPUT_CONTEXTS = 0x38;
constexpr int kGroupReplayShots    = 13;   // FH2 ANNA's autodrive cinematic camera
constexpr uintptr_t kVtables[3]    = {RVA_VT_DRIVER, RVA_VT_HOOD, RVA_VT_BUMPER};
constexpr int kSlotCount           = 5;
constexpr uintptr_t kSlots[kSlotCount]      = {0x238, 0x1B8, 0x1D0, 0x1C8, 0x200};   // outside, the car, the inside, the hood's, the view's kind
constexpr uint32_t kSlotFlying[kSlotCount]  = {1, 1, 0, 0, 3};                       // what the chase cameras say

constexpr double kRange   = 400;    // metres from the car: further, the game takes the camera back
constexpr float kSpeed    = 12;     // metres a second at full stick
constexpr float kFast     = 4;
constexpr float kYawRate  = 1.8f, kPitchRate = 1.3f;   // radians a second at full stick
constexpr float kMaxPitch = 1.5f;
constexpr float kMaxZoom  = 10;
constexpr DWORD kWantMs   = 3000;   // the camera has this long to come up once asked for

// XInput's state, as xinput.h has it.
struct Pad {
    DWORD packet;
    uint16_t buttons;
    uint8_t lt, rt;
    int16_t lx, ly, rx, ry;
};
constexpr uint16_t kPadUp = 0x1, kPadDown = 0x2, kPadLeft = 0x4, kPadRight = 0x8, kStart = 0x10, kView = 0x20, kRB = 0x200, kA = 0x1000, kB = 0x2000, kY = 0x8000;
using XInputGetStateFn = DWORD(WINAPI*)(DWORD user, Pad* state);

using UpdateFn      = void (*)(void* camera, float dt, uint8_t reset);
using ViewFn        = void* (*)(void* camera, void* out);
using FovFn         = float (*)(void* camera);
using CollideFn     = uint64_t (*)(void* camera, void* a, uint8_t b, float fov, void* view, void* position);
using SlotFn        = uint32_t (*)(void* camera);   // a bool (al) or the view's kind (eax)
using LookToFn      = void*(__vectorcall*)(void* out, __m128 eye, __m128 direction, __m128 up);
using GetFn         = void* (*)(void* self);
using GroupFn       = int* (*)(void* list);
using SetGroupFn    = void (*)(void* director, int group);
using InputUpdateFn = uintptr_t (*)(void* inputs, float dt);
using WaitFn        = void (*)(void* renderer, void* surface, void* parameters);
using DrawFn        = void (*)(void* app, void* screen, void* transform);
using PresentFn     = void (*)(void* app, void* transform);
using FreeFn        = void (*)(void* obj);
using VelocityFn    = void* (*)(void* target, float* out);
using GetRadioUiFn  = void* (*)(void* uis, void* out);
using StationFn     = uint64_t (*)(void* radio_ui, int direction);
using HudRadioFn    = void (*)(uint8_t* manager, int event, void* code, void* payload);
using SetVelocityFn = void (*)(void* body, const float* v);

UpdateFn o_update           = nullptr;
ViewFn o_view               = nullptr;
FovFn o_fov                 = nullptr;
CollideFn o_collide         = nullptr;
SlotFn o_slot[3 * kSlotCount] = {};
InputUpdateFn o_input_update = nullptr;
WaitFn o_wait               = nullptr;
DrawFn o_draw               = nullptr;
PresentFn o_present         = nullptr;
HudRadioFn o_hud_radio      = nullptr;

std::atomic<bool> g_hooked{false};
std::atomic<bool> g_on{false};
std::atomic<void*> g_cam{nullptr};      // the camera the drone has
std::atomic<bool> g_written{false};     // and it's had the drone's place written
std::atomic<void*> g_want{nullptr};     // to start at this camera's next update
std::atomic<DWORD> g_want_at{0};
std::atomic<bool> g_ended{false};       // over: the view goes back
std::atomic<bool> g_help_off{false};    // View: the button help hidden
std::atomic<bool> g_hidden{false};      // the UI drawing nothing
std::atomic<bool> g_driving{false};     // the game takes driving input (or would, but for the drone)
std::atomic<bool> g_braking{false};     // the car's still moving: braked
std::atomic<bool> g_input_taken{false}; // the drone has the car's input
std::atomic<float> g_zoom{1};
std::atomic<bool> g_invert{false};      // the Mods page's "Invert look"
std::atomic<bool> g_collide{true};      // and its "Collide with the world"
std::atomic<int> g_stations{0};         // D-pad left / right: stations to move (+ on, - back), for the input update
bool g_radio_ok = false;                // the radio's code as known
std::atomic<DroneModeInputFn> g_more_input{nullptr};   // a keyboard and mouse mod's (dronemode.h)
std::wstring g_ini;

// ---- the camera director ----------------------------------------------------------------------
uintptr_t method(void* obj, unsigned slot) {
    void* vt;
    uintptr_t fn;
    if (!get(obj, &vt) || !get(static_cast<uint8_t*>(vt) + slot, &fn)) return 0;
    return fn > reinterpret_cast<uintptr_t>(g_base) + 0x1000 && fn < reinterpret_cast<uintptr_t>(g_base) + code_end() ? fn : 0;
}
bool has_vtable(void* obj, uintptr_t rva) {
    void* vt;
    return get(obj, &vt) && vt && vt == at(rva);
}

void* director() {
    void *mgr, *sim, *m, *views, *view;
    if (!get(at(RVA_PLAYER_MANAGER), &mgr) || !get(static_cast<uint8_t*>(mgr) + 0x48, &sim) ||
        !get(static_cast<uint8_t*>(sim) + 0x98, &m) || !get(static_cast<uint8_t*>(m) + 0x2D0, &views) || !get(views, &view))
        return nullptr;
    const uintptr_t get_camera = method(view, 0x38);
    if (!get_camera) return nullptr;
    void* camera = reinterpret_cast<GetFn>(get_camera)(view);
    return has_vtable(camera, RVA_DIRECTOR_VT) ? camera : nullptr;
}

int group_of(void* camera) {
    void* head;
    size_t count;
    int value;
    if (!has_vtable(camera, RVA_DIRECTOR_VT) || !get(static_cast<uint8_t*>(camera) + 0x1B0, &head) ||
        !get(static_cast<uint8_t*>(camera) + 0x1D0, &count) || !count)
        return -1;
    int* current = game<GroupFn>(RVA_CURRENT_GROUP)(static_cast<uint8_t*>(camera) + 0x1B0);
    return get(current, &value) ? value : -1;
}

// The director's groups, or 0.
int groups_of(void* director, uint8_t** groups) {
    uint8_t* end;
    if (!get(static_cast<uint8_t*>(director) + DIRECTOR_GROUPS, groups) ||
        !get(static_cast<uint8_t*>(director) + DIRECTOR_GROUPS_END, &end) || end <= *groups || (end - *groups) % 64 ||
        (end - *groups) / 64 > 32)
        return 0;
    return static_cast<int>((end - *groups) / 64);
}

bool set_group(void* director, int group) {
    uint8_t* groups;
    void* target;
    if (group < 0 || group >= groups_of(director, &groups) || !get(groups + group * 64 + 0x30, &target) || !target)
        return false;
    game<SetGroupFn>(RVA_SET_GROUP)(director, group);
    return group_of(director) == group;
}

bool mounted(void* camera) {
    void* vt;
    if (!get(camera, &vt)) return false;
    for (uintptr_t rva : kVtables)
        if (vt && vt == at(rva)) return true;
    return false;
}

void* active_camera(void* director) {
    void* camera = nullptr;
    return director && get(static_cast<uint8_t*>(director) + DIRECTOR_ACTIVE, &camera) ? camera : nullptr;
}

// The director's first group whose camera is a cockpit one, or -1; `log`: what each one has.
int mounted_group(void* director, bool log) {
    uint8_t* groups;
    const int n = groups_of(director, &groups);
    for (int g = 0; g < n; ++g) {
        void* camera = nullptr;
        get(groups + g * 64 + 0x30, &camera);
        if (log) {
            void* vt = nullptr;
            get(camera, &vt);
            logf("  group %d: camera %p, vtable 0x%llX", g, camera,
                 vt ? static_cast<unsigned long long>(static_cast<uint8_t*>(vt) - g_base) : 0ull);
        }
        if (camera && mounted(camera)) return g;
    }
    return -1;
}

bool flying(void* camera) { return g_on.load() && camera == g_cam.load() && g_written.load(); }

// ---- the controller ---------------------------------------------------------------------------
XInputGetStateFn xinput() {
    static XInputGetStateFn fn = nullptr;
    static bool tried          = false;
    if (!tried) {
        tried     = true;
        HMODULE m = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!m) m = LoadLibraryExW(L"xinput9_1_0.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (m) fn = reinterpret_cast<XInputGetStateFn>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
        if (!fn) logf("no XInput: the controller can't fly the drone");
    }
    return fn;
}

bool game_focused() {
    HWND w    = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

// Every controller connected, together: any's buttons, and each stick and trigger as the one
// pushed furthest (another program's virtual pad can sit in XInput's first slot doing nothing,
// ahead of the real one). Nothing while the game's in the background.
void read_pad(Pad* p) {
    *p                         = {};
    XInputGetStateFn get_state = xinput();
    if (!get_state || !game_focused()) return;
    auto further = [](int16_t a, int16_t b) { return (b < 0 ? -b : b) > (a < 0 ? -a : a) ? b : a; };
    for (DWORD i = 0; i < 4; ++i) {
        Pad one{};
        if (get_state(i, &one) != 0) continue;
        p->buttons |= one.buttons;
        p->lt = (std::max)(p->lt, one.lt), p->rt = (std::max)(p->rt, one.rt);
        p->lx = further(p->lx, one.lx), p->ly = further(p->ly, one.ly);
        p->rx = further(p->rx, one.rx), p->ry = further(p->ry, one.ry);
    }
}

// A stick's axis, -1 .. 1: its dead zone out, and gentle near the middle.
float axis(int16_t v) {
    constexpr float kDead = 0.24f;
    float f               = v / 32767.0f;
    const float a         = std::fabs(f);
    if (a <= kDead) return 0;
    f = (a - kDead) / (1 - kDead) * (f < 0 ? -1.0f : 1.0f);
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    return f * std::fabs(f);
}
float trigger(uint8_t v) { return v > 30 ? (v - 30) / 225.0f : 0.0f; }
float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// A keyboard and mouse mod's input (dronemode.h), or none; what isn't a number is none.
void more_input(DroneModeInput* in, float dt) {
    *in      = {};
    in->size = sizeof *in;
    if (DroneModeInputFn fn = g_more_input.load()) fn(in, dt);
    float* v[] = {&in->forward, &in->right, &in->up, &in->yaw, &in->pitch, &in->zoom};
    for (float* x : v)
        if (!std::isfinite(*x)) *x = 0;
}

// ---- flying (the camera update's thread) ------------------------------------------------------
struct Fly {
    double pos[3]     = {};
    double anchor[3]  = {};   // the car, as the game last put the camera
    double written[3] = {};
    float yaw = 0, pitch = 0;
    float vel[3]   = {};
    float yaw_rate = 0, pitch_rate = 0;
    float zoom = 1, zoom_target = 1;
    bool locked      = false;   // A: looking at the car
    uint16_t buttons = 0;
} g_fly;

float wrap(float a) {   // -pi .. pi
    while (a > 3.14159265f) a -= 6.28318531f;
    while (a < -3.14159265f) a += 6.28318531f;
    return a;
}

// Behind the car and above it, looking down at it a little.
void to_car(float yaw) {
    Fly& f   = g_fly;
    f.yaw    = yaw;
    f.pitch  = -0.25f;
    f.pos[0] = f.anchor[0] - std::sin(yaw) * 6;
    f.pos[1] = f.anchor[1] + 2.5;
    f.pos[2] = f.anchor[2] - std::cos(yaw) * 6;
    f.vel[0] = f.vel[1] = f.vel[2] = 0;
    f.yaw_rate = f.pitch_rate = 0;
}

// A car target (its vtable the car's, its velocity getter the game's, with a body), or null.
void* car_target(void* target) {
    void *vt = nullptr, *body;
    uintptr_t getter;
    for (int depth = 0; depth < 3; ++depth) {
        if (!get(target, &vt)) return nullptr;
        if (vt != at(RVA_TARGET_PREDICTED_VT)) break;
        if (!get(static_cast<uint8_t*>(target) + 8, &target)) return nullptr;
    }
    if ((vt != at(RVA_TARGET_CAR_VT) && vt != at(RVA_TARGET_PLAYER_CAR_VT)) || !get(static_cast<uint8_t*>(vt) + 0x10, &getter) ||
        getter != reinterpret_cast<uintptr_t>(at(RVA_GET_VELOCITY)) || !get(static_cast<uint8_t*>(target) + 0x4BE8, &body) || !body)
        return nullptr;
    return target;
}
// A camera's car target, or null.
void* camera_car(void* camera) {
    void* target;
    return camera && get(static_cast<uint8_t*>(camera) + 8, &target) ? car_target(target) : nullptr;
}
// A car target's velocity, and its speed (metres a second), or -1.
float target_speed(void* target, float v[4]) {
    v[0] = v[1] = v[2] = v[3] = 0;
    if (!target) return -1;
    game<VelocityFn>(RVA_GET_VELOCITY)(target, v);
    if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return -1;
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}
// The car's body, if its velocity's read and set where they're known to be; else null.
uint8_t* car_body(void* target) {
    void *body, *vt;
    uintptr_t get_fn, set_fn;
    if (!target || !get(static_cast<uint8_t*>(target) + 0x4BE8, &body) || !get(body, &vt) || !get(static_cast<uint8_t*>(vt) + 0x288, &get_fn) ||
        !get(static_cast<uint8_t*>(vt) + 0x290, &set_fn) || get_fn != reinterpret_cast<uintptr_t>(at(RVA_BODY_GET_VELOCITY)) ||
        set_fn != reinterpret_cast<uintptr_t>(at(RVA_BODY_SET_VELOCITY)) || !readable(static_cast<uint8_t*>(body) - BODY_VELOCITY, 16))
        return nullptr;
    return static_cast<uint8_t*>(body);
}

// The AI drives the car of this target (FH2 ANNA's autodrive).
bool ai_driving(void* target) {
    uint8_t* car = target ? static_cast<uint8_t*>(target) - CAR_TARGET : nullptr;
    void* vt;
    int mode;
    return car && get(car, &vt) && (vt == at(RVA_CAR_VT) || vt == at(RVA_CAR_VT_2)) && get(car + CAR_DRIVER_MODE, &mode) && mode == 0;
}

// The car the camera's on: slowed sideways by kBrake a second, then held still; left alone while
// the AI drives it.
void brake_car(void* target, float dt) {
    if (ai_driving(target)) {
        if (g_braking.exchange(false)) logf("drone: autodrive's driving: the car's not braked");
        return;
    }
    uint8_t* body = car_body(target);
    if (!body) {
        static bool told = false;
        if (!told) told = true, logf("drone: the car's body isn't as expected: it isn't braked");
        return;
    }
    alignas(16) float v[4];
    std::memcpy(v, body - BODY_VELOCITY, sizeof v);
    const float h     = std::sqrt(v[0] * v[0] + v[2] * v[2]);
    const float after = h - kBrake * dt;
    const bool moving = after > kStoppedSpeed;
    const float k     = moving ? after / h : 0.0f;
    v[0] *= k, v[2] *= k;
    reinterpret_cast<SetVelocityFn>(at(RVA_BODY_SET_VELOCITY))(body, v);
    if (moving != g_braking.exchange(moving)) logf(moving ? "drone: braking the car (%.1f m/s)" : "drone: the car's still (held)", h);
}

void begin(void* camera) {
    uint8_t* c        = static_cast<uint8_t*>(camera);
    const double* pos = reinterpret_cast<const double*>(c + CAM_POS);
    const float* dir  = reinterpret_cast<const float*>(c + CAM_DIR);
    Fly& f            = g_fly;
    f                 = Fly{};
    for (int i = 0; i < 3; ++i) f.anchor[i] = pos[i];
    to_car(std::atan2(dir[0], dir[2]));
    Pad p;
    read_pad(&p);
    f.buttons = p.buttons;   // what's held now isn't a press
    DroneModeInput more;
    more_input(&more, 0);    // nor what was pressed before
    g_zoom    = 1;
    g_help_off = false;
    g_written = false;
    g_cam     = camera;
    g_want    = nullptr;
    g_on      = true;
    logf("drone: on (camera %p)", camera);
}

void end() {
    g_braking = false;
    if (!g_on.exchange(false)) return;
    g_written = false;
    g_cam     = nullptr;
    g_zoom    = 1;
    g_ended   = true;
    logf("drone: off");
}

void frame(void* camera, float dt) {
    if (!g_on.load()) {
        if (camera == g_want.load() && GetTickCount() - g_want_at.load() < kWantMs) begin(camera);
        if (!g_on.load()) return;
    }
    if (camera != g_cam.load()) return;
    if (!(dt > 0) || dt > 0.1f) dt = 1 / 60.0f;
    uint8_t* c  = static_cast<uint8_t*>(camera);
    double* pos = reinterpret_cast<double*>(c + CAM_POS);
    float* dir  = reinterpret_cast<float*>(c + CAM_DIR);
    Fly& f      = g_fly;
    // where the game put it is the car's (unless it left the drone's there)
    if (!g_written.load() || pos[0] != f.written[0] || pos[1] != f.written[1] || pos[2] != f.written[2])
        for (int i = 0; i < 3; ++i) f.anchor[i] = pos[i];

    Pad p;
    read_pad(&p);
    const uint16_t press = p.buttons & ~f.buttons;
    f.buttons            = p.buttons;
    DroneModeInput more;   // the keyboard's and mouse's
    more_input(&more, dt);
    if ((press & (kB | kStart)) || (more.pressed & DRONEMODE_PRESS_LEAVE)) {
        end();
        return;
    }
    if ((press & kView) || (more.pressed & DRONEMODE_PRESS_HELP)) g_help_off = !g_help_off.load();
    if ((press & kY) || (more.pressed & DRONEMODE_PRESS_TO_CAR)) to_car(f.yaw);
    if ((press & kA) || (more.pressed & DRONEMODE_PRESS_LOOK_AT_CAR)) f.locked = !f.locked;
    if ((press & kPadRight) || (more.pressed & DRONEMODE_PRESS_RADIO_NEXT)) ++g_stations;
    if ((press & kPadLeft) || (more.pressed & DRONEMODE_PRESS_RADIO_PREV)) --g_stations;
    // the car: autodrive's (it's carried along with it), or braked
    void* target = camera_car(camera);
    alignas(16) float car_v[4];
    const bool carried = ai_driving(target) && target_speed(target, car_v) >= 0;

    // zoom: the d-pad, held
    if (p.buttons & kPadUp) f.zoom_target *= std::exp(dt * 1.5f);
    if (p.buttons & kPadDown) f.zoom_target /= std::exp(dt * 1.5f);
    f.zoom_target *= std::exp(clampf(more.zoom, -2, 2));
    f.zoom_target = clampf(f.zoom_target, 1, kMaxZoom);
    f.zoom += (f.zoom_target - f.zoom) * clampf(dt * 8, 0, 1);
    g_zoom = f.zoom;

    // looking round: slower the further it's zoomed in
    const float look = clampf(dt * 10, 0, 1);
    const float up   = g_invert.load() ? -axis(p.ry) : axis(p.ry);
    f.yaw_rate += (axis(p.rx) * kYawRate / f.zoom - f.yaw_rate) * look;
    f.pitch_rate += (up * kPitchRate / f.zoom - f.pitch_rate) * look;
    const bool mouse = more.yaw != 0 || more.pitch != 0;
    if (f.locked && (axis(p.rx) != 0 || axis(p.ry) != 0 || mouse)) f.locked = false;   // looking round: the lock's off
    const double to[3] = {f.anchor[0] - f.pos[0], f.anchor[1] - f.pos[1], f.anchor[2] - f.pos[2]};
    const double flat  = std::sqrt(to[0] * to[0] + to[2] * to[2]);
    if (f.locked && flat + std::fabs(to[1]) > 1) {   // turned to the car, easing (not right on top of it)
        const float yaw = static_cast<float>(std::atan2(to[0], to[2])), pitch = static_cast<float>(std::atan2(to[1], flat));
        const float turn = clampf(dt * 10, 0, 1);
        f.yaw            = wrap(f.yaw + wrap(yaw - f.yaw) * turn);
        f.pitch          = clampf(f.pitch + (pitch - f.pitch) * turn, -kMaxPitch, kMaxPitch);
        f.yaw_rate = f.pitch_rate = 0;
    } else {
        // the mouse's turn is as far as it moved (slower zoomed in, as the stick's)
        const float mouse_pitch = (g_invert.load() ? -more.pitch : more.pitch) / f.zoom;
        f.yaw   = wrap(f.yaw + f.yaw_rate * dt + more.yaw / f.zoom);
        f.pitch = clampf(f.pitch + f.pitch_rate * dt + mouse_pitch, -kMaxPitch, kMaxPitch);
    }

    // flying: where it looks, sideways, and straight up or down; it eases in and out
    const float sy = std::sin(f.yaw), cy = std::cos(f.yaw), sp = std::sin(f.pitch), cp = std::cos(f.pitch);
    const float fwd[3]   = {cp * sy, sp, cp * cy};
    const float right[3] = {cy, 0, -sy};
    float speed          = kSpeed;
    if ((p.buttons & kRB) || more.fast) speed *= kFast;
    const float mf = clampf(axis(p.ly) + more.forward, -1, 1), mr = clampf(axis(p.lx) + more.right, -1, 1);
    const float mu = clampf(trigger(p.rt) - trigger(p.lt) + more.up, -1, 1);
    const float ease = clampf(dt * 4, 0, 1);
    for (int i = 0; i < 3; ++i) {
        const float want = (fwd[i] * mf + right[i] * mr + (i == 1 ? mu : 0)) * speed;
        f.vel[i] += (want - f.vel[i]) * ease;
        f.pos[i] += (f.vel[i] + (carried ? car_v[i] : 0)) * dt;
    }
    // not too far from the car
    const double off[3] = {f.pos[0] - f.anchor[0], f.pos[1] - f.anchor[1], f.pos[2] - f.anchor[2]};
    const double d      = std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
    if (d > kRange)
        for (int i = 0; i < 3; ++i) f.pos[i] = f.anchor[i] + off[i] * (kRange / d), f.vel[i] = 0;

    for (int i = 0; i < 3; ++i) pos[i] = f.written[i] = f.pos[i], dir[i] = fwd[i];
    g_written = true;

    brake_car(target, dt);
}

bool frame_guarded(void* camera, float dt) {
    __try {
        frame(camera, dt);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---- the camera's hooks -----------------------------------------------------------------------
void d_update(void* camera, float dt, uint8_t reset) {
    o_update(camera, dt, reset);
    static bool failed = false;
    if (failed || (!g_on.load() && !g_want.load()) || !mounted(camera)) return;
    if (!frame_guarded(camera, dt)) {
        failed = true;
        end();
        logf("drone: crashed flying the camera; off from now");
    }
}

void* d_view(void* camera, void* out) {
    if (!flying(camera)) return o_view(camera, out);
    uint8_t* c        = static_cast<uint8_t*>(camera);
    const double* pos = reinterpret_cast<const double*>(c + CAM_POS);
    const __m128 eye  = _mm_setr_ps(static_cast<float>(pos[0]), static_cast<float>(pos[1]), static_cast<float>(pos[2]),
                                    static_cast<float>(pos[3]));
    const __m128 dir  = _mm_load_ps(reinterpret_cast<const float*>(c + CAM_DIR));
    const __m128 up   = _mm_setr_ps(0, 1, 0, 0);
    return game<LookToFn>(RVA_LOOK_TO)(out, eye, dir, up);
}

// The world's collision (see the top): skipped for the drone with "collide with the world" off.
uint64_t d_collide(void* camera, void* a, uint8_t b, float fov, void* view, void* position) {
    if (!g_collide.load() && flying(camera)) return 0;
    return o_collide(camera, a, b, fov, view, position);
}

float d_fov(void* camera) {
    const float fov = o_fov(camera);
    return flying(camera) ? fov / g_zoom.load() : fov;
}

template <int I> uint32_t d_slot(void* camera) { return flying(camera) ? kSlotFlying[I % kSlotCount] : o_slot[I](camera); }
template <int... I> constexpr auto slot_detours(std::integer_sequence<int, I...>) { return std::array<SlotFn, sizeof...(I)>{&d_slot<I>...}; }
constexpr auto kSlotDetours = slot_detours(std::make_integer_sequence<int, 3 * kSlotCount>{});

// ---- the HUD ----------------------------------------------------------------------------------
void d_wait(void* renderer, void* surface, void* parameters) {
    if (!g_hidden.load()) return o_wait(renderer, surface, parameters);
    // the graphics wrapper's Release is at +0x18
    if (void* owned = *static_cast<void**>(surface)) (*reinterpret_cast<void (***)(void*)>(owned))[3](owned);
}
void d_draw(void* app, void* screen, void* transform) {
    if (!g_hidden.load()) return o_draw(app, screen, transform);
    // Render takes the screen it's handed even when it draws nothing
    auto* root = *static_cast<uint8_t**>(screen);
    if (root && InterlockedDecrement(reinterpret_cast<volatile LONG*>(root + 0x10)) == 0) game<FreeFn>(RVA_FREE_OBJECT)(root);
}
void d_present(void* app, void* transform) {
    if (!g_hidden.load()) o_present(app, transform);
}

// ---- the radio's banner -----------------------------------------------------------------------
// An MSVC std::string's text (short ones in place, longer ones on the heap), or false.
bool read_string(const uint8_t* s, std::string* out) {
    uint64_t size, capacity;
    const char* text;
    if (!get(s + 0x10, &size) || !get(s + 0x18, &capacity) || size > 256 || capacity < size) return false;
    if (capacity > 15) {
        if (!get(s, &text)) return false;
    } else
        text = reinterpret_cast<const char*>(s);
    if (size && !readable(text, size)) return false;
    out->assign(text, size);
    return true;
}

// The radio's "now playing": a change while the drone flies pops up over it (the game's is hidden).
void radio_banner(uint8_t* manager) {
    static std::string station, track, artist;   // the game's thread's
    std::string s, t, a;
    if (!read_string(manager + 0x48, &s) || !read_string(manager + 0x08, &t) || !read_string(manager + 0x28, &a)) return;
    if (s == station && t == track && a == artist) return;
    station = std::move(s), track = std::move(t), artist = std::move(a);
    if (g_hidden.load() && !station.empty()) dronemode::helpbar_radio(station.c_str(), track.c_str(), artist.c_str());
}

bool radio_banner_guarded(uint8_t* manager) {
    __try {
        radio_banner(manager);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void d_hud_radio(uint8_t* manager, int event, void* code, void* payload) {
    o_hud_radio(manager, event, code, payload);
    static bool failed = false;
    if (event != 0x10 || failed) return;
    if (!radio_banner_guarded(manager)) {
        failed = true;
        logf("drone: crashed reading the radio; no station shown from now");
    }
}

// ---- each frame (the input update's thread) ---------------------------------------------------
struct Queue {
    void* proxy;
    uint8_t** blocks;
    std::size_t capacity, start, count;
};
uint32_t* permissions(const Queue& q, std::size_t i) {
    uint8_t* block = q.blocks[((q.start + i) / 2) & (q.capacity - 1)];
    return block ? reinterpret_cast<uint32_t*>(block + ((q.start + i) % 2) * 8 + 4) : nullptr;
}
bool queue_of(uint8_t* input, Queue* q) {
    std::memcpy(q, input + INPUT_CONTEXTS, sizeof *q);
    return q->count && q->blocks && q->capacity && q->capacity <= 4096 && !(q->capacity & (q->capacity - 1)) &&
           q->count <= q->capacity * 2;
}

uint32_t* g_taken = nullptr;   // the permissions whose driving bit is the drone's
std::atomic<const FH2AnnaApi*> g_anna{nullptr};   // FH2 ANNA's interface (version 5 for hold_input)
void* g_switched  = nullptr;   // the director whose view the drone changed
int g_previous_group = -1, g_drone_group = -1;

// The car's input: the drone's while it flies.
void take_input(uint8_t* input) {
    Queue q;
    const bool ok   = queue_of(input, &q);
    uint32_t* front = ok ? permissions(q, 0) : nullptr;
    if (g_taken && (!g_on.load() || front != g_taken)) {   // over, or another context in front: given back
        if (ok)
            for (std::size_t i = 0; i < q.count; ++i)
                if (permissions(q, i) == g_taken) *g_taken |= 1;   // only while it's still a context
        g_taken = nullptr;
    }
    g_driving = front && ((*front & 1) || front == g_taken);
    if (g_on.load() && !g_taken && front && (*front & 1)) g_taken = front;
    if (g_taken) *g_taken &= ~1u;
    // FH2 ANNA told, so its autodrive doesn't take the drone's hold for a menu (and stop in a race)
    const bool held = g_taken != nullptr;
    if (held != g_input_taken.exchange(held))
        if (const FH2AnnaApi* anna = g_anna.load(); anna && anna->size >= offsetof(FH2AnnaApi, hold_input) + sizeof(anna->hold_input))
            anna->hold_input(held ? 1 : 0);
}

// Back to the view the drone changed from, if it's still the drone's.
void restore_view() {
    void* d    = g_switched;
    g_switched = nullptr;
    if (!d || director() != d) return;
    if (group_of(d) == g_drone_group && set_group(d, g_previous_group)) logf("drone: the view's back (group %d)", g_previous_group);
}

// The game's radio a station on (or back), as its own D-pad left / right does.
void change_station(bool next) {
    void* uis;
    if (!get(at(RVA_RADIO_UIS), &uis) || !uis) return;
    struct {
        void* ui;
        uint8_t* count;   // std::shared_ptr's count: uses at +8, weak at +0xC; vtable [0] destroy, [1] delete
    } radio{};
    game<GetRadioUiFn>(RVA_GET_RADIO_UI)(uis, &radio);
    if (radio.ui) game<StationFn>(RVA_CHANGE_STATION)(radio.ui, next ? 1 : 0);
    if (radio.count && InterlockedDecrement(reinterpret_cast<volatile LONG*>(radio.count + 8)) == 0) {
        auto* vt = *reinterpret_cast<void (***)(void*)>(radio.count);
        vt[0](radio.count);
        if (InterlockedDecrement(reinterpret_cast<volatile LONG*>(radio.count + 0xC)) == 0) vt[1](radio.count);
    }
}

void tick(uint8_t* input) {
    if (input) take_input(input);
    // D-pad left / right while it flies: the radio (a few presses at most a frame)
    if (const int n = g_stations.exchange(0); n && g_on.load() && g_radio_ok)
        for (int i = 0; i < (n < 0 ? -n : n) && i < 3; ++i) change_station(n > 0);
    // asked for, and the camera didn't come up
    if (g_want.load() && GetTickCount() - g_want_at.load() > kWantMs) {
        g_want = nullptr;
        logf("drone: the cockpit camera didn't update; no drone");
        restore_view();
    }
    // the director showing another camera (an event, a replay): over
    if (g_on.load() && g_written.load() && active_camera(director()) != g_cam.load()) end();
    if (g_ended.exchange(false)) restore_view();
    // the HUD off, and the button help on, while the drone has the driving input (not over the pause)
    g_hidden = g_on.load() && g_taken;
    dronemode::helpbar_show(g_hidden.load(), !g_help_off.load());
}

bool tick_guarded(uint8_t* input) {
    __try {
        tick(input);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_taken       = nullptr;
        if (g_input_taken.exchange(false))
            if (const FH2AnnaApi* anna = g_anna.load(); anna && anna->size >= offsetof(FH2AnnaApi, hold_input) + sizeof(anna->hold_input))
                anna->hold_input(0);
        g_hidden      = false;
        dronemode::helpbar_show(false, false);
        return false;
    }
}

uintptr_t d_input_update(void* inputs, float dt) {
    const uintptr_t r  = o_input_update(inputs, dt);
    static bool failed = false;
    if (failed) return r;
    uint8_t* all   = *reinterpret_cast<uint8_t**>(at(RVA_INPUTS));
    uint8_t* input = all ? *reinterpret_cast<uint8_t**>(all + inputs_current()) : nullptr;
    if (!tick_guarded(input)) {
        failed = true;
        g_on   = false;
        logf("drone: crashed in the input update; off from now");
    }
    return r;
}

// ---- ANNA's entry (the HUD's thread) ----------------------------------------------------------
bool possible() {
    if (!g_hooked.load() || g_on.load() || g_want.load() || !g_driving.load()) return false;
    void* d = director();
    if (!d || group_of(d) == kGroupReplayShots) return false;   // FH2 ANNA's autodrive cinematic camera
    return mounted(active_camera(d)) || mounted_group(d, false) >= 0;
}

void start() {
    if (!possible()) return;
    void* d      = director();
    void* camera = active_camera(d);
    if (!mounted(camera)) {
        const int group = mounted_group(d, false), previous = group_of(d);
        if (group < 0 || !set_group(d, group) || !mounted(camera = active_camera(d))) {
            logf("drone: couldn't change to a cockpit camera (from group %d); the director's groups:", previous);
            mounted_group(d, true);
            if (group >= 0 && group_of(d) == group) set_group(d, previous);
            return;
        }
        g_switched = d, g_previous_group = previous, g_drone_group = group;
        logf("drone: changed the view to group %d (from %d)", group, previous);
    }
    g_want_at = GetTickCount();
    g_want    = camera;
}

int entry_enabled(void*, const char*) {
    __try {
        return possible() ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void entry_chosen(void*, const char*) {
    __try {
        start();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_want = nullptr;
        logf("drone: crashed starting");
    }
}

// ---- starting -----------------------------------------------------------------------------------
// A slot another mod changed outside the platform: the function it put there, hooked (once, for
// one kind of slot: the detour answers for that kind).
bool take_foreign_slot(int i, void* fn) {
    static void* taken[3 * kSlotCount] = {};
    static int kind[3 * kSlotCount]    = {};
    static int n                       = 0;
    const auto at = reinterpret_cast<uintptr_t>(fn);
    if (!fn || (at >= reinterpret_cast<uintptr_t>(g_base) && at < reinterpret_cast<uintptr_t>(g_base) + 0x4000000)) return false;
    HMODULE owner       = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(fn), &owner))
        GetModuleFileNameA(owner, name, sizeof name);
    for (int k = 0; k < n; ++k)
        if (taken[k] == fn) {
            if (kind[k] == i % kSlotCount) return true;   // hooked already, for this kind
            logf("%s's function %p is in two kinds of car drawing slot: left alone", name, fn);
            return false;
        }
    FH2Hook* h = g_api->hook_function(g_mod, "another mod's cockpit camera car drawing", fn, reinterpret_cast<void*>(kSlotDetours[i]),
                                      reinterpret_cast<void**>(&o_slot[i]));
    if (!h) return false;
    g_api->enable_hooks(g_mod, h);
    taken[n] = fn, kind[n] = i % kSlotCount, ++n;
    logf("the car drawing slot +0x%llX had %s's function %p: hooked that instead", static_cast<unsigned long long>(kSlots[i % kSlotCount]), name, fn);
    return true;
}

bool hook_all() {
    struct F {
        uintptr_t rva;
        const char* name;
        void* detour;
        void** out;
    };
    const F camera[] = {
        {RVA_MOUNTED_UPDATE, "the cockpit cameras' update", reinterpret_cast<void*>(&d_update), reinterpret_cast<void**>(&o_update)},
        {RVA_MOUNTED_VIEW, "the cockpit cameras' view", reinterpret_cast<void*>(&d_view), reinterpret_cast<void**>(&o_view)},
        {RVA_MOUNTED_FOV, "the cockpit cameras' field of view", reinterpret_cast<void*>(&d_fov), reinterpret_cast<void**>(&o_fov)},
        {RVA_INPUT_UPDATE, "the input update", reinterpret_cast<void*>(&d_input_update), reinterpret_cast<void**>(&o_input_update)},
    };
    FH2Hook* made[4] = {};
    for (int i = 0; i < 4; ++i)
        if (!(made[i] = g_api->hook_function(g_mod, camera[i].name, at(camera[i].rva), camera[i].detour, camera[i].out))) {
            logf("the game's camera or input code isn't as expected: no drone");
            return false;
        }
    // how the car's drawn: without these the drone still flies, the car maybe unseen from outside
    int slots = 0;
    for (int v = 0; v < 3; ++v)
        for (int s = 0; s < kSlotCount; ++s) {
            const int i = v * kSlotCount + s;
            if (!at(kVtables[v])) continue;   // not known in Fast & Furious
            void** slot = reinterpret_cast<void**>(at(kVtables[v]) + kSlots[s]);
            if (FH2Hook* h = g_api->hook_pointer(g_mod, "the cockpit cameras' car drawing", slot, reinterpret_cast<void*>(kSlotDetours[i]),
                                                 reinterpret_cast<void**>(&o_slot[i]))) {
                g_api->enable_hooks(g_mod, h), ++slots;
                continue;
            }
            // another mod (Camera Mods) put its own function there: that function's hooked instead
            if (take_foreign_slot(i, *slot)) ++slots;
        }
    // the world's collision, for "collide with the world" off: without it the drone just collides
    if (FH2Hook* h = g_api->hook_function(g_mod, "the cockpit cameras' collision", at(RVA_MOUNTED_COLLIDE), reinterpret_cast<void*>(&d_collide),
                                          reinterpret_cast<void**>(&o_collide)))
        g_api->enable_hooks(g_mod, h);
    else
        logf("the game's camera collision isn't as expected: the drone can't fly through the world");
    if (slots < 3 * kSlotCount)
        logf("%d of the cockpit cameras' car drawing slots aren't as expected: the car may not show whole from the drone", 3 * kSlotCount - slots);
    // the radio (D-pad left / right): its code as known, or the D-pad leaves it alone
    static const uint8_t kStationStart[] = {0x48, 0x8B, 0xC4, 0x57, 0x48, 0x83, 0xEC, 0x70};
    static const uint8_t kGetUiStart[]   = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x49, 0x08};
    // as known, or another mod's hook on it (a jmp to its detour, which goes on to the game's)
    auto code_is = [](uintptr_t rva, const uint8_t* bytes, size_t n) {
        const uint8_t* code = at(rva);
        return code && readable(code, n) && (!std::memcmp(code, bytes, n) || code[0] == 0xE9 || (code[0] == 0xFF && code[1] == 0x25));
    };
    g_radio_ok = code_is(RVA_CHANGE_STATION, kStationStart, sizeof kStationStart) && code_is(RVA_GET_RADIO_UI, kGetUiStart, sizeof kGetUiStart);
    if (!g_radio_ok) logf("the game's radio code isn't as expected: the D-pad can't change the station from the drone");
    if (FH2Hook* h = g_api->hook_function(g_mod, "the radio's HUD (now playing)", at(RVA_HUD_RADIO), reinterpret_cast<void*>(&d_hud_radio),
                                          reinterpret_cast<void**>(&o_hud_radio)))
        g_api->enable_hooks(g_mod, h);
    else
        logf("the radio's HUD isn't as expected: the drone can't show the station");
    // the HUD off (X): all three or none
    const F ui[] = {
        {RVA_UI_WAIT, "the UI's render wait", reinterpret_cast<void*>(&d_wait), reinterpret_cast<void**>(&o_wait)},
        {RVA_UI_DRAW, "the UI's draw", reinterpret_cast<void*>(&d_draw), reinterpret_cast<void**>(&o_draw)},
        {RVA_UI_PRESENT, "the UI's present", reinterpret_cast<void*>(&d_present), reinterpret_cast<void**>(&o_present)},
    };
    FH2Hook* ui_made[3] = {};
    bool ui_ok          = true;
    for (int i = 0; i < 3 && ui_ok; ++i)
        ui_ok = (ui_made[i] = g_api->hook_function(g_mod, ui[i].name, at(ui[i].rva), ui[i].detour, ui[i].out)) != nullptr;
    if (ui_ok)
        for (FH2Hook* h : ui_made) g_api->enable_hooks(g_mod, h);
    else
        logf("the UI's drawing isn't as expected: X can't hide the HUD");
    for (FH2Hook* h : made) g_api->enable_hooks(g_mod, h);
    return true;
}

void add_to_anna() {
    g_api->wait_for_mods(30000);
    auto* anna = static_cast<const FH2AnnaApi*>(g_api->get_interface(FH2ANNA_INTERFACE, 5));
    if (!anna) {
        anna = static_cast<const FH2AnnaApi*>(g_api->get_interface(FH2ANNA_INTERFACE, 4));
        if (anna) logf("FH2 ANNA is older than 1.1.0 (no hold_input): in races its Auto Drive stops when the drone flies");
    }
    g_anna = anna;
    if (!anna) {
        logf("FH2 ANNA (1.0 or later) isn't installed: nothing starts the drone");
        return;
    }
    FH2AnnaEntry e{};
    e.size      = sizeof e;
    e.key       = "dronemode.drone";
    e.parent    = nullptr;   // ANNA's top list
    // L10N(max=24): the drone's entry in FH2 ANNA's menu
    e.label     = FH2_TR(dronemode::l10n_api(), dronemode::l10n_mod(), "anna.entry", "Drone Mode");
    e.label_now = [](void*, const char*) {   // in the game's language now, each time ANNA asks
        return FH2_TR(dronemode::l10n_api(), dronemode::l10n_mod(), "anna.entry", "Drone Mode");
    };
    e.on_choose = entry_chosen;
    e.enabled   = entry_enabled;
    if (!anna->add_entry(&e)) logf("couldn't add Drone Mode to ANNA's menu");
}

DWORD WINAPI start_thread(LPVOID) {
    add_to_anna();   // first: an entry that can be greyed out has to be in before the HUD loads
    g_base = static_cast<uint8_t*>(g_api->wait_for_code(0xFFFFFFFFu));
    if (!g_base) return 0;
    dronemode::set_game_base(g_base);
    if (hook_all()) {
        dronemode::helpbar_start(g_api->game_dir, [](const char* line) { g_api->log(g_mod, line); });
        g_hooked = true;
        logf("ready: Drone Mode is in ANNA's menu");
    }
    return 0;
}

void invert_changed(void*, const char*, int value) {
    g_invert = value != 0;
    WritePrivateProfileStringW(L"Drone", L"InvertLook", value ? L"1" : L"0", g_ini.c_str());
}

void collide_changed(void*, const char*, int value) {
    g_collide = value != 0;
    WritePrivateProfileStringW(L"Drone", L"Collide", value ? L"1" : L"0", g_ini.c_str());
}

} // namespace

FH2MOD_EXPORT int fh2mod_init(const FH2ModApi* api) {
    if (api->api_version < 4) return 1;
    g_api = api;
#ifdef FH2MOD_GAME_FF
    // Which game (API 13). Asking also tells the platform Drone Mode knows: in Fast & Furious it refuses the hooks
    // of a mod that never asked, as one made for FH2's addresses.
    dronemode::g_ff = api->api_version >= 13 && api->game() == FH2MOD_GAME_FF;
#endif
    FH2ModInfo info{};
    info.size             = sizeof info;
    info.name             = "ANNA Drone Mode";
    info.version          = DRONEMODE_VERSION;
    info.github_repo      = "qiangqiang101/FH2-ANNA-DroneMode";
    info.platform_version = FH2MOD_PLATFORM_VERSION;
    info.check_updates    = 1;
    info.description      = FH2_TR_DESCRIPTION("Drone Mode in FH2 ANNA's menu: fly the camera away from the car on the controller.");
    g_mod                 = api->register_mod(&info);
    if (!g_mod) return 1;
    dronemode::lang_init(api, g_mod);   // the translations, straight after register_mod
    g_ini    = dronemode::mods_dir(api->azimuth_dir) + L"\\ANNADroneMode.ini";
    g_invert = GetPrivateProfileIntW(L"Drone", L"InvertLook", 0, g_ini.c_str()) != 0;
    FH2Setting s{};
    s.size        = sizeof s;
    s.key         = "InvertLook";
    s.label       = FH2_TR(api, g_mod, "row.InvertLook.label", "Drone: invert look");
    s.description = FH2_TR(api, g_mod, "row.InvertLook.description", "Right stick up looks down while flying the drone.");
    s.value       = g_invert.load() ? 1 : 0;
    s.on_change   = invert_changed;
    api->add_setting(g_mod, &s);
    g_collide     = GetPrivateProfileIntW(L"Drone", L"Collide", 1, g_ini.c_str()) != 0;
    s             = FH2Setting{};
    s.size        = sizeof s;
    s.key         = "Collide";
    s.label       = FH2_TR(api, g_mod, "row.Collide.label", "Drone: collide with the world");
    s.description = FH2_TR(api, g_mod, "row.Collide.description", "Off: the drone flies through the ground and buildings.");
    s.value       = g_collide.load() ? 1 : 0;
    s.on_change   = collide_changed;
    api->add_setting(g_mod, &s);
    static const DroneModeApi drone_api = {
        sizeof(DroneModeApi),
        [] { return g_hidden.load() ? 1 : 0; },   // flying, and not under the pause or a menu
        [](DroneModeInputFn fn) { g_more_input = fn; },
        [](const DroneModeHelpKeys* keys) { dronemode::helpbar_keys(keys); },
    };
    api->publish_interface(g_mod, DRONEMODE_INTERFACE, 1, &drone_api);   // for a keyboard and mouse mod
    if (HANDLE t = CreateThread(nullptr, 0, start_thread, nullptr, 0, nullptr)) CloseHandle(t);
    return 0;
}
