// Jedi Mode: keyboard-only energy blade stances for Link.
// All art and motion is read from jedilink.pak, which each player builds from their own files. Nothing is bundled here.
//   1 = draw / put away    2 = next blade type (single, dual, staff)    3 = next blade color
#include "JediMode.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/frame_interpolation.h"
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
const Clip* sClip = nullptr;
float sFrame = 0.0f;
int sFade = 0;
Pose sPose, sFadeFrom;
bool sPoseValid = false;
bool sKeyWas[3];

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

void SetClip(const char* name) {
    auto it = sClips.find(name);
    if (it == sClips.end() || sClip == &it->second) {
        return;
    }
    if (sPoseValid) {
        sFadeFrom = sPose;
        sFade = kFadeTicks;
    }
    sClip = &it->second;
    sFrame = 0.0f;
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

bool KeyPressed(int slot, ImGuiKey key) {
    const bool blocked = ImGui::GetIO().WantTextInput ||
                         Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible();
    const bool down = !blocked && ImGui::IsKeyDown(key);
    const bool pressed = down && !sKeyWas[slot];
    sKeyWas[slot] = down;
    return pressed;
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

void Update() {
    if (gPlayState == nullptr) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    const bool toggle = KeyPressed(0, ImGuiKey_1), nextType = KeyPressed(1, ImGuiKey_2),
               nextColor = KeyPressed(2, ImGuiKey_3);

    if (toggle && (sActive || !Busy(p))) {
        sActive = !sActive;
        if (sActive) {
            Player_UseItem(gPlayState, p, ITEM_NONE);
            sItemGrace = 20;
            sPoseValid = false;
            sClip = nullptr;
        }
    }
    if (sActive && nextType) {
        sType = (sType + 1) % BLADE_TYPE_MAX;
        sExtend = 0.0f;
    }
    if (sActive && nextColor) {
        sColor = (sColor + 1) % 6;
    }
    // Reaching for a normal item puts the blade away.
    if (sItemGrace > 0) {
        sItemGrace--;
    } else if (sActive && p->heldItemAction != PLAYER_IA_NONE) {
        sActive = false;
    }
    Math_StepToF(&sExtend, (sActive && !Busy(p)) ? 1.0f : 0.0f, 0.2f);
    if (!sActive || !CanPose(p)) {
        sPoseValid = false;
        return;
    }

    const float speed = fabsf(p->linearVelocity);
    const bool back = ABS((s16)(p->yaw - p->actor.shape.rot.y)) > 0x5000;
    float rate = 1.0f;
    bool legsOnly = false;
    if (speed < 0.3f) {
        SetClip(kStance[sType]);
    } else if (speed < 3.5f) {
        SetClip(back ? kWalkBack[sType] : kWalk[sType]);
        rate = std::clamp(speed / 2.0f, 0.5f, 1.5f);
        legsOnly = sType == SINGLE; // a single blade is walked with in its stance, the others have full body walks
    } else {
        SetClip(back ? kRunBack[sType] : kRun[sType]);
        rate = std::clamp(speed / 6.0f, 0.6f, 1.5f);
    }
    if (sClip == nullptr) {
        return;
    }
    sFrame = fmodf(sFrame + sClip->fps / 20.0f * rate, (float)sClip->frames);
    Pose target = Sample(*sClip, sFrame);
    if (legsOnly) {
        const Pose stance = Sample(sClips[kStance[sType]], 0.0f);
        std::copy(stance.rot + kUpper, stance.rot + kLimbs, target.rot + kUpper);
        std::copy(stance.blade, stance.blade + 2, target.blade);
    }
    if (sFade > 0) {
        const float t = 1.0f - (float)--sFade / kFadeTicks;
        target.root = Lerp(sFadeFrom.root, target.root, t);
        for (int l = 1; l < kLimbs; l++) {
            target.rot[l] = Blend(sFadeFrom.rot[l], target.rot[l], t, false);
        }
        for (int h = 0; h < 2; h++) {
            target.blade[h] = Blend(sFadeFrom.blade[h], target.blade[h], t, false);
        }
    }
    sPose = target;
    sPoseValid = true;
}

// The pose is only swapped in while drawing, so the game's own animation logic never sees it.
void DrawBegin() {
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

void DrawBlade(PlayState* play, Player* p, Gfx*& g, float start, float dir, float length) {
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

void Register() {
    sLoaded = Load();
    COND_HOOK(OnPlayerUpdate, sLoaded, Update);
    COND_HOOK(OnPlayDrawBegin, sLoaded, DrawBegin);
    COND_HOOK(OnPlayDrawEnd, sLoaded, DrawEnd);
}

RegisterShipInitFunc sInit(Register);
} // namespace

// Outside the namespace because OPEN_DISPS declares game functions where it is used.
static void DrawSaber(PlayState* play, Player* p, const char* hiltName, int hand) {
    const Hilt& h = sHilts[hiltName];
    const float k = LINK_IS_ADULT ? 1.0f : kChildScale;
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(0.0f, LINK_IS_ADULT ? 300.0f : 200.0f, 0.0f, MTXMODE_APPLY);
    if (sPoseValid) {
        const Vec3s a = ToEuler(sPose.blade[hand]);
        Matrix_RotateZYX(a.x, a.y, a.z, MTXMODE_APPLY);
    }
    Matrix_Scale(k, k, k, MTXMODE_APPLY);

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
    DrawBlade(play, p, g, h.blade1, 1.0f, h.length * sExtend);
    if (h.blade2 != 0.0f) {
        DrawBlade(play, p, g, h.blade2, -1.0f, h.length * sExtend);
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex) {
    // sSwapped is only set for the real player, so pause-screen and Dark Link drawing are unaffected.
    if (!sSwapped || player != GET_PLAYER(play) || player->actor.scale.y < 0.0f) {
        return;
    }
    if (limbIndex == PLAYER_LIMB_R_HAND) {
        DrawSaber(play, player, sType == STAFF ? "saber_dual_1" : "saber_1", 0);
    } else if (limbIndex == PLAYER_LIMB_L_HAND && sType == DUAL) {
        DrawSaber(play, player, "saber_1", 1);
    }
}
