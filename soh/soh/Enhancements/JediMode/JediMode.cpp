// Jedi Mode: keyboard-only energy blade stances for Link.
// All art and motion is read from jedilink.pak, which each player builds from their own files. Nothing is bundled here.
//   1 draw / put away, 2 blade type (single, dual, staff), 3 blade color
//   Blade out: mouse look, WASD, Shift walk, Space jump (hold to go higher), C crouch, left mouse or Ctrl swing,
//   right mouse or Alt throws the blade (kicks with the staff), L or middle mouse changes style, R or Enter is the game's own A button, Tab or M opens the pause menu.
#include "JediMode.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/frame_interpolation.h"
#include "soh/Notification/Notification.h"
#include "soh/cvar_prefixes.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/window/Window.h>
#include <ship/window/gui/Gui.h>
#include <spdlog/spdlog.h>
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" {
#include "macros.h"
#include "functions.h"
#include "variables.h"
extern PlayState* gPlayState;
extern Gfx* gPlayerLeftHandClosedDLs[];
extern Gfx* sPlayerRightHandClosedDLs[];
void Player_UseItem(PlayState* play, Player* player, s32 item);
void Player_Action_Roll(Player* player, PlayState* play);
void Player_Action_Idle(Player* player, PlayState* play);
void Player_Action_TurnInPlace(Player* player, PlayState* play);
void Player_Action_80840450(Player* player, PlayState* play); // locked on, standing
void Player_Action_808407CC(Player* player, PlayState* play); // targeting, standing
void Player_Action_80840DE4(Player* player, PlayState* play); // targeting, side walk
void Player_Action_808414F8(Player* player, PlayState* play); // targeting, back walk
void Player_Action_8084170C(Player* player, PlayState* play);
void Player_Action_808417FC(Player* player, PlayState* play);
void Player_Action_8084193C(Player* player, PlayState* play);
void Player_Action_80842180(Player* player, PlayState* play); // running
void Player_Action_8084227C(Player* player, PlayState* play);
void Player_Action_808423EC(Player* player, PlayState* play);
void Player_Action_8084251C(Player* player, PlayState* play);
void Player_Action_8084279C(Player* player, PlayState* play);
void Player_Action_8084411C(Player* player, PlayState* play); // in the air
void func_80839F90(Player* player, PlayState* play);          // stand still
void func_80838940(Player* player, LinkAnimationHeader* anim, f32 speedY, PlayState* play, u16 sfxId); // jump
void Mouse_GetDelta(s32* x, s32* y);
}

namespace {
constexpr int kLimbs = 22;       // root position + 21 rotations
constexpr int kFrameValues = 75; // the above as Vec3s, child root position, right and left blade angle in the hand
constexpr int kUpper = 10;       // limbs from here up are the upper body
constexpr float kChildScale = 0.6923f;
constexpr int kFadeTicks = 4;

struct Clip {
    int frames;
    float fps;
    const s16* data;
};
struct Tex {
    int w, h;
    u8* data;
};
struct Hilt {
    std::vector<Vtx> vtx;
    std::vector<Gfx> dl;
    float blade1, blade2, length;
};
struct Quat {
    float w, x, y, z;
};
struct Pose {
    Vec3f root;
    Quat rot[kLimbs];
    Quat blade[2]; // right, left
};

std::vector<u8> sPak;
std::unordered_map<std::string, Clip> sClips;
std::unordered_map<std::string, Tex> sTex;
std::unordered_map<std::string, Hilt> sHilts;
bool sLoaded = false;

enum BladeType { SINGLE, DUAL, STAFF, BLADE_TYPE_MAX };
const char* const kStance[] = { "BOTH_STAND2", "BOTH_SABERDUAL_STANCE", "BOTH_SABERSTAFF_STANCE" };
const char* const kWalk[] = { "BOTH_WALK2", "BOTH_WALK_DUAL", "BOTH_WALK_STAFF" };
const char* const kRun[] = { "BOTH_RUN2", "BOTH_RUN_DUAL", "BOTH_RUN_STAFF" };
const char* const kWalkBack[] = { "BOTH_WALKBACK2", "BOTH_WALKBACK_DUAL", "BOTH_WALKBACK_STAFF" };
const char* const kRunBack[] = { "BOTH_RUNBACK2", "BOTH_RUNBACK2", "BOTH_RUNBACK2" };
const char* const kColors[] = { "blue", "green", "red", "yellow", "orange", "purple" };

bool sActive = false;
int sType = SINGLE;
int sColor = 0;
float sExtend = 0.0f; // 0 = blade in, 1 = fully out
int sItemGrace = 0;
Pose sPose;
bool sPoseValid = false;
bool sKeyWas[32];

// One body half playing one clip, with a short blend whenever the clip changes.
struct Track {
    const Clip* clip = nullptr;
    float frame = 0.0f;
    int fade = 0;
    Pose from, out;
    bool valid = false;
};
Track sLegs, sTorso;

// Swings, named by the side the blade starts from and ends on.
enum Side { BR, R, TR, T, TL, L, BL, B, SIDE_MAX };
const char* const kSide[] = { "BR", "_R", "TR", "T_", "TL", "_L", "BL", "B_" };
const Side kSwingEnd[] = { TL, L, BL, B, BR, Side::R, TR, B }; // by start side
enum Phase { READY, WINDUP, SWING, LINK, RECOVER, KICK, PARRY };
Phase sPhase = READY;
Side sFrom = Side::R;
int sChain = 0;
int sStyle = 2; // 1 fast, 2 medium, 3 strong
const Clip* sSwing = nullptr;
float sSwingFrame = 0.0f;
bool sAttackQueued = false;

// Movement, in Jedi Academy units (one unit is kUnit of the game's, before Link's own size).
constexpr float kUnit = 0.866f;
constexpr float kTick = 0.05f;
bool sControl = false; // Jedi Academy controls are in charge this frame
float sYaw = 0.0f, sPitch = 0.0f; // degrees
float sVelX = 0.0f, sVelZ = 0.0f;
float sMoveF = 0.0f, sMoveR = 0.0f;
bool sWalk = false, sCrouch = false, sAir = false, sJumpHeld = false;
float sJumpStartY = 0.0f;
int sLand = 0;
const char* sAirClip = "BOTH_JUMP1";

bool sCamValid = false;
Vec3f sCamTarget, sCamEye;
bool sFixed = false; // the scene insists on its own camera

// The thrown blade.
enum Throw { HELD, AWAY, COMING };
Throw sThrow = HELD;
Vec3f sThrowPos;
float sThrowSpin = 0.0f;
int sThrowTicks = 0;

Vec3f sHeadCenter;
bool sHeadKnown = false;
Vec3f sHandPos;

bool sSwapped = false;
Vec3s sSavedJoints[kLimbs];
u8 sSavedTypes[3];
Gfx** sSavedDLists[4];

Quat Mul(const Quat& a, const Quat& b) {
    return { a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
             a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w };
}

Quat FromEuler(const s16* r) {
    constexpr float k = 3.14159265f / 65536.0f; // half angle
    const float x = r[0] * k, y = r[1] * k, z = r[2] * k;
    return Mul(Mul({ cosf(z), 0, 0, sinf(z) }, { cosf(y), 0, sinf(y), 0 }), { cosf(x), sinf(x), 0, 0 });
}

Vec3s ToEuler(const Quat& q) {
    constexpr float k = 32768.0f / 3.14159265f;
    const float m20 = 2 * (q.x * q.z - q.w * q.y);
    auto s = [](float rad) { return (s16)(s32)lroundf(rad * k); };
    return { s(atan2f(2 * (q.y * q.z + q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y))),
             s(asinf(std::clamp(-m20, -1.0f, 1.0f))),
             s(atan2f(2 * (q.x * q.y + q.w * q.z), 1 - 2 * (q.y * q.y + q.z * q.z))) };
}

// Very fast wrist turns cannot be blended safely, so those hold the first pose instead.
Quat Blend(const Quat& a, Quat b, float t, bool guard) {
    float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (guard && fabsf(d) < 0.5f) {
        return a;
    }
    if (d < 0) {
        b = { -b.w, -b.x, -b.y, -b.z };
    }
    Quat q = { a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
    const float n = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return n < 1e-4f ? a : Quat{ q.w / n, q.x / n, q.y / n, q.z / n };
}

Vec3f Lerp(const Vec3f& a, const Vec3f& b, float t) {
    return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
}

Pose Sample(const Clip& c, float frame) {
    const int i = std::min((int)frame, c.frames - 1);
    const s16* a = c.data + i * kFrameValues;
    const s16* b = c.data + ((i + 1) % c.frames) * kFrameValues;
    const float t = frame - (float)i;
    const int r = LINK_IS_ADULT ? 0 : 66;
    Pose p;
    p.root = Lerp({ (f32)a[r], (f32)a[r + 1], (f32)a[r + 2] }, { (f32)b[r], (f32)b[r + 1], (f32)b[r + 2] }, t);
    for (int l = 1; l < kLimbs; l++) {
        p.rot[l] = Blend(FromEuler(a + l * 3), FromEuler(b + l * 3), t, true);
    }
    for (int h = 0; h < 2; h++) {
        p.blade[h] = Blend(FromEuler(a + 69 + h * 3), FromEuler(b + 69 + h * 3), t, true);
    }
    return p;
}

const Clip* Find(const std::string& name) {
    auto it = sClips.find(name);
    return it == sClips.end() ? nullptr : &it->second;
}

void Play(Track& t, const Clip* clip, float frame) {
    if (clip == nullptr) {
        return;
    }
    if (t.clip != clip) {
        if (t.valid) {
            t.from = t.out;
            t.fade = kFadeTicks;
        }
        t.clip = clip;
    }
    t.frame = frame;
}

void Finish(Track& t, bool loop) {
    const float last = (float)(t.clip->frames - 1);
    Pose p = Sample(*t.clip, loop ? t.frame : std::min(t.frame, last));
    if (t.fade > 0) {
        const float k = 1.0f - (float)--t.fade / kFadeTicks;
        p.root = Lerp(t.from.root, p.root, k);
        for (int l = 1; l < kLimbs; l++) {
            p.rot[l] = Blend(t.from.rot[l], p.rot[l], k, false);
        }
        for (int h = 0; h < 2; h++) {
            p.blade[h] = Blend(t.from.blade[h], p.blade[h], k, false);
        }
    }
    t.out = p;
    t.valid = true;
}

void BuildHilt(Hilt& h, const std::vector<u16>& tris) {
    // Vertices are unpacked to three per triangle and loaded 30 at a time.
    for (size_t i = 0; i < h.vtx.size(); i += 30) {
        const int n = (int)std::min<size_t>(30, h.vtx.size() - i);
        Gfx cmd[4];
        Gfx* g = cmd;
        gSPVertex(g++, (uintptr_t)&h.vtx[i], n, 0);
        h.dl.insert(h.dl.end(), cmd, g);
        for (int v = 0; v < n; v += 3) {
            g = cmd;
            gSP1Triangle(g++, v, v + 1, v + 2, 0);
            h.dl.insert(h.dl.end(), cmd, g);
        }
    }
    Gfx end[2];
    Gfx* g = end;
    gSPEndDisplayList(g++);
    h.dl.insert(h.dl.end(), end, g);
}

bool Load() {
    const std::string path = Ship::Context::GetPathRelativeToAppDirectory("jedilink.pak");
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        SPDLOG_WARN("Jedi Mode: {} not found, mode is off", path);
        return false;
    }
    sPak.assign(std::istreambuf_iterator<char>(f), {});
    size_t o = 4;
    bool ok = sPak.size() > 16 && memcmp(sPak.data(), "JLK2", 4) == 0;
    auto read = [&](void* dst, size_t n) {
        if (!ok || o + n > sPak.size()) {
            ok = false;
            memset(dst, 0, n);
            return;
        }
        memcpy(dst, &sPak[o], n);
        o += n;
    };
    auto u = [&] { u32 v; read(&v, 4); return v; };
    auto fl = [&] { float v; read(&v, 4); return v; };
    auto name = [&] { char b[33] = {}; read(b, 32); return std::string(b); };
    auto fits = [&](size_t off, size_t n) { return ok = ok && off <= sPak.size() && n <= sPak.size() - off; };

    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name();
        const u32 frames = u();
        const float fps = fl();
        const u32 off = u();
        if (frames > 0 && frames < 10000 && off % 2 == 0 && fits(off, frames * kFrameValues * 2)) {
            sClips[id] = { (int)frames, fps, (const s16*)&sPak[off] };
        }
    }
    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name();
        const u32 w = u(), h = u(), off = u();
        if (w <= 64 && h <= 64 && fits(off, w * h * 4)) {
            sTex[id] = { (int)w, (int)h, &sPak[off] };
        }
    }
    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name();
        const u32 nv = u(), nt = u(), off = u();
        Hilt h;
        h.blade1 = fl();
        h.blade2 = fl();
        h.length = fl();
        const size_t triOff = off + ((nv * 14 + 1) & ~1u);
        if (nv > 5000 || nt > 5000 || !fits(triOff, nt * 6)) {
            ok = false;
            break;
        }
        std::vector<u16> tris(nt * 3);
        memcpy(tris.data(), &sPak[triOff], nt * 6);
        for (u16 t : tris) {
            if (t >= nv) {
                ok = false;
                break;
            }
            s16 p[5];
            memcpy(p, &sPak[off + t * 14], 10);
            Vtx v = {};
            v.n.ob[0] = p[0], v.n.ob[1] = p[1], v.n.ob[2] = p[2];
            v.n.tc[0] = p[3], v.n.tc[1] = p[4];
            memcpy(v.n.n, &sPak[off + t * 14 + 10], 3);
            v.n.a = 255;
            h.vtx.push_back(v);
        }
        sHilts[id] = std::move(h);
        BuildHilt(sHilts[id], tris);
    }
    for (int i = 0; i < BLADE_TYPE_MAX; i++) {
        ok = ok && sClips.count(kStance[i]);
    }
    SPDLOG_INFO("Jedi Mode: {} moves, {} textures, {} hilts, ok={}", sClips.size(), sTex.size(), sHilts.size(), ok);
    return ok && sHilts.count("saber_1") && sHilts.count("saber_dual_1") && sTex.count("saber_1") &&
           sTex.count("saber_dual_1") && sTex.count("line_blue") && sTex.count("glow_blue");
}

bool MenuOpen() {
    return ImGui::GetIO().WantTextInput ||
           Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible();
}

bool KeyPressed(int slot, bool isDown) {
    const bool down = !MenuOpen() && isDown;
    const bool pressed = down && !sKeyWas[slot];
    sKeyWas[slot] = down;
    return pressed;
}

bool Down(ImGuiKey key) {
    return !MenuOpen() && ImGui::IsKeyDown(key);
}

constexpr u32 kBusy = PLAYER_STATE1_LOADING | PLAYER_STATE1_DEAD | PLAYER_STATE1_GETTING_ITEM |
                      PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_HANGING_OFF_LEDGE | PLAYER_STATE1_CLIMBING_LEDGE |
                      PLAYER_STATE1_CLIMBING_LADDER | PLAYER_STATE1_ON_HORSE | PLAYER_STATE1_IN_WATER |
                      PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE;

// The blade stays hidden here and Link behaves exactly as normal.
bool Busy(Player* p) {
    return (p->stateFlags1 & kBusy) || p->csAction != 0 || (p->stateFlags2 & PLAYER_STATE2_CRAWLING);
}

// Jumping, rolling and getting hurt keep Link's own motion for now, blade still in hand.
bool CanPose(Player* p) {
    return !Busy(p) && (p->actor.bgCheckFlags & 1) && p->actionFunc != Player_Action_Roll &&
           !(p->stateFlags1 & (PLAYER_STATE1_JUMPING | PLAYER_STATE1_FREEFALL | PLAYER_STATE1_DAMAGED |
                               PLAYER_STATE1_FIRST_PERSON)) &&
           !(p->stateFlags2 & (PLAYER_STATE2_GRABBING_DYNAPOLY | PLAYER_STATE2_MOVING_DYNAPOLY |
                               PLAYER_STATE2_GRABBED_BY_ENEMY));
}

int StyleGroup() {
    return sType == DUAL ? 6 : sType == STAFF ? 7 : sStyle;
}

const char* Stance() {
    if (sType != SINGLE) {
        return kStance[sType];
    }
    return sStyle == 1 ? "BOTH_SABERFAST_STANCE" : sStyle == 3 ? "BOTH_SABERSLOW_STANCE" : "BOTH_STAND2";
}

std::string SwingName(char kind, const char* a, const char* b) {
    return std::string("BOTH_") + kind + std::to_string(StyleGroup()) + "_" + a + "_" + b;
}

// Which side the next swing starts from, picked by the direction Link is moving.
Side PickSwing(bool chaining) {
    if (sMoveR > 0) {
        return sMoveF > 0 ? TL : sMoveF < 0 ? BL : L;
    }
    if (sMoveR < 0) {
        return sMoveF > 0 ? TR : sMoveF < 0 ? BR : Side::R;
    }
    if (sMoveF != 0) {
        return T;
    }
    if (!chaining) {
        return Side::R;
    }
    const Side end = kSwingEnd[sFrom]; // standing still: swing back from wherever the blade ended up
    return end == B ? BR : end;
}

void SetPhase(Phase phase, const Clip* clip) {
    sPhase = clip == nullptr ? READY : phase;
    sSwing = clip;
    sSwingFrame = 0.0f;
}

void StartSwing(Player* p) {
    SetPhase(SWING, Find(SwingName('A', kSide[sFrom], kSide[kSwingEnd[sFrom]])));
    p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0;
    sChain++;
}

bool Swinging() {
    return sPhase != READY && sPhase != PARRY;
}

bool ChainAllowed() {
    if (sType != SINGLE || sStyle == 1) {
        return true;
    }
    return sChain < (sStyle == 3 ? 2 : 5);
}

void UpdateSwing(Player* p, bool attackHeld, bool attackPressed) {
    sAttackQueued = attackHeld || (sAttackQueued && sPhase != READY) || attackPressed;
    if (sThrow != HELD && sType != DUAL) { // empty handed until it comes back
        sAttackQueued = false;
        return;
    }
    if (sPhase == READY || (sPhase == PARRY && sAttackQueued)) {
        if (sAttackQueued) {
            sAttackQueued = attackHeld;
            sChain = 0;
            sFrom = PickSwing(false);
            const std::string g = std::to_string(StyleGroup());
            const std::string home = sType == SINGLE ? "1" : g;
            SetPhase(WINDUP, Find("BOTH_S" + g + "_S" + home + "_" + kSide[sFrom]));
        }
        return;
    }
    float speed = sSwing->fps / 20.0f;
    if (sPhase == LINK && sType == SINGLE && sStyle != 2) {
        speed *= sStyle == 1 ? 1.5f : 0.75f;
    }
    sSwingFrame += speed;
    // A parry is over in two frames, so its last one is held long enough to be seen.
    if (sSwingFrame < (float)(sSwing->frames - 1) + (sPhase == PARRY ? 5.0f : 0.0f)) {
        return;
    }
    if (sPhase == WINDUP || sPhase == LINK) {
        StartSwing(p);
    } else if (sPhase == SWING && sAttackQueued && ChainAllowed()) {
        sAttackQueued = attackHeld;
        Side end = kSwingEnd[sFrom];
        end = end == B ? BR : end;
        sFrom = PickSwing(true);
        if (end == sFrom) {
            StartSwing(p);
        } else {
            SetPhase(LINK, Find(SwingName('T', kSide[end], kSide[sFrom])));
        }
    } else if (sPhase == SWING) {
        const std::string home = sType == SINGLE ? "S1" : "S" + std::to_string(StyleGroup());
        SetPhase(RECOVER, Find(SwingName('R', kSide[kSwingEnd[sFrom]], home.c_str())));
    } else {
        SetPhase(READY, nullptr);
        sAttackQueued = attackHeld;
    }
}

void StopSwing(Player* p) {
    SetPhase(READY, nullptr);
    sAttackQueued = false;
    p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0;
}

float BodyScale() {
    return LINK_IS_ADULT ? kUnit : kUnit * 0.8f; // child speed; matches his shorter legs without crawling
}

bool CameraLine(Vec3f from, Vec3f to, Vec3f* out);

// The thrown blade flies to where the camera points, waits there while the button is held, then comes home.
void UpdateThrow(Player* p, bool held) {
    if (sThrow == HELD) {
        return;
    }
    const float k = LINK_IS_ADULT ? kUnit : kUnit * 0.68f;
    const float step = 1000.0f * kUnit * kTick;
    sThrowSpin += 1200.0f * kTick;
    sThrowTicks++;
    Vec3f goal = sHandPos;
    if (sThrow == AWAY) {
        const float yaw = sYaw * (3.14159265f / 180.0f), pitch = sFixed ? 0.0f : sPitch * (3.14159265f / 180.0f);
        const Vec3f eye = { p->actor.world.pos.x, p->actor.world.pos.y + 45.0f * k, p->actor.world.pos.z };
        const float reach = 400.0f * kUnit;
        goal = { eye.x + sinf(yaw) * cosf(pitch) * reach, eye.y - sinf(pitch) * reach, eye.z + cosf(yaw) * cosf(pitch) * reach };
    }
    const Vec3f d = { goal.x - sThrowPos.x, goal.y - sThrowPos.y, goal.z - sThrowPos.z };
    const float dist = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (sThrow == COMING && dist <= step) {
        sThrow = HELD;
        return;
    }
    const float t = dist > 0.0f ? std::min(1.0f, step / dist) : 0.0f;
    const Vec3f next = { sThrowPos.x + d.x * t, sThrowPos.y + d.y * t, sThrowPos.z + d.z * t };
    if (sThrow == AWAY) {
        Vec3f stop;
        const bool wall = CameraLine(sThrowPos, next, &stop);
        sThrowPos = stop;
        if (wall || (sThrowTicks >= 5 && !held) || sThrowTicks > 100) {
            sThrow = COMING;
        }
    } else {
        sThrowPos = next; // passes through things on the way back so it can never get stuck
    }
    if (sThrowTicks % 6 == 0) {
        p->meleeWeaponInfo[1].active = 0; // lets it hit again if it lingers on something
    }
}

// Speed builds and bleeds off the way it does in Jedi Academy, in small steps because the game only ticks 20 times a second.
void Accelerate(float wishX, float wishZ, float wishSpeed, bool ground) {
    constexpr int steps = 4;
    constexpr float dt = kTick / steps;
    for (int i = 0; i < steps; i++) {
        const float speed = sqrtf(sVelX * sVelX + sVelZ * sVelZ);
        if (ground && speed > 0.0f) {
            const float keep = std::max(0.0f, speed - std::max(speed, 100.0f) * 6.0f * dt) / speed;
            sVelX *= keep;
            sVelZ *= keep;
        }
        const float add = wishSpeed - (sVelX * wishX + sVelZ * wishZ);
        if (wishSpeed > 0.0f && add > 0.0f) {
            const float gain = std::min(add, (ground ? 12.0f : 4.0f) * dt * wishSpeed);
            sVelX += wishX * gain;
            sVelZ += wishZ * gain;
        }
    }
}

s16 ToBinang(float degrees) {
    return (s16)(s32)lroundf(degrees * (65536.0f / 360.0f));
}

bool IsMoveAction(PlayerActionFunc f) {
    return f == Player_Action_Idle || f == Player_Action_TurnInPlace || f == Player_Action_80840450 ||
           f == Player_Action_808407CC || f == Player_Action_80840DE4 || f == Player_Action_808414F8 ||
           f == Player_Action_8084170C || f == Player_Action_808417FC || f == Player_Action_8084193C ||
           f == Player_Action_80842180 || f == Player_Action_8084227C || f == Player_Action_808423EC ||
           f == Player_Action_8084251C || f == Player_Action_8084279C;
}

bool WantControl(Player* p) {
    return sActive && !Busy(p) && gPlayState->msgCtx.msgMode == MSGMODE_NONE &&
           !(p->stateFlags1 & (PLAYER_STATE1_DAMAGED | PLAYER_STATE1_TALKING | PLAYER_STATE1_FIRST_PERSON)) &&
           (IsMoveAction(p->actionFunc) || p->actionFunc == Player_Action_8084411C);
}

void Capture(bool on) {
    static bool captured = false;
    if (on != captured) {
        Ship::Context::GetRawInstance()->GetWindow()->SetMouseCapture(on);
        captured = on;
    }
}

// Runs before the game reads its buttons, so Space jumps instead of pausing and C crouches instead of drawing a sword.
void FilterInput() {
    Capture(sControl && sActive && !sFixed && gPlayState != nullptr && gPlayState->pauseCtx.state == 0 && !MenuOpen());
    if (gPlayState == nullptr || !sActive) {
        return;
    }
    const bool pause = KeyPressed(8, ImGui::IsKeyDown(ImGuiKey_Tab) || ImGui::IsKeyDown(ImGuiKey_M));
    if (gPlayState->pauseCtx.state != 0) {
        if (pause) { // the key that opened the menu closes it too
            gPlayState->state.input[0].press.button |= BTN_START;
        }
        return;
    }
    if (!sControl) {
        return;
    }
    const bool use = Down(ImGuiKey_R) || Down(ImGuiKey_Enter);
    const bool usePressed = KeyPressed(9, use);
    Input* in = &gPlayState->state.input[0];
    in->cur.button = in->press.button = in->rel.button = 0;
    in->cur.stick_x = in->cur.stick_y = in->rel.stick_x = in->rel.stick_y = 0;
    if (pause) {
        in->press.button |= BTN_START;
    }
    if (use) {
        in->cur.button |= BTN_A;
    }
    if (usePressed) {
        in->press.button |= BTN_A;
    }
}

// Stands in for the game's own movement code while the blade is out.
void Move(Player* p) {
    const float k = BodyScale();
    s32 mx = 0, my = 0;
    if (!MenuOpen() && !sFixed) {
        Mouse_GetDelta(&mx, &my);
    }
    sYaw -= (float)mx * 5.0f * 0.022f;
    sPitch = std::clamp(sPitch + (float)my * 5.0f * 0.022f, -55.0f, 75.0f); // steeper angles put the camera under his feet

    sMoveF = (float)(Down(ImGuiKey_W) || Down(ImGuiKey_UpArrow)) - (float)(Down(ImGuiKey_S) || Down(ImGuiKey_DownArrow));
    sMoveR = (float)(Down(ImGuiKey_D) || Down(ImGuiKey_Period)) - (float)(Down(ImGuiKey_A) || Down(ImGuiKey_Comma));
    sWalk = Down(ImGuiKey_LeftShift) || Down(ImGuiKey_RightShift);
    sCrouch = Down(ImGuiKey_C) && !sAir;

    const bool ground = (p->actor.bgCheckFlags & 1) != 0;
    float yaw = sYaw * (3.14159265f / 180.0f);
    if (sFixed) { // directions follow the picture on screen instead
        const View& v = gPlayState->view;
        yaw = atan2f(v.lookAt.x - v.eye.x, v.lookAt.z - v.eye.z);
    }
    float wx = sinf(yaw) * sMoveF - cosf(yaw) * sMoveR, wz = cosf(yaw) * sMoveF + sinf(yaw) * sMoveR;
    const float len = sqrtf(wx * wx + wz * wz);
    float wish = 0.0f;
    if (len > 0.0f) {
        wx /= len;
        wz /= len;
        wish = 250.0f * (sWalk ? 0.504f : 1.0f) * (sCrouch ? 0.5f : 1.0f);
    }
    // Bumping into something should not leave speed stored up.
    if (ground && (p->actor.bgCheckFlags & 8) && len == 0.0f) {
        sVelX = sVelZ = 0.0f;
    }
    Accelerate(wx, wz, wish, ground && !sAir);

    const bool jump = Down(ImGuiKey_Space);
    if (ground && p->actionFunc != Player_Action_8084411C) {
        if (sAir) {
            sAir = false;
            sLand = 5;
        }
        if (jump && !sJumpHeld) {
            func_80838940(p, nullptr, 225.0f * k / 30.0f, gPlayState, NA_SE_VO_LI_SWORD_N);
            sAir = true;
            sJumpStartY = p->actor.world.pos.y;
            sAirClip = sMoveF < 0   ? "BOTH_JUMPBACK1"
                       : sMoveF > 0 ? "BOTH_JUMP1"
                       : sMoveR < 0 ? "BOTH_JUMPLEFT1"
                       : sMoveR > 0 ? "BOTH_JUMPRIGHT1"
                                    : "BOTH_JUMP1";
        }
    } else if (!ground) {
        if (!sAir) { // walked off a ledge
            sAir = true;
            sJumpStartY = p->actor.world.pos.y;
            sAirClip = "BOTH_INAIR1";
            sJumpHeld = false;
        } else if (jump && sJumpHeld && p->actor.velocity.y > 0.0f) {
            // Holding jump rides the Force upward at a steady climb. Letting go leaves only an ordinary jump's push.
            static const float kHeights[] = { 32.0f, 96.0f, 192.0f, 384.0f }, kStrengths[] = { 225.0f, 420.0f, 590.0f, 840.0f };
            const int level = std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.JumpLevel"), 3), 0, 3);
            const float height = (p->actor.world.pos.y - sJumpStartY) / k;
            if (level > 0 && height < kHeights[level]) {
                const float left = (kHeights[level] - height) / kHeights[level];
                p->actor.velocity.y = (left * kStrengths[level] / 10.0f + 225.0f) * k / 30.0f;
            } else if (level > 0) {
                p->actor.velocity.y = 0.0f; // as high as this level goes
            }
        }
        p->actor.gravity = -800.0f * k * kTick / 30.0f;
        p->actor.minVelocityY = -30.0f;
        // A Force jump never hurts to land from; only the drop below where it began counts.
        p->fallStartHeight = (s16)std::min((float)p->fallStartHeight, sJumpStartY);
    }
    sJumpHeld = jump && (sAir || sJumpHeld);

    p->linearVelocity = sqrtf(sVelX * sVelX + sVelZ * sVelZ) * k / 30.0f;
    if (p->linearVelocity > 0.01f) {
        p->yaw = Math_Atan2S(sVelZ, sVelX);
    }
    if (sFixed && len > 0.0f && !Swinging()) { // no mouse here, so he turns to where he is walking
        float turn = atan2f(wx, wz) * (180.0f / 3.14159265f) - sYaw;
        turn -= 360.0f * floorf((turn + 180.0f) / 360.0f);
        sYaw += turn * 0.5f;
    }
    p->actor.shape.rot.y = ToBinang(sYaw);
    p->stateFlags2 |= PLAYER_STATE2_DISABLE_ROTATION_ALWAYS;

    const bool mouse = !MenuOpen() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool held = mouse || Down(ImGuiKey_LeftCtrl) || Down(ImGuiKey_RightCtrl);
    const bool alt = (!MenuOpen() && ImGui::IsMouseDown(ImGuiMouseButton_Right)) || Down(ImGuiKey_LeftAlt) ||
                     Down(ImGuiKey_RightAlt);
    const bool altPressed = KeyPressed(12, alt);
    if (sType == STAFF && altPressed && !Swinging() && !sAir) {
        SetPhase(KICK, Find(sMoveR > 0   ? "BOTH_A7_KICK_R"
                            : sMoveR < 0 ? "BOTH_A7_KICK_L"
                            : sMoveF < 0 ? "BOTH_A7_KICK_B"
                                         : "BOTH_A7_KICK_F"));
        p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0;
    } else if (sType != STAFF && altPressed && !Swinging() && sThrow == HELD && sExtend >= 1.0f) {
        sThrow = AWAY;
        sThrowPos = sHandPos;
        sThrowTicks = 0;
        p->meleeWeaponInfo[1].active = 0;
    }
    UpdateThrow(p, alt);
    UpdateSwing(p, held, KeyPressed(10, held));
    if (KeyPressed(11, Down(ImGuiKey_L) || ImGui::IsMouseDown(ImGuiMouseButton_Middle))) {
        static const char* const kNames[] = { "", "Fast (light)", "Medium", "Strong (heavy)" };
        if (sType == SINGLE) {
            sStyle = sStyle % 3 + 1;
        }
        Notification::Emit({ .prefix = "Saber style:",
                             .message = sType == SINGLE ? kNames[sStyle] : sType == DUAL ? "Dual" : "Staff",
                             .remainingTime = 5.5f,
                             .mute = true });
    }
}

// Scenes drawn on a painted backdrop, and a few spots built around one camera angle, keep the game's own view.
bool FixedCamera() {
    const Room& room = gPlayState->roomCtx.curRoom;
    if (room.meshHeader != nullptr && room.meshHeader->base.type == 1) {
        return true;
    }
    if (gPlayState->skyboxCtx.unk_140 != 0) { // the picture is wrapped around one exact spot
        return true;
    }
    if (gPlayState->activeCamera != CAM_ID_MAIN) {
        return true;
    }
    switch (gPlayState->cameraPtrs[CAM_ID_MAIN]->setting) {
        case CAM_SET_PREREND_FIXED:
        case CAM_SET_PREREND_PIVOT:
        case CAM_SET_PREREND_SIDE_SCROLL:
        case CAM_SET_MARKET_BALCONY:
        case CAM_SET_CHU_BOWLING:
        case CAM_SET_PIVOT_SHOP_BROWSING:
        case CAM_SET_PIVOT_CRAWLSPACE:
        case CAM_SET_CRAWLSPACE:
        case CAM_SET_PIVOT_FROM_SIDE:
        case CAM_SET_PIVOT_IN_FRONT:
        case CAM_SET_PIVOT_CORNER:
        case CAM_SET_FIRE_BIRDS_EYE:
        case CAM_SET_MEADOW_BIRDS_EYE:
            return true;
        default:
            return false;
    }
}

void Leave(Player* p) {
    StopSwing(p);
    sThrow = HELD;
    sControl = sCamValid = false;
}

void ActionHook(Player* p, Input* input, bool* should) {
    if (gPlayState == nullptr || p != GET_PLAYER(gPlayState)) {
        return;
    }
    const bool want = WantControl(p);
    if (!want) {
        if (sControl) {
            Leave(p);
        }
        return;
    }
    const bool fixedCam = FixedCamera();
    if (sFixed != fixedCam) {
        sFixed = fixedCam;
        sCamValid = false;
        sPitch = 0.0f;
        sYaw = (float)p->actor.shape.rot.y * (360.0f / 65536.0f);
    }
    const bool ground = (p->actor.bgCheckFlags & 1) != 0;
    if (!sControl) {
        sControl = true;
        sYaw = (float)p->actor.shape.rot.y * (360.0f / 65536.0f);
        sPitch = 0.0f;
        const float yaw = (float)p->yaw * (3.14159265f / 32768.0f), v = p->linearVelocity * 30.0f / BodyScale();
        sVelX = sinf(yaw) * v;
        sVelZ = cosf(yaw) * v;
        sAir = false;
        sJumpHeld = true; // the key has to be let go once before the first jump
        sCamValid = false;
        s32 x, y;
        Mouse_GetDelta(&x, &y);
    }
    if (ground && p->actionFunc == Player_Action_8084411C) {
        // Let the game land him, including hurting him after a real fall, then take over again.
        if (p->fallDistance < 400) {
            func_80839F90(p, gPlayState);
        } else {
            sAir = false;
            return;
        }
    } else if (ground && p->actionFunc != Player_Action_Idle) {
        func_80839F90(p, gPlayState);
    }
    // Talking, doors, chests and ladders all still belong to the game: hand it the frame when Use is pressed.
    if (ground && sPhase == READY && (input->press.button & BTN_A)) {
        Move(p);
        return;
    }
    Move(p);
    *should = false;
}

void PickLegs(Player* p) {
    if (sControl && sAir) {
        const Clip* up = Find(sAirClip);
        if (up != nullptr && sLegs.clip == up && sLegs.frame + up->fps / 20.0f < (float)(up->frames - 1)) {
            sLegs.frame += up->fps / 20.0f;
        } else if (up != nullptr && sLegs.clip != up && p->actor.velocity.y > 0.0f && sLegs.clip != Find("BOTH_INAIR1")) {
            Play(sLegs, up, 0.0f);
        } else {
            Play(sLegs, Find("BOTH_INAIR1"), 0.0f);
        }
        Finish(sLegs, false);
        return;
    }
    const float speed = sControl ? p->linearVelocity * 30.0f / BodyScale() : fabsf(p->linearVelocity) * 30.0f / kUnit;
    const bool back = sControl ? sMoveF < 0 && !sFixed : ABS((s16)(p->yaw - p->actor.shape.rot.y)) > 0x5000;
    const Clip* clip;
    float natural = 0.0f; // speed at which the clip plays at its own rate
    if (sLand > 0 && speed < 20.0f) {
        const Clip* land = Find("BOTH_LAND1");
        Play(sLegs, land, sLegs.clip == land ? sLegs.frame + land->fps / 20.0f : 0.0f);
        sLand--;
        Finish(sLegs, false);
        return;
    }
    sLand = 0;
    if (sControl && sCrouch) {
        clip = Find(speed < 10.0f ? "BOTH_CROUCH1IDLE" : back ? "BOTH_CROUCH1WALKBACK" : "BOTH_CROUCH1WALK");
        natural = speed < 10.0f ? 0.0f : 100.0f;
    } else if (speed < 10.0f) {
        clip = Find(Stance());
    } else if (speed < 160.0f) {
        clip = Find(back ? kWalkBack[sType] : kWalk[sType]);
        natural = 110.0f;
    } else {
        clip = Find(back ? kRunBack[sType] : kRun[sType]);
        natural = 250.0f;
    }
    if (clip == nullptr) {
        return;
    }
    const float rate = natural > 0.0f ? std::clamp(speed / natural, 0.4f, 1.5f) : 1.0f;
    const float frame = sLegs.clip == clip ? fmodf(sLegs.frame + clip->fps / 20.0f * rate, (float)clip->frames) : 0.0f;
    Play(sLegs, clip, frame);
    Finish(sLegs, true);
}

void PickTorso(Player* p) {
    const float speed = p->linearVelocity * 30.0f / BodyScale();
    if (sControl && sPhase != READY && sSwing != nullptr) {
        Play(sTorso, sSwing, sSwingFrame);
        Finish(sTorso, false);
        if ((speed < 10.0f || sPhase == KICK) && !sAir && !sCrouch) { // standing still, the whole body swings
            Play(sLegs, sSwing, sSwingFrame);
            Finish(sLegs, false);
        }
        return;
    }
    if (sControl && sThrow != HELD) { // arm out, guiding it
        const Clip* pull = Find("BOTH_SABERPULL");
        Play(sTorso, pull, sTorso.clip == pull ? std::min(sTorso.frame + 1.0f, 6.0f) : 0.0f);
        Finish(sTorso, false);
        return;
    }
    // Walking with one blade and crouching keep the upper body in its stance; everything else moves as a whole.
    const bool stance = (sControl && sCrouch) || (sType == SINGLE && (sLegs.clip == Find("BOTH_WALK2") ||
                                                                      sLegs.clip == Find("BOTH_WALKBACK2")));
    if (stance) {
        Play(sTorso, Find(Stance()), 0.0f);
    } else {
        Play(sTorso, sLegs.clip, sLegs.frame);
    }
    Finish(sTorso, sLand == 0 && !sAir);
}

void Update() {
    if (gPlayState == nullptr) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    const bool toggle = KeyPressed(0, ImGui::IsKeyDown(ImGuiKey_1)), nextType = KeyPressed(1, ImGui::IsKeyDown(ImGuiKey_2)),
               nextColor = KeyPressed(2, ImGui::IsKeyDown(ImGuiKey_3));

    if (toggle && (sActive || !Busy(p))) {
        sActive = !sActive;
        if (sActive) {
            Player_UseItem(gPlayState, p, ITEM_NONE);
            sItemGrace = 20;
            sLegs.valid = sTorso.valid = false;
        } else {
            Leave(p);
        }
    }
    if (sActive && nextType) {
        sType = (sType + 1) % BLADE_TYPE_MAX;
        sExtend = 0.0f;
        StopSwing(p);
        sThrow = HELD;
    }
    if (sActive && nextColor) {
        sColor = (sColor + 1) % 6;
    }
    // Reaching for a normal item puts the blade away.
    if (sItemGrace > 0) {
        sItemGrace--;
    } else if (sActive && p->heldItemAction != PLAYER_IA_NONE) {
        sActive = false;
        Leave(p);
    }
    Math_StepToF(&sExtend, (sActive && !Busy(p)) ? 1.0f : 0.0f, 0.2f);
    if (!sActive || (!sControl && !CanPose(p))) {
        sPoseValid = sLegs.valid = sTorso.valid = false;
        return;
    }
    PickLegs(p);
    PickTorso(p);
    if (!sLegs.valid || !sTorso.valid) {
        return;
    }
    sPose = sLegs.out;
    std::copy(sTorso.out.rot + kUpper, sTorso.out.rot + kLimbs, sPose.rot + kUpper);
    std::copy(sTorso.out.blade, sTorso.out.blade + 2, sPose.blade);
    if (sControl && !sFixed && !sAir && sMoveR != 0) {
        // Strafing turns the hips toward the way he is going while his chest stays facing forward.
        const float turn = (sMoveF == 0 ? 45.0f : 22.0f) * (sMoveR < 0 ? 1.0f : -1.0f) * (sMoveF < 0 ? -1.0f : 1.0f);
        const float half = turn * (3.14159265f / 360.0f);
        sPose.rot[2] = Mul({ cosf(half), 0.0f, sinf(half), 0.0f }, sPose.rot[2]);
    }
    sPoseValid = true;
}

bool CameraLine(Vec3f from, Vec3f to, Vec3f* out) {
    CollisionPoly* poly = nullptr;
    s32 bgId = 0;
    Vec3f hit;
    if (!BgCheck_CameraLineTest1(&gPlayState->colCtx, &from, &to, &hit, &poly, 1, 1, 1, -1, &bgId)) {
        *out = to;
        return false;
    }
    // Stop a little short of the wall so it does not cut into the picture.
    const Vec3f d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    const float back = len > 0.0f ? std::min(1.0f, 4.0f / len) : 0.0f;
    *out = { hit.x - d.x * back, hit.y - d.y * back, hit.z - d.z * back };
    return true;
}

// Follows behind the head with a soft lag, looking where the mouse points.
void MoveCamera(Player* p) {
    const float k = LINK_IS_ADULT ? kUnit : kUnit * 0.68f;
    const float yaw = sYaw * (3.14159265f / 180.0f), pitch = sPitch * (3.14159265f / 180.0f);
    const Vec3f fwd = { sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch) };
    const Vec3f head = { p->actor.world.pos.x, p->actor.world.pos.y + (sCrouch ? 36.0f : 60.0f) * k, p->actor.world.pos.z };
    const Vec3f target = { head.x, head.y + 16.0f * k, head.z };
    if (!sCamValid) {
        sCamTarget = target;
    } else {
        sCamTarget = Lerp(sCamTarget, target, 0.5f);
    }
    CameraLine(head, sCamTarget, &sCamTarget);
    const float range = 80.0f * k * CVarGetFloat(CVAR_ENHANCEMENT("JediMode.CameraDistance"), 1.25f);
    const Vec3f eye = { target.x - fwd.x * range, target.y - fwd.y * range, target.z - fwd.z * range };
    const float tilt = fabsf(sPitch) / 115.0f;
    sCamEye = sCamValid ? Lerp(sCamEye, eye, 0.3f + 0.7f * tilt * tilt) : eye;
    CameraLine(sCamTarget, sCamEye, &sCamEye);
    sCamValid = true;
}

void SetCamera() {
    if (gPlayState == nullptr || !sControl || sFixed || !sCamValid ||
        gPlayState->activeCamera != CAM_ID_MAIN) {
        return;
    }
    Vec3f up = { 0.0f, 1.0f, 0.0f };
    // Always look exactly where the mouse points. Aiming at the head instead would whip the view around whenever the
    // lagging camera drifts past it, which happens when looking almost straight up or down.
    const float yaw = sYaw * (3.14159265f / 180.0f), pitch = sPitch * (3.14159265f / 180.0f);
    Vec3f eye = sCamEye;
    Vec3f at = { eye.x + sinf(yaw) * cosf(pitch) * 80.0f, eye.y - sinf(pitch) * 80.0f, eye.z + cosf(yaw) * cosf(pitch) * 80.0f };
    func_800AA358(&gPlayState->view, &eye, &at, &up);
    gPlayState->view.fovy = 64.4f;
    // The rest of the game (sound, distance checks) asks the camera where it is.
    Camera* cam = gPlayState->cameraPtrs[CAM_ID_MAIN];
    cam->eye = cam->eyeNext = eye;
    cam->at = at;
}

// The pose is only swapped in while drawing, so the game's own animation logic never sees it.
void DrawBegin() {
    SetCamera();
    if (gPlayState == nullptr || sExtend <= 0.0f) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    if (p == nullptr || p->skelAnime.jointTable == nullptr) {
        return;
    }
    memcpy(sSavedJoints, p->skelAnime.jointTable, sizeof(sSavedJoints));
    sSavedTypes[0] = p->leftHandType, sSavedTypes[1] = p->rightHandType, sSavedTypes[2] = p->sheathType;
    sSavedDLists[0] = p->leftHandDLists, sSavedDLists[1] = p->rightHandDLists;
    sSavedDLists[2] = p->sheathDLists, sSavedDLists[3] = p->waistDLists;
    sSwapped = true;

    Player_SetModels(p, PLAYER_MODELGROUP_DEFAULT); // sword and shield go on his back
    p->leftHandType = PLAYER_MODELTYPE_LH_CLOSED;
    p->rightHandType = PLAYER_MODELTYPE_RH_CLOSED;
    p->leftHandDLists = &gPlayerLeftHandClosedDLs[gSaveContext.linkAge];
    p->rightHandDLists = &sPlayerRightHandClosedDLs[gSaveContext.linkAge];

    if (sPoseValid) {
        Vec3s* j = p->skelAnime.jointTable;
        // The game shrinks the child's root by 0.64 except during some scripted motion.
        const bool shrunk = !(p->skelAnime.movementFlags & 4) || (p->skelAnime.movementFlags & 1);
        const float k = (LINK_IS_ADULT || shrunk) ? 1.0f : 0.64f;
        j[0] = { (s16)(sPose.root.x * k), (s16)(sPose.root.y * k), (s16)(sPose.root.z * k) };
        for (int l = 1; l < kLimbs; l++) {
            j[l] = ToEuler(sPose.rot[l]);
        }
    }
}

void DrawEnd() {
    if (!sSwapped || gPlayState == nullptr) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    memcpy(p->skelAnime.jointTable, sSavedJoints, sizeof(sSavedJoints));
    p->leftHandType = sSavedTypes[0], p->rightHandType = sSavedTypes[1], p->sheathType = sSavedTypes[2];
    p->leftHandDLists = sSavedDLists[0], p->rightHandDLists = sSavedDLists[1];
    p->sheathDLists = sSavedDLists[2], p->waistDLists = sSavedDLists[3];
    sSwapped = false;
}

void LoadTex(Gfx*& g, const Tex& t) {
    const int ms = t.w == 64 ? 6 : 5, mt = t.h == 64 ? 6 : 5;
    gDPPipeSync(g++);
    gSPTexture(g++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(g++, (uintptr_t)t.data, G_IM_FMT_RGBA, G_IM_SIZ_32b, t.w, t.h, 0, G_TX_CLAMP, G_TX_CLAMP, ms,
                        mt, G_TX_NOLOD, G_TX_NOLOD);
}

// A strip along the blade that always turns its flat side to the camera.
void DrawStrip(GraphicsContext* gfxCtx, Gfx*& g, const Tex& t, const float* x, const float* v, int rows, float half,
               const Vec3f& eye) {
    float sy = -eye.z, sz = eye.y;
    const float n = sqrtf(sy * sy + sz * sz);
    if (n < 1.0f) {
        return;
    }
    sy *= half / n, sz *= half / n;
    Vtx* vtx = (Vtx*)Graph_Alloc(gfxCtx, rows * 2 * sizeof(Vtx));
    for (int i = 0; i < rows * 2; i++) {
        const float side = (i & 1) ? 1.0f : -1.0f;
        vtx[i] = {};
        vtx[i].v.ob[0] = (s16)x[i / 2];
        vtx[i].v.ob[1] = (s16)(sy * side);
        vtx[i].v.ob[2] = (s16)(sz * side);
        vtx[i].v.tc[0] = (s16)((i & 1) ? (t.w - 1) * 32 : 0);
        vtx[i].v.tc[1] = (s16)(v[i / 2] * (float)((t.h - 1) * 32));
        vtx[i].v.cn[0] = vtx[i].v.cn[1] = vtx[i].v.cn[2] = vtx[i].v.cn[3] = 255;
    }
    LoadTex(g, t);
    gSPVertex(g++, (uintptr_t)vtx, rows * 2, 0);
    for (int i = 0; i < rows - 1; i++) {
        gSP2Triangles(g++, i * 2, i * 2 + 1, i * 2 + 2, 0, i * 2 + 1, i * 2 + 3, i * 2 + 2, 0);
    }
}

// While a swing is under way the drawn blade is also what does the hitting.
void HitWithBlade(PlayState* play, Player* p, int slot, Vec3f base, Vec3f tip) {
    static const u32 kDamage[] = { 0x200, 0x100, 0x200, 0x400 }; // same strengths as the game's own three swords
    ColliderQuad* quad = &p->meleeWeaponQuads[slot];
    quad->info.toucher.dmgFlags = kDamage[sType == SINGLE ? sStyle : 0];
    quad->info.toucherFlags = TOUCH_ON | TOUCH_NEAREST;
    func_80090480(play, quad, &p->meleeWeaponInfo[1 + slot], &tip, &base);
}

void DrawBlade(PlayState* play, Player* p, Gfx*& g, float start, float dir, float length, int slot) {
    Vec3f a = { start, 0, 0 }, b = { start + dir * length, 0, 0 }, wa, wb;
    Matrix_MultVec3f(&a, &wa);
    Matrix_MultVec3f(&b, &wb);
    // Never let the blade pass through the ground Link is standing on.
    if ((p->actor.bgCheckFlags & 1) && wb.y < p->actor.floorHeight && wa.y > wb.y) {
        length *= std::clamp((wa.y - p->actor.floorHeight) / (wa.y - wb.y), 0.0f, 1.0f);
    }
    if (length < 1.0f) {
        return;
    }
    if (sControl && (slot == 0 && sThrow != HELD ? true : sPhase == SWING)) {
        b = { start + dir * length, 0, 0 };
        Matrix_MultVec3f(&b, &wb);
        HitWithBlade(play, p, slot, wa, wb);
    }
    MtxF m;
    Matrix_Get(&m);
    // Camera position in the blade's own space (rotation and uniform scale, so the transpose is enough).
    const Vec3f d = { play->view.eye.x - (wa.x + wb.x) / 2, play->view.eye.y - (wa.y + wb.y) / 2,
                      play->view.eye.z - (wa.z + wb.z) / 2 };
    const Vec3f eye = { 0, m.xy * d.x + m.yy * d.y + m.zy * d.z, m.xz * d.x + m.yz * d.y + m.zz * d.z };
    const float k = 1000.0f; // keep the vector well away from zero
    const Vec3f e = { 0, eye.y * k, eye.z * k };
    const float end = start + dir * length, pad = dir * 250.0f;
    const float gx[] = { start - pad, start + pad, end - pad, end + pad }, gv[] = { 0, 0.5f, 0.5f, 1 };
    const float lx[] = { start, end }, lv[] = { 0, 1 };
    const std::string color = kColors[sColor];
    DrawStrip(play->state.gfxCtx, g, sTex["glow_" + color], gx, gv, 4, 420.0f, e);
    DrawStrip(play->state.gfxCtx, g, sTex["line_" + color], lx, lv, 2, 190.0f, e);
}

} // namespace

// Outside the namespace because OPEN_DISPS declares game functions where it is used.
static void DrawHiltAndBlades(PlayState* play, Player* p, const char* hiltName, int hand) {
    const Hilt& h = sHilts[hiltName];
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    LoadTex(g, sTex[hiltName]);
    gSPClearGeometryMode(g++, G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(g++, G_LIGHTING | G_SHADE | G_ZBUFFER);
    gDPSetCombineMode(g++, G_CC_MODULATEIDECALA, G_CC_PASS2);
    gDPSetRenderMode(g++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
    gSPDisplayList(g++, (Gfx*)h.dl.data());

    gDPPipeSync(g++);
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH);
    gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_PASS2);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    DrawBlade(play, p, g, h.blade1, 1.0f, h.length * sExtend, hand);
    if (h.blade2 != 0.0f) {
        DrawBlade(play, p, g, h.blade2, -1.0f, h.length * sExtend, 1);
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
}

// Link's head is far bigger than the one these moves were made for. When a blade would cut through it, the blade is
// tipped just far enough to slide past.
static void ClearHead(const char* hiltName) {
    if (!sHeadKnown) {
        return;
    }
    const Hilt& h = sHilts[hiltName];
    const float radius = LINK_IS_ADULT ? 6.5f : 7.5f;
    Vec3f zero = { 0, 0, 0 }, ahead = { 1000.0f, 0, 0 }, o, a;
    Matrix_MultVec3f(&zero, &o);
    Matrix_MultVec3f(&ahead, &a);
    Vec3f d = { a.x - o.x, a.y - o.y, a.z - o.z };
    const float scale = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (scale < 0.001f) {
        return;
    }
    d = { d.x / scale, d.y / scale, d.z / scale };
    const Vec3f c = { sHeadCenter.x - o.x, sHeadCenter.y - o.y, sHeadCenter.z - o.z };
    const float along = c.x * d.x + c.y * d.y + c.z * d.z, dist = sqrtf(c.x * c.x + c.y * c.y + c.z * c.z);
    const float reach = (h.length + fabsf(h.blade1)) * scale / 1000.0f + radius;
    if (dist < 0.1f || fabsf(along) > reach || (along < 0.0f && h.blade2 == 0.0f)) {
        return;
    }
    const float sign = along < 0.0f ? -1.0f : 1.0f; // the staff can catch it with its other end
    const float now = acosf(std::clamp(sign * along / dist, -1.0f, 1.0f)), need = asinf(std::min(1.0f, radius / dist));
    Vec3f axis = { sign * (c.y * d.z - c.z * d.y), sign * (c.z * d.x - c.x * d.z), sign * (c.x * d.y - c.y * d.x) };
    const float n = sqrtf(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    if (now >= need || n < 0.001f) {
        return;
    }
    // Same axis, seen from the hand's own space.
    MtxF m;
    Matrix_Get(&m);
    Vec3f local = { m.xx * axis.x + m.yx * axis.y + m.zx * axis.z, m.xy * axis.x + m.yy * axis.y + m.zy * axis.z,
                    m.xz * axis.x + m.yz * axis.y + m.zz * axis.z };
    const float ln = sqrtf(local.x * local.x + local.y * local.y + local.z * local.z);
    if (ln < 1e-9f) {
        return;
    }
    local = { local.x / ln, local.y / ln, local.z / ln };
    Matrix_RotateAxis(need - now, &local, MTXMODE_APPLY);
}

// Outside the namespace because OPEN_DISPS declares game functions where it is used.
static void DrawSaber(PlayState* play, Player* p, const char* hiltName, int hand) {
    const float k = LINK_IS_ADULT ? 1.0f : kChildScale;
    Matrix_Push();
    if (hand == 0 && sThrow != HELD) {
        Matrix_Translate(sThrowPos.x, sThrowPos.y, sThrowPos.z, MTXMODE_NEW);
        Matrix_RotateY(sThrowSpin * (3.14159265f / 180.0f), MTXMODE_APPLY);
        Matrix_Scale(0.01f * k, 0.01f * k, 0.01f * k, MTXMODE_APPLY);
    } else {
        Matrix_Translate(0.0f, LINK_IS_ADULT ? 300.0f : 200.0f, 0.0f, MTXMODE_APPLY);
        if (sPoseValid) {
            const Vec3s a = ToEuler(sPose.blade[hand]);
            Matrix_RotateZYX(a.x, a.y, a.z, MTXMODE_APPLY);
        }
        ClearHead(hiltName);
        Matrix_Scale(k, k, k, MTXMODE_APPLY);
    }
    DrawHiltAndBlades(play, p, hiltName, hand);
    Matrix_Pop();
}

// Facing an attack without swinging is enough to turn it aside, as long as the blade is in hand.
static bool CanBlock(Player* p) {
    return sControl && !Swinging() && sThrow == HELD && sExtend >= 1.0f && p->invincibilityTimer == 0;
}

static void PlaceGuard(PlayState* play, Player* p) {
    if (!CanBlock(p)) {
        return;
    }
    const float k = LINK_IS_ADULT ? 1.0f : 0.7f, yaw = sYaw * (3.14159265f / 180.0f);
    const float s = sinf(yaw), c = cosf(yaw), wide = 26.0f * k, out = 34.0f * k; // clear of his body, or shots shatter on him
    const Vec3f o = { p->actor.world.pos.x + s * out, p->actor.world.pos.y, p->actor.world.pos.z + c * out };
    Vec3f q[4] = { { o.x + c * wide, o.y + 62.0f * k, o.z - s * wide },
                   { o.x - c * wide, o.y + 62.0f * k, o.z + s * wide },
                   { o.x + c * wide, o.y - 2.0f, o.z - s * wide },
                   { o.x - c * wide, o.y - 2.0f, o.z + s * wide } };
    p->shieldQuad.base.colType = COLTYPE_METAL;
    Collider_SetQuadVertices(&p->shieldQuad, &q[0], &q[1], &q[2], &q[3]);
    CollisionCheck_SetAC(play, &play->colChkCtx, &p->shieldQuad.base);
    CollisionCheck_SetAT(play, &play->colChkCtx, &p->shieldQuad.base);
}

// Runs before Link's own update, which would otherwise answer a blocked hit with his big shield stagger.
static void TakeGuardHits(Player* p) {
    if (!sControl) {
        return;
    }
    bool blocked = p->shieldQuad.base.acFlags & AC_BOUNCED;
    // Claws and blades often reach around the guard, so any hit coming from the front is turned aside as well.
    Actor* from = p->cylinder.base.ac;
    if (!blocked && (p->cylinder.base.acFlags & AC_HIT) && from != nullptr && from->category != ACTORCAT_EXPLOSIVE &&
        CanBlock(p)) {
        const s16 off = Math_Vec3f_Yaw(&p->actor.world.pos, &from->world.pos) - ToBinang(sYaw);
        if (std::abs((int)off) < 0x3800) {
            blocked = true;
            if (p->cylinder.info.acHit != nullptr) {
                p->cylinder.info.acHit->atFlags |= AT_BOUNCED;
            }
        }
    }
    if (!blocked) {
        return;
    }
    p->shieldQuad.base.acFlags &= ~AC_BOUNCED;
    p->cylinder.base.acFlags &= ~AC_HIT;
    p->actor.colChkInfo.damage = 0;
    static const char* const kSides[] = { "T_", "TR", "TL", "BR", "BL" };
    const std::string g = std::to_string(StyleGroup() >= 6 ? StyleGroup() : 1);
    SetPhase(PARRY, Find("BOTH_P" + g + "_S" + g + "_" + kSides[(int)(Rand_ZeroOne() * 4.99f)]));
}

// Rocks and nuts only bounce back off a wooden shield, so for the moment they check, a guarding blade counts as one.
static s8 sRealShield = -1;
static void BeforeActor(void* ref, bool* should) {
    Actor* actor = (Actor*)ref;
    if (gPlayState == nullptr || !sControl) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    if (actor == &p->actor) {
        TakeGuardHits(p);
    } else if (actor->id == ACTOR_EN_NUTSBALL || actor->id == ACTOR_EN_OKUTA) {
        sRealShield = p->currentShield;
        p->currentShield = PLAYER_SHIELD_DEKU;
        // Its new heading is read from here. The shield drawn on his back writes to it too, so set it at the last moment.
        Matrix_Push();
        Matrix_RotateY((sYaw + 180.0f) * (3.14159265f / 180.0f), MTXMODE_NEW);
        Matrix_Get(&p->shieldMf);
        Matrix_Pop();
    }
}

static void AfterActor(void* ref) {
    if (sRealShield >= 0 && gPlayState != nullptr) {
        GET_PLAYER(gPlayState)->currentShield = sRealShield;
        sRealShield = -1;
    }
}

extern "C" s32 JediMode_OwnsTabKey(void) {
    return sActive && gPlayState != nullptr;
}

extern "C" s32 JediMode_IsPosing(Player* player) {
    return sPoseValid && gPlayState != nullptr && player == GET_PLAYER(gPlayState);
}

extern "C" void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex) {
    // sSwapped is only set for the real player, so pause-screen and Dark Link drawing are unaffected.
    if (!sSwapped || player != GET_PLAYER(play) || player->actor.scale.y < 0.0f) {
        return;
    }
    if (limbIndex == PLAYER_LIMB_ROOT) {
        sHeadKnown = false;
    } else if (limbIndex == PLAYER_LIMB_HEAD) {
        Vec3f middle = LINK_IS_ADULT ? Vec3f{ 150.0f, -330.0f, 0.0f } : Vec3f{ 150.0f, -420.0f, 0.0f };
        Matrix_MultVec3f(&middle, &sHeadCenter);
        sHeadKnown = true;
    } else if ((limbIndex == PLAYER_LIMB_R_FOOT || limbIndex == PLAYER_LIMB_L_FOOT) && sControl && sPhase == KICK &&
               sSwingFrame > 3.0f && sSwingFrame < 10.0f) {
        Vec3f zero = { 0, 0, 0 }, toe = { 700.0f, 0, 0 }, tip;
        Matrix_MultVec3f(&toe, &tip);
        const Vec3f hip = { player->actor.world.pos.x, player->actor.world.pos.y + 30.0f, player->actor.world.pos.z };
        HitWithBlade(play, player, limbIndex == PLAYER_LIMB_R_FOOT ? 0 : 1, hip, tip);
    }
    if (limbIndex == PLAYER_LIMB_R_HAND) {
        Vec3f grip = { 0.0f, 300.0f, 0.0f };
        Matrix_MultVec3f(&grip, &sHandPos);
        PlaceGuard(play, player);
        DrawSaber(play, player, sType == STAFF ? "saber_dual_1" : "saber_1", 0);
    } else if (limbIndex == PLAYER_LIMB_L_HAND && sType == DUAL) {
        DrawSaber(play, player, "saber_1", 1);
    }
}

static void Register() {
    sLoaded = Load();
    COND_HOOK(OnGameStateMainStart, sLoaded, FilterInput);
    COND_HOOK(ShouldActorUpdate, sLoaded, BeforeActor);
    COND_HOOK(OnActorUpdate, sLoaded, AfterActor);
    COND_HOOK(OnSceneInit, sLoaded, [](int16_t) {
        sControl = sCamValid = sFixed = false;
        sThrow = HELD;
        sPhase = READY;
        sSwing = nullptr;
    });
    COND_VB_SHOULD(VB_EXECUTE_PLAYER_ACTION_FUNC, sLoaded, {
        Player* p = va_arg(args, Player*);
        Input* input = va_arg(args, Input*);
        if (*should) {
            ActionHook(p, input, should);
        }
    });
    COND_HOOK(OnPlayerUpdate, sLoaded, [] {
        Update();
        if (sControl && !sFixed) {
            MoveCamera(GET_PLAYER(gPlayState));
        }
    });
    COND_HOOK(OnPlayDrawBegin, sLoaded, DrawBegin);
    COND_HOOK(OnPlayDrawEnd, sLoaded, DrawEnd);
}

static RegisterShipInitFunc sInit(Register);
