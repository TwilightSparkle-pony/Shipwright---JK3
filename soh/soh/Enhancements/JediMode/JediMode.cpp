// Jedi Mode: keyboard and mouse only. Link moves and fights by Jedi Academy's rules instead of his own.
// All art and motion is read from jedilink.pak, which each player builds from their own files. Nothing is bundled here.
//   1 blade on / off (or puts an item away), 2 blade type (single, dual, staff), 3 blade color
//   H J L U are the C buttons (left, down, right, up), E or Enter is the game's own A button, Tab or M opens the pause menu
//   mouse look, WASD, Shift walk, Space jump (hold to go higher), C crouch (roll when running)
//   Q and R choose a Force power, F uses it. Direct shortcuts: F1 Push, F2 Pull, F3 Speed, F4 Sense, 5 Heal.
//   left mouse swing, Ctrl target, right mouse or Alt throws the blade (kicks with the staff), middle mouse changes style
#include "JediMode.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/frame_interpolation.h"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/audio/AudioSettings.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <libultraship/bridge/resourcebridge.h>
#include <ship/window/Window.h>
#include <ship/window/gui/Gui.h>
#include <spdlog/spdlog.h>
#include <imgui.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

extern "C" {
#include "macros.h"
#include "overlays/actors/ovl_Bg_Dy_Yoseizo/z_bg_dy_yoseizo.h"
#include "overlays/actors/ovl_Boss_Ganon2/z_boss_ganon2.h"
#include "overlays/actors/ovl_Boss_Goma/z_boss_goma.h"
#include "functions.h"
#include "variables.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Nutsball/z_en_nutsball.h"
#include "overlays/actors/ovl_En_Okuta/z_en_okuta.h"
#include "overlays/actors/ovl_En_Go2/z_en_go2.h"
#include "overlays/actors/ovl_En_Mb/z_en_mb.h"
#include "overlays/actors/ovl_En_Rd/z_en_rd.h"
#define this thisx
#include "overlays/actors/ovl_En_Ik/z_en_ik.h"
#include "overlays/actors/ovl_En_Goma/z_en_goma.h"
#include "overlays/actors/ovl_En_Ge2/z_en_ge2.h"
#include "overlays/actors/ovl_En_GeldB/z_en_geldb.h"
#include "overlays/actors/ovl_En_Skb/z_en_skb.h"
#include "overlays/actors/ovl_En_Heishi1/z_en_heishi1.h"
#include "overlays/actors/ovl_En_Dh/z_en_dh.h"
#include "overlays/actors/ovl_En_Dodojr/z_en_dodojr.h"
#include "overlays/actors/ovl_En_St/z_en_st.h"
#undef this
#include "overlays/actors/ovl_En_Test/z_en_test.h"
#include "overlays/actors/ovl_En_Wf/z_en_wf.h"
#include "overlays/actors/ovl_En_Zf/z_en_zf.h"
#include "objects/object_geldb/object_geldb.h"
#include "objects/object_skb/object_skb.h"
#include "objects/object_ik/object_ik.h"
#include "objects/object_mb/object_mb.h"
#include "objects/object_rd/object_rd.h"
#include "objects/object_sk2/object_sk2.h"
#include "objects/object_wf/object_wf.h"
#include "objects/object_zf/object_zf.h"
#include "soh/framebuffer_effects.h"
void BossGoma_FloorDamaged(BossGoma*, PlayState*);
void BossGoma_WallClimb(BossGoma*, PlayState*);
void EnGe2_Update(Actor*, PlayState*);
void EnGe2_Stand(EnGe2*, PlayState*);
void EnGeldB_SetupReady(EnGeldB*);
void EnRd_SetupIdle(EnRd*);
void func_80AFD0A4(EnSkb*);
void EnGe2_Walk(EnGe2*, PlayState*);
void EnGe2_AboutTurn(EnGe2*, PlayState*);
void EnGe2_TurnPlayerSpotted(EnGe2*, PlayState*);
void EnHeishi1_Walk(EnHeishi1*, PlayState*);
void EnHeishi1_Wait(EnHeishi1*, PlayState*);
void EnHeishi1_WaitNight(EnHeishi1*, PlayState*);
void EnWf_SetupWait(EnWf*);
void func_80A7489C(EnIk*); // combat idle
void EnGoma_SetupChasePlayer(EnGoma*);
void EnGoma_ChasePlayer(EnGoma*, PlayState*);
void EnGoma_Stand(EnGoma*, PlayState*);
void EnGoma_PrepareJump(EnGoma*, PlayState*);
void EnGoma_Jump(EnGoma*, PlayState*);
void EnDh_Walk(EnDh*, PlayState*);
void EnDh_Attack(EnDh*, PlayState*);
void EnDh_Retreat(EnDh*, PlayState*);
void EnDodojr_CrawlTowardsTarget(EnDodojr*, PlayState*);
void EnTest_SetupIdle(EnTest*);
void func_80B45384(EnZf*);
float OTRGetAspectRatio();
void SkelAnime_GetFrameData(AnimationHeader* animation, s32 frame, s32 limbCount, Vec3s* frameTable);
extern Gfx D_80116280[]; // makes Link's own model see-through
extern PlayState* gPlayState;
extern EffectSsInfo sEffectSsInfo;
extern s32 sDListsLodOffset;
int ResourceMgr_OTRSigCheck(char* imgData);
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
void Actor_Draw(PlayState* play, Actor* actor);
void Player_Action_80845CA4(Player* player, PlayState* play); // walking in or out through an exit
void Player_Action_8084B78C(Player* player, PlayState* play); // grab, push, pull
void Player_Action_8084B898(Player* player, PlayState* play);
void Player_Action_8084B9E4(Player* player, PlayState* play);
void Player_Action_8084BF1C(Player* player, PlayState* play); // climb wall or ladder
void Player_Action_8084BDFC(Player* player, PlayState* play); // pull up over edge
void Player_Action_8084D610(Player* player, PlayState* play); // these six are swimming
void Player_Action_8084D7C4(Player* player, PlayState* play);
void Player_Action_8084D84C(Player* player, PlayState* play);
void Player_Action_8084DAB4(Player* player, PlayState* play);
void Player_Action_8084DC48(Player* player, PlayState* play);
void Player_Action_8084E1EC(Player* player, PlayState* play);
void func_80839F90(Player* player, PlayState* play);          // stand still
s32 Player_ActionHandler_1(Player* player, PlayState* play);    // doors
s32 Player_ActionHandler_2(Player* player, PlayState* play);    // chests, and lifting things
s32 Player_ActionHandler_3(Player* player, PlayState* play);    // mounting Epona
s32 Player_ActionHandler_Talk(Player* player, PlayState* play); // people and signs
s32 Player_ActionHandler_5(Player* player, PlayState* play);  // ladders, crawlspaces and pushing blocks
void func_80838940(Player* player, LinkAnimationHeader* anim, f32 speedY, PlayState* play, u16 sfxId); // jump
void Player_PlayVoiceSfx(Player* player, u16 sfxId);
void Mouse_GetDelta(s32* x, s32* y);
int16_t OTRGetRectDimensionFromRightEdge(float v);
}

namespace {
constexpr int kLimbs = 22;       // root position + 21 rotations
constexpr int kFrameValues = 75; // the above as Vec3s, child root position, right and left blade angle in the hand
constexpr int kUpper = 10;       // limbs from here up are the upper body
constexpr int kHead = 11;
constexpr float kChildScale = 0.6923f;
constexpr int kFadeTicks = 4;
constexpr int kQuickFade = 2; // Academy gives swings and jumps a tenth of a second

struct Event { // a sound a move makes when it reaches a frame
    std::string sound;
    int frame, low, high, chance;
    bool legs, heavy;
};
struct Clip {
    int frames;
    float fps;
    const s16* data;
    std::vector<Event> events;
};
struct Sound {
    const s16* data;
    u32 length;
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
    Vec3f staffOffset{};
};

std::vector<u8> sPak;
std::unordered_map<std::string, Clip> sClips;
std::unordered_map<std::string, Tex> sTex;
std::unordered_map<std::string, Hilt> sHilts;
std::unordered_map<std::string, Sound> sSounds;
bool sLoaded = false;
int sHandOver = 0; // ticks the game gets to take an item out by itself

enum BladeType { SINGLE, DUAL, STAFF, BLADE_TYPE_MAX };
const char* const kStance[] = { "BOTH_STAND2", "BOTH_SABERDUAL_STANCE", "BOTH_SABERSTAFF_STANCE" };
const char* const kWalk[] = { "BOTH_WALK2", "BOTH_WALK_DUAL", "BOTH_WALK_STAFF" };
const char* const kRun[] = { "BOTH_RUN2", "BOTH_RUN_DUAL", "BOTH_RUN_STAFF" };
const char* const kWalkBack[] = { "BOTH_WALKBACK2", "BOTH_WALKBACK_DUAL", "BOTH_WALKBACK_STAFF" };
const char* const kRunBack[] = { "BOTH_RUNBACK2", "BOTH_RUNBACK2", "BOTH_RUNBACK2" };
const char* const kColors[] = { "blue", "green", "red", "yellow", "orange", "purple" };

bool sActive = false; // Jedi Mode is switched on
bool sLit = true;     // the blade is meant to be out
bool sItem = false;   // one of the game's own items is in his hands
int sType = SINGLE;
int sMenuSaber = -1; // apply after unpausing and putting away any native item
// Academy extends a blade over one second and releases the attack lock after 250 ms.
constexpr int kBladeTicks = 20;
constexpr float kAttackLength = 5.0f / kBladeTicks;

struct SaberChange {
    const Clip* clip;
    int tick;
    float frame;
    bool out;
};
SaberChange sChange = {};
int sColor = 0;
float sExtend = 0.0f; // 0 = blade in, 1 = fully out
Pose sPose;
bool sPoseValid = false;
bool sKeyWas[48];

// Sounds are mixed straight into the game's own output, on its audio thread. Two sounds on the same channel replace each
// other, except on AUTO, and the loops only last as long as they keep being asked for.
enum Channel { AUTO, WEAPON, BODY };
enum LoopSlot { HUM, FLYING, RUSH, SENSING, GUARDING, ZAPPING, RAGING, GRIPPING, LOOP_MAX };
struct Voice {
    const Sound* sound = nullptr;
    u32 at = 0;
    Channel channel = AUTO;
};
struct Loop {
    const Sound* sound = nullptr;
    u32 at = 0;
    int fresh = 0; // blocks of sound left before it falls silent
    float left = 0.0f, right = 0.0f, nowLeft = 0.0f, nowRight = 0.0f;
};
std::mutex sSoundLock;
Voice sVoices[24];
Loop sLoops[LOOP_MAX];

void PlaySound(const std::string& name, Channel channel = AUTO) {
    auto it = sSounds.find(name);
    if (it == sSounds.end()) {
        return;
    }
    std::lock_guard<std::mutex> lock(sSoundLock);
    Voice* use = nullptr;
    for (Voice& v : sVoices) {
        if (channel != AUTO && v.sound != nullptr && v.channel == channel) {
            use = &v;
            break;
        }
        if (use == nullptr && v.sound == nullptr) {
            use = &v;
        }
    }
    if (use != nullptr) {
        *use = { &it->second, 0, channel };
    }
}

int Pick(int low, int high) {
    return low + std::min((int)(Rand_ZeroOne() * (float)(high - low + 1)), high - low);
}

void PlayOneOf(const std::string& name, int low, int high, Channel channel = AUTO) {
    PlaySound(name + std::to_string(Pick(low, high)), channel);
}

void KeepLoop(LoopSlot slot, const char* name, float left, float right) {
    auto it = sSounds.find(name);
    if (it == sSounds.end()) {
        return;
    }
    std::lock_guard<std::mutex> lock(sSoundLock);
    Loop& l = sLoops[slot];
    if (l.sound != &it->second) {
        l.sound = &it->second;
        l.at = 0;
    }
    l.left = left;
    l.right = right;
    l.fresh = 9; // three blocks a tick, so this rides out a slow frame or two
}

// Sparks, smoke and scorch marks, following Academy's own effect files. Sizes and speeds are in its units.
enum FxKind { LINE, TAIL, PUFF };
struct Fx {
    FxKind kind;
    const Tex* tex;
    Vec3f pos, vel; // a line keeps its far end in vel
    float gravity, bounce;
    float size, sizeEnd, length, lengthEnd, alpha, alphaEnd;
    int age, life; // ticks; negative age has not started
    u32 id;
};
struct Mark {
    Vec3f at, along, side, normal; // middle, and half its length and width
    int age;
    u8 heat, tint;
    u32 id;
};
std::vector<Fx> sFx;
std::vector<Mark> sMarks;
u32 sFxId = 0;
Vec3f sBladeMiddle;
struct Contact { // where each blade touched something solid last
    bool touching = false;
    Vec3f at, normal;
    float reach = 1.0f; // how much of the blade is left after being cut short
};
Contact sContact[2];
float sBladeEnds[2][2]; // where each blade starts and stops along its own axis, for the trail
struct Past {
    MtxF at;
    u32 frame = 0;
} sPast[2];
float sGlowSize = 3.0f, sCoreSize = 1.0f, sHiltGlow = 5.6f; // these shimmer a little
LightInfo sLightInfo;
LightNode* sLight = nullptr;
float sHeadRoom = 0.0f; // extra distance kept from his hair when he is not swinging

float Between(float a, float b) {
    return a + (b - a) * Rand_ZeroOne();
}

struct Range {
    float low, high;
    float operator()() const {
        return Between(low, high);
    }
};
struct Axes {
    Vec3f f, r, u;
    Vec3f operator()(float x, float y, float z) const {
        return { f.x * x + r.x * y + u.x * z, f.y * x + r.y * y + u.y * z, f.z * x + r.z * y + u.z * z };
    }
};

Axes Around(Vec3f f) {
    const float n = sqrtf(f.x * f.x + f.y * f.y + f.z * f.z);
    f = n > 0.001f ? Vec3f{ f.x / n, f.y / n, f.z / n } : Vec3f{ 0.0f, 1.0f, 0.0f };
    Vec3f r = fabsf(f.y) < 0.9f ? Vec3f{ f.z, 0.0f, -f.x } : Vec3f{ 0.0f, -f.z, f.y };
    const float m = sqrtf(r.x * r.x + r.y * r.y + r.z * r.z);
    r = { r.x / m, r.y / m, r.z / m };
    return { f, r, { f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x } };
}

Vec3f Anywhere() {
    const float y = Between(-1.0f, 1.0f), w = Between(0.0f, 6.2832f), d = sqrtf(1.0f - y * y);
    return { d * cosf(w), y, d * sinf(w) };
}

void Emit(FxKind kind, const char* tex, Vec3f pos, Vec3f vel, float gravity, float bounce, Range size, Range sizeEnd, Range length,
          Range lengthEnd, Range alpha, float alphaEnd, Range life, float delay = 0.0f) {
    auto it = sTex.find(tex);
    if (it == sTex.end()) {
        return;
    }
    if (sFx.size() >= 320) {
        sFx.erase(sFx.begin(), sFx.begin() + 32);
    }
    sFx.push_back({ kind, &it->second, pos, vel, gravity, bounce, size(), sizeEnd(), length(), lengthEnd(), alpha(), alphaEnd,
                    -(int)(delay / 50.0f), std::max(1, (int)(life() / 50.0f)), ++sFxId });
}

const char* AnySpark() {
    return Rand_ZeroOne() < 0.5f ? "fx_spark" : "fx_spark2";
}

void SmokeFx(const Vec3f& at, const Axes& a, float k, bool black) {
    for (int i = 0; i < 4; i++) {
        const Vec3f o = a(4.0f * k, Between(-6.0f, 6.0f) * k, Between(-6.0f, 6.0f) * k);
        const Vec3f v = a(Between(15.0f, 20.0f), Between(-12.0f, 12.0f), Between(-12.0f, 12.0f));
        Emit(PUFF, black ? "fx_smoke" : "fx_steam", { at.x + o.x, at.y + o.y, at.z + o.z }, v, Between(12.0f, 32.0f), 0.0f,
             { black ? 4.0f : 6.0f, black ? 10.0f : 14.0f }, { 12.0f, 24.0f }, { 0, 0 }, { 0, 0 },
             { black ? 0.6f : 0.3f, black ? 0.6f : 0.4f }, 0.0f, { 800, 1200 }, Between(0.0f, 120.0f));
    }
}

void SparkTails(const Vec3f& at, const Axes& a, int count, Range life, float backward, float bounce) {
    for (int i = 0; i < count; i++) {
        Emit(TAIL, "fx_spark", at, a(Between(backward, 250.0f), Between(-80.0f, 80.0f), Between(-80.0f, 80.0f)),
             -Between(350.0f, 450.0f), bounce, { 0.3f, 0.4f }, { 0.3f, 0.4f }, { 4, 10 }, { 0.1f, 1 }, { 1, 1 }, 1.0f, life);
    }
}

void SparkLines(const Vec3f& at, const Axes& a, int count, float near_, float far_) {
    for (int i = 0; i < count; i++) {
        Emit(LINE, AnySpark(), at, a(Between(near_, far_), Between(-10.0f, 10.0f), Between(-10.0f, 10.0f)), 0.0f, 0.0f,
             { 0.2f, 0.5f }, { 0.2f, 0.5f }, { 0, 0 }, { 0, 0 }, { 0.25f, 1 }, 0.0f, { 100, 100 });
    }
}

// A blade resting on or dragging over something solid. Academy starts one of these every frame, so about three a tick.
void TouchFx(const Vec3f& at, const Vec3f& normal) {
    const Axes a = Around(normal);
    for (int i = 0; i < 3; i++) {
        SparkLines(at, a, Pick(2, 4), 6.0f, 12.0f);
        SparkTails(at, a, Pick(0, 1), { 700, 900 }, 120.0f, 0.0f);
    }
    Emit(PUFF, "fx_steam", at, a(Between(8.0f, 10.0f), Between(-6.0f, 6.0f), Between(-6.0f, 6.0f)), Between(6.0f, 12.0f), 0.0f,
         { 2, 6 }, { 6, 12 }, { 0, 0 }, { 0, 0 }, { 0.2f, 0.4f }, 0.0f, { 900, 1000 });
}

// Cutting into something that is not alive.
void CutFx(const Vec3f& at, const Vec3f& normal) {
    const Axes a = Around(normal);
    const float k = LINK_IS_ADULT ? 0.866f : 0.589f;
    SparkLines(at, a, Pick(4, 6), 12.0f, 18.0f);
    SparkTails(at, a, Pick(3, 6), { 600, 800 }, 120.0f, 0.3f);
    for (int i = Pick(3, 5); i > 0; i--) {
        Emit(PUFF, "fx_steam", at, a(Between(8.0f, 16.0f), Between(-12.0f, 12.0f), Between(-12.0f, 12.0f)), Between(12.0f, 24.0f),
             0.0f, { 4, 12 }, { 12, 24 }, { 0, 0 }, { 0, 0 }, { 0.2f, 0.4f }, 0.0f, { 800, 1000 });
    }
    SmokeFx(at, a, k, true);
    SmokeFx(at, a, k, false);
}

// Cutting into something alive.
void FleshFx(const Vec3f& at) {
    for (int i = 0; i < 8; i++) {
        const Axes a = Around(Anywhere());
        const bool tiny = i < 3;
        Emit(PUFF, "fx_ember", at, a(Between(90.0f, tiny ? 120.0f : 150.0f), Between(-80.0f, 80.0f), Between(-80.0f, 80.0f)),
             -Between(200.0f, 400.0f), 0.0f, { tiny ? 0.5f : 1.0f, tiny ? 0.6f : 1.2f }, { 1, 1 }, { 0, 0 }, { 0, 0 }, { 1, 1 },
             0.0f, { 300, 800 });
    }
    for (int i = 0; i < 2; i++) {
        Emit(PUFF, "fx_smoke", at, { Between(-10.0f, 10.0f), Between(20.0f, 30.0f), Between(-10.0f, 10.0f) }, Between(20.0f, 30.0f),
             0.0f, { 5, 7 }, { 13, 20 }, { 0, 0 }, { 0, 0 }, { 1, 1 }, 0.0f, { 500, 800 });
    }
}

// Blade against blade, or a blow turned aside.
void BlockFx(const Vec3f& at) {
    const Axes up = Around({ 0.0f, 1.0f, 0.0f });
    const float k = LINK_IS_ADULT ? 0.866f : 0.589f;
    for (int i = Pick(5, 8); i > 0; i--) {
        const Vec3f d = Anywhere();
        const float v = Between(150.0f, 350.0f);
        Emit(TAIL, "fx_spark", { at.x + d.x * 6.0f * k, at.y + d.y * 6.0f * k, at.z + d.z * 6.0f * k },
             { d.x * v, d.y * v, d.z * v }, 0.0f, 0.0f, { 0.3f, 0.5f }, { 0.3f, 0.5f }, { 4, 4 }, { 16, 28 }, { 1, 1 }, 0.0f,
             { 200, 400 });
    }
    SparkTails(at, up, Pick(5, 8), { 700, 1100 }, -120.0f, 0.3f);
    SmokeFx(at, up, k, false);
}

// Joins where the blade was to where it is now with a glowing scorch.
void AddMark(const Vec3f& a, const Vec3f& b, const Vec3f& n, float k) {
    Vec3f d = { b.x - a.x, b.y - a.y, b.z - a.z };
    const float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), r = 0.65f * k;
    if (len < 0.3f * k) { // holding still only keeps it hot
        if (!sMarks.empty()) {
            sMarks.back().age = 0;
        }
        return;
    }
    d = { d.x / len, d.y / len, d.z / len };
    const Vec3f side = { d.y * n.z - d.z * n.y, d.z * n.x - d.x * n.z, d.x * n.y - d.y * n.x };
    const float half = len * 0.5f + r;
    if (sMarks.size() >= 160) {
        sMarks.erase(sMarks.begin(), sMarks.begin() + 16);
    }
    sMarks.push_back({ { (a.x + b.x) * 0.5f + n.x * 0.15f, (a.y + b.y) * 0.5f + n.y * 0.15f, (a.z + b.z) * 0.5f + n.z * 0.15f },
                       { d.x * half, d.y * half, d.z * half },
                       { side.x * r, side.y * r, side.z * r },
                       n,
                       0,
                       (u8)Between(96.0f, 128.0f),
                       (u8)Between(0.0f, 15.0f),
                       ++sFxId });
}

void UpdateFx() {
    const float k = LINK_IS_ADULT ? 0.866f : 0.589f;
    for (Fx& f : sFx) {
        if (++f.age <= 0 || f.kind == LINE) {
            continue;
        }
        const Vec3f was = f.pos;
        f.vel.y += f.gravity * 0.05f;
        f.pos = { was.x + f.vel.x * k * 0.05f, was.y + f.vel.y * k * 0.05f, was.z + f.vel.z * k * 0.05f };
        CollisionPoly* poly = nullptr;
        s32 bgId = 0;
        Vec3f hit;
        if (f.bounce > 0.0f && BgCheck_EntityLineTest1(&gPlayState->colCtx, &f.pos, const_cast<Vec3f*>(&was), &hit, &poly, true,
                                                       true, true, false, &bgId) && poly != nullptr) {
            const Vec3f n = { COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y), COLPOLY_GET_NORMAL(poly->normal.z) };
            const float into = f.vel.x * n.x + f.vel.y * n.y + f.vel.z * n.z;
            f.vel = { (f.vel.x - 2.0f * into * n.x) * f.bounce, (f.vel.y - 2.0f * into * n.y) * f.bounce,
                      (f.vel.z - 2.0f * into * n.z) * f.bounce };
            f.pos = was;
        }
    }
    sFx.erase(std::remove_if(sFx.begin(), sFx.end(), [](const Fx& f) { return f.age >= f.life; }), sFx.end());
    for (Mark& m : sMarks) {
        m.age++;
    }
    sMarks.erase(std::remove_if(sMarks.begin(), sMarks.end(), [](const Mark& m) { return m.age >= 200; }), sMarks.end());
}

// Force energy starts full. Raising the limit during play leaves the extra space to regenerate.
float sForce = 100.0f;
float sForceMax = 100.0f;
int sForceFlash = 0; // ticks the gauge still blinks red after asking for too much

bool FairyProgression(int quest) {
    return quest != QUEST_RANDOMIZER && quest != QUEST_BOSSRUSH &&
           CVarGetInteger(CVAR_ENHANCEMENT("JediMode.Enabled"), 1);
}

// The three fountain entrances share a scene. Use the persistent per-entrance checks,
// with the old abilities as a fallback for saves made before the checks were tracked.
constexpr RandomizerInf kForceFountains[] = { RAND_INF_DMT_GREAT_FAIRY_REWARD, RAND_INF_DMC_GREAT_FAIRY_REWARD,
                                              RAND_INF_OGC_GREAT_FAIRY_REWARD };

bool ClaimedFairy(int fountain) {
    if (fountain < 0 || fountain >= (int)ARRAY_COUNT(kForceFountains)) {
        return false;
    }
    if (Flags_GetRandomizerInf(kForceFountains[fountain])) {
        return true;
    }
    switch (fountain) {
        case 0:
            return gSaveContext.isMagicAcquired;
        case 1:
            return gSaveContext.isDoubleMagicAcquired;
        case 2:
            return gSaveContext.isDoubleDefenseAcquired;
        default:
            return false;
    }
}

int FairyLevel() {
    return ClaimedFairy(0) + ClaimedFairy(1) + ClaimedFairy(2);
}

bool UseForceFairyDialogue() {
    return gPlayState && gPlayState->sceneNum == SCENE_GREAT_FAIRYS_FOUNTAIN_MAGIC &&
           gSaveContext.language == LANGUAGE_ENG && JediMode_UsesForceEnergy();
}

// The game's eight normal text colors stay available. Use a separate index for the filled gauge blue.
constexpr int kForceTextColor = 8;

void LoadForceText(bool* loadFromMessageTable, const std::string& text, TextBoxType type) {
    CustomMessage message(text, type);
    message.Format();
    // Insert the color controls after formatting so the reset byte (0x40) isn't read as a name.
    message.Replace("{energy}",
                    std::string("\x05") + static_cast<char>(0x40 | kForceTextColor) + "Force Energy\x05\x40");
    message.LoadIntoFont();
    *loadFromMessageTable = false;
}

void OpenForceText(uint16_t* textId, bool* loadFromMessageTable) {
    if (!*loadFromMessageTable || !UseForceFairyDialogue()) {
        return;
    }

    // @ is the save name, & is a line break and ^ starts the next box.
    std::string text;
    TextBoxType type = TEXTBOX_TYPE_BLACK;
    bool hint = false;
    switch (*textId) {
        case 0x00D7:
            text = "Welcome @!&I am the Great Fairy of Power!^I'm going to grant you more&{energy}.^Receive it now!";
            break;
        case 0x00D8:
            text = "Welcome @!&I am the Great Fairy of Wisdom!^I'm going to enhance your&{energy}.^Receive it now!";
            break;
        case 0x00D9:
            text = "Welcome @!&I am the Great Fairy of Courage!^I'm going to increase your&{energy}.^Receive it now!";
            break;
        case 0x00E4:
            type = TEXTBOX_TYPE_BLUE;
            text = "Your {energy} is enhanced!";
            hint = CVarGetInteger(CVAR_ENHANCEMENT("TimeSavers.SkipMiscInteractions"), 0);
            break;
        case 0x00E5:
            type = TEXTBOX_TYPE_BLUE;
            text = "Your {energy} is increased!";
            break;
        case 0x00E7:
            hint = true;
            break;
        case 0x00E8:
        case 0x00E9:
            text = "Your {energy} has been&enhanced! Now you have 25&more points of energy.";
            hint = true;
            break;
        default:
            return;
    }
    if (hint) {
        if (!text.empty()) {
            text += "^";
        }
        text += FairyLevel() == 3
                    ? "You should go visit that&blonde-haired fellow.^He may be able to upgrade&you further."
                    : "Visit my Fairy sisters for&more energy!";
    }
    LoadForceText(loadFromMessageTable, text, type);
}

bool sFillForceOnLoad = true;

void UpdateForceCapacity() {
    const bool useTestLevel =
        IS_RANDO || IS_BOSS_RUSH || CVarGetInteger(CVAR_ENHANCEMENT("JediMode.OverrideEnergy"), 0);
    const int level =
        useTestLevel ? std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.EnergyLevel"), 0), 0, 4) : FairyLevel();
    const float capacity = 100.0f + 25.0f * level;
    if (sFillForceOnLoad || capacity > sForceMax) {
        sForce = capacity;
        sFillForceOnLoad = false;
    }
    sForceMax = capacity;
    sForce = std::min(sForce, sForceMax);
}

bool SpendForce(float cost, float need) {
    if (sForce < need) {
        sForceFlash = 20;
        return false;
    }
    sForce = std::max(0.0f, sForce - cost);
    return true;
}

bool sUsingForcePool = false;

bool IsFairySpell(u8 item) {
    return item == ITEM_DINS_FIRE || item == ITEM_FARORES_WIND || item == ITEM_NAYRUS_LOVE;
}

void PrepareForcePool(bool sceneLoad) {
    const bool enabled = JediMode_UsesForceEnergy();
    if (!sceneLoad && enabled == sUsingForcePool) {
        return;
    }
    sUsingForcePool = enabled;
    if (!enabled) {
        return;
    }
    // Keep legacy reward flags for progression. No current or pending green meter.
    gSaveContext.magic = 0;
    gSaveContext.magicCapacity = 0;
    gSaveContext.magicLevel = 0;
    gSaveContext.magicTarget = 0;
    gSaveContext.magicFillTarget = 0;
    gSaveContext.magicState = gSaveContext.prevMagicState = MAGIC_STATE_IDLE;
    gSaveContext.nayrusLoveTimer = 0;
    gSaveContext.fw.set = 0;
    gSaveContext.ship.backupFW.set = 0;
    for (u8& item : gSaveContext.inventory.items) {
        if (IsFairySpell(item)) {
            item = ITEM_NONE;
        }
    }
    for (ItemEquips* equips : { &gSaveContext.equips, &gSaveContext.childEquips, &gSaveContext.adultEquips }) {
        for (size_t i = 0; i < ARRAY_COUNT(equips->buttonItems); ++i) {
            if (IsFairySpell(equips->buttonItems[i])) {
                equips->buttonItems[i] = ITEM_NONE;
                if (i != 0) {
                    equips->cButtonSlots[i - 1] = SLOT_NONE;
                }
            }
        }
    }
}

void RefillForce() {
    sForce = sForceMax;
    sForceFlash = 0;
}

void GrantFairyEnergy(int fountain) {
    if (fountain >= 0 && fountain < (int)ARRAY_COUNT(kForceFountains) && !ClaimedFairy(fountain)) {
        Flags_SetRandomizerInf(kForceFountains[fountain]);
    }
    UpdateForceCapacity();
    RefillForce();
    gSaveContext.healthAccumulator = MAX_HEALTH;
}

// Use the ordinary item costs. The Lens keeps the game's timer, pause and unequip rules.
bool ChangeForceEnergy(PlayState* play, int amount, int type) {
    if (amount < 0) {
        return false;
    }
    switch (type) {
        case MAGIC_ADD:
            sForce = std::min(sForceMax, sForce + amount);
            return true;
        case MAGIC_CONSUME_LENS:
            if (gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS) {
                return true;
            }
            if (!play || gSaveContext.magicState != MAGIC_STATE_IDLE || !SpendForce(0, 1)) {
                return false;
            }
            play->interfaceCtx.unk_230 = 80;
            gSaveContext.magicState = MAGIC_STATE_CONSUME_LENS;
            return true;
        case MAGIC_CONSUME_NOW:
        case MAGIC_CONSUME_NOW_ALT:
            if (gSaveContext.magicState != MAGIC_STATE_IDLE && gSaveContext.magicState != MAGIC_STATE_CONSUME_LENS) {
                return false;
            }
            if (!SpendForce(static_cast<float>(amount), static_cast<float>(amount))) {
                return false;
            }
            if (play && gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS) {
                play->actorCtx.lensActive = false;
                gSaveContext.magicState = MAGIC_STATE_IDLE;
            }
            return true;
        default:
            // The removed spell and charged sword actions cannot reserve energy.
            return false;
    }
}

// One body half playing one clip, with a short blend whenever the clip changes.
struct Track {
    const Clip* clip = nullptr;
    float frame = 0.0f;
    int fade = 0, fadeLength = 1;
    Pose from, out;
    bool valid = false;
};
Track sLegs, sTorso;

// Swings, named by the side the blade starts from and ends on.
enum Side { BR, R, TR, T, TL, L, BL, B, SIDE_MAX };
const char* const kSide[] = { "BR", "_R", "TR", "T_", "TL", "_L", "BL", "B_" };
const Side kSwingEnd[] = { TL, L, BL, B, BR, Side::R, TR, B }; // by start side
enum Phase { READY, WINDUP, SWING, LINK, RECOVER, PARRY };
Phase sPhase = READY;
Side sFrom = Side::R;
int sChain = 0;
int sStyle = 2; // 1 fast, 2 medium, 3 strong
const Clip* sSwing = nullptr;
float sSwingFrame = 0.0f;
bool sStaffToss = false;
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
int sAirWay = 0; // which way he is carried: forward, back, left, right
const char* sLandClip = "BOTH_LAND1";
int sAirTicks = 0;
float sFallSpeed = 0.0f;
bool sSlowFall = false; // acrobatics hang in the air at half gravity and cannot be steered
bool sForced = false, sFlipped = false;
bool sJumped = false; // in the air because he jumped, not because he fell
bool sSwim = false, sLeaving = false, sRunning = false;

// Whole-body moves: one clip that also decides how he travels.
enum Act { NO_ACT, ROLL, FLIP, WALL_RUN, WALL_UP, WALL_GRAB, ATTACK, KICK, DOWN };
Act sAct = NO_ACT;
std::string sActName;
const Clip* sActClip = nullptr;
float sActFrame = 0.0f, sActYaw = 0.0f;
float sActF = 0.0f, sActR = 0.0f;

// Left alone for a while, he shifts about.
const Clip* sIdleClip = nullptr;
float sIdleFrame = 0.0f;
int sIdleTicks = 0;

bool sCamValid = false;
Vec3f sCamTarget, sCamEye;
float sWasYaw = 0.0f;    // where he faced when the game last took over
bool sShowedOff = false; // it was to hold up something he got
bool sFixed = false; // the scene insists on its own camera

// The thrown blade.
enum Throw { HELD, AWAY, COMING };
Throw sThrow = HELD;
Vec3f sThrowPos;
float sThrowSpin = 0.0f;
int sThrowTicks = 0;

Vec3f sHeadCenter;
bool sHeadKnown = false;
Vec3f sBody[4]; // chest, belly and knees
float sBodyRoom = 0.0f;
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

Vec3f Cross(const Vec3f& a, const Vec3f& b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

Vec3f Scaled(Vec3f v, float length) {
    const float n = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    return n > 1e-6f ? Vec3f{ v.x / n * length, v.y / n * length, v.z / n * length } : Vec3f{ 0.0f, length, 0.0f };
}

Vec3f Add(const Vec3f& a, const Vec3f& b, float k = 1.0f) {
    return { a.x + b.x * k, a.y + b.y * k, a.z + b.z * k };
}

float Dot(const Vec3f& a, const Vec3f& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Quat Back(const Quat& q) {
    return { q.w, -q.x, -q.y, -q.z };
}

Vec3f Rotated(const Quat& q, const Vec3f& v) {
    const Quat r = Mul(Mul(q, { 0.0f, v.x, v.y, v.z }), Back(q));
    return { r.x, r.y, r.z };
}

// The shortest turn that takes one direction to another.
Quat Arc(const Vec3f& from, const Vec3f& to) {
    const Vec3f a = Scaled(from, 1.0f), b = Scaled(to, 1.0f), c = Cross(a, b);
    const float w = 1.0f + Dot(a, b), n = sqrtf(w * w + Dot(c, c));
    return n < 1e-3f ? Quat{ 1.0f, 0.0f, 0.0f, 0.0f } : Quat{ w / n, c.x / n, c.y / n, c.z / n };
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

void Play(Track& t, const Clip* clip, float frame, int blend = kFadeTicks) {
    if (clip == nullptr) {
        return;
    }
    if (t.clip != clip) {
        if (t.valid) {
            t.from = t.out;
            t.fade = t.fadeLength = blend;
        }
        t.clip = clip;
    }
    t.frame = frame;
}

Vec3f JointOffset(Player* p, int limb) {
    const Vec3s& j = ((StandardLimb*)p->skelAnime.skeleton[limb - 1])->jointPos;
    return { (float)j.x, (float)j.y, (float)j.z };
}

// Academy's steps can be narrower than a single Link boot. Open both hips by the same amount
// before blending the stride, and counter-rotate the ankles so the soles keep their orientation.
void SpaceSteps(Pose& pose, float width) {
    Player* p = GET_PLAYER(gPlayState);
    if (!p->skelAnime.skeleton) {
        return;
    }
    const Quat lower = Mul(pose.rot[PLAYER_LIMB_WAIST], pose.rot[PLAYER_LIMB_LOWER]);
    const Vec3f hips = Add(JointOffset(p, PLAYER_LIMB_L_THIGH), JointOffset(p, PLAYER_LIMB_R_THIGH), -1.0f);
    float gap = Rotated(lower, hips).x, drop = 0.0f;
    Quat shin[2];
    for (int i = 0; i < 2; ++i) {
        const int l = i ? PLAYER_LIMB_L_THIGH : PLAYER_LIMB_R_THIGH;
        const Quat thigh = Mul(lower, pose.rot[l]);
        shin[i] = Mul(thigh, pose.rot[l + 1]);
        const Vec3f leg = Add(Rotated(thigh, JointOffset(p, l + 1)), Rotated(shin[i], JointOffset(p, l + 2)));
        gap += i ? leg.x : -leg.x;
        drop -= leg.y;
    }
    const float shortfall = width * hips.z - gap;
    if (shortfall <= 0.0f || drop <= 0.0f) {
        return;
    }
    const float half = 0.5f * std::min(0.14f, atan2f(shortfall, drop));
    for (int i = 0; i < 2; ++i) {
        const int l = i ? PLAYER_LIMB_L_THIGH : PLAYER_LIMB_R_THIGH;
        const Quat spread = { cosf(half), 0.0f, 0.0f, i ? sinf(half) : -sinf(half) };
        pose.rot[l] = Mul(Mul(Back(lower), spread), Mul(lower, pose.rot[l]));
        pose.rot[l + 2] = Mul(Back(Mul(spread, shin[i])), Mul(shin[i], pose.rot[l + 2]));
    }
}

void Finish(Track& t, bool loop, float stepWidth = 0.0f) {
    const float last = (float)(t.clip->frames - 1);
    Pose p = Sample(*t.clip, loop ? t.frame : std::min(t.frame, last));
    if (stepWidth > 0.0f) {
        SpaceSteps(p, stepWidth);
    }
    // Academy spreads these staff turns over several spine bones. Keep Link's chest over his hips
    // and preserve the clip's gaze before blending into the next swing.
    if (&t == &sTorso && sType == STAFF && sSwing == t.clip && (sFrom == BL || sFrom == TR) &&
        (sPhase == WINDUP || sPhase == SWING || sPhase == RECOVER || t.clip == Find("BOTH_T7_TR_BL"))) {
        // Ease into a wider turn when planted, letting his head follow before the neck limit kicks in.
        const bool planted = sPhase == SWING && sLegs.clip == t.clip;
        const Quat upright = { 0.5f, 0.5f, 0.5f, 0.5f };
        const Quat forward = { 0.0f, 0.70710678f, 0.0f, 0.70710678f };
        const Quat source = p.rot[kUpper];
        const Quat gaze = Mul(source, p.rot[kHead]);
        if (planted) {
            const Quat before = Sample(*t.clip, std::max(t.frame - 1.0f, 0.0f)).rot[kUpper];
            const Quat after = Sample(*t.clip, std::min(t.frame + 1.0f, last)).rot[kUpper];
            p.rot[kUpper] = Blend(p.rot[kUpper], Blend(before, after, 0.5f, false), 0.5f, false);
        }
        const float twist = sStaffToss ? 0.43f + 0.37f * t.frame / last : planted ? 0.715f : 0.43f;
        p.rot[kUpper] = Blend(upright, p.rot[kUpper], twist, false);
        p.rot[kHead] = Mul(Back(p.rot[kUpper]), Blend(forward, gaze, planted ? 0.75f : 0.5f, false));
        if (sStaffToss) {
            // Keep the airborne staff on its own axis while Link turns underneath it.
            const int arm = PLAYER_LIMB_R_SHOULDER;
            const Quat hand = Mul(Mul(p.rot[arm], p.rot[arm + 1]), p.rot[arm + 2]);
            const Quat correction = Mul(Back(Mul(p.rot[kUpper], hand)), Mul(source, hand));
            const float flight = std::clamp((last - t.frame - 1.0f) * 0.5f, 0.0f, 1.0f);
            p.blade[0] = Blend(p.blade[0], Mul(correction, p.blade[0]), flight, false);
        }
        if (planted || sStaffToss) {
            const Quat straight = { 0.70710678f, 0.0f, 0.0f, 0.70710678f };
            p.rot[kHead] = Blend(straight, p.rot[kHead], 0.5f, false);
        }
    }
    if (t.fade > 0) {
        const float k = 1.0f - (float)--t.fade / (float)t.fadeLength;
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
    bool ok = sPak.size() > 16 && memcmp(sPak.data(), "JLK3", 4) == 0;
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
            sClips[id] = { (int)frames, fps, (const s16*)&sPak[off], {} };
        }
    }
    // The phase names exceed the pack's 31-character limit. Academy's animation.cfg
    // defines all three as ranges of the same 31-frame two-handed cast.
    const Clip* lightning = Find("BOTH_FORCE_2HANDEDLIGHTNING");
    if (lightning != nullptr && lightning->frames == 31) {
        const auto phase = [lightning](const char* name, int first, int count) {
            sClips.emplace(name, Clip{ count, lightning->fps, lightning->data + first * kFrameValues, {} });
        };
        phase("BOTH_FORCE_2HANDEDLIGHTNING_START", 0, 5);
        phase("BOTH_FORCE_2HANDEDLIGHTNING_HOLD", 5, 15);
        phase("BOTH_FORCE_2HANDEDLIGHTNING_RELEASE", 20, 11);
    }
    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name();
        const u32 w = u(), h = u(), off = u();
        if (w <= 256 && h <= 256 && fits(off, w * h * 4)) {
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
    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name();
        const u32 length = u(), off = u();
        if (length > 0 && length < 32000 * 60 && off % 2 == 0 && fits(off, (size_t)length * 2)) {
            sSounds[id] = { (const s16*)&sPak[off], length };
        }
    }
    for (u32 n = u(); ok && n > 0; n--) {
        const std::string id = name(), sound = name();
        u16 frame;
        u8 b[6];
        read(&frame, 2);
        read(b, 6);
        auto it = sClips.find(id);
        if (ok && it != sClips.end()) {
            it->second.events.push_back({ sound, frame, b[1], b[2], b[3], b[0] == 1, sound == "step" && b[1] != 0 });
        }
    }
    for (int i = 0; i < BLADE_TYPE_MAX; i++) {
        ok = ok && sClips.count(kStance[i]);
    }
    SPDLOG_INFO("Jedi Mode: {} moves, {} textures, {} hilts, ok={}", sClips.size(), sTex.size(), sHilts.size(), ok);
    return ok && sHilts.count("saber_1") && sHilts.count("saber_dual_1") && sTex.count("saber_1") &&
           sTex.count("saber_dual_1") && sTex.count("core_blue") && sTex.count("halo_blue") && sTex.count("blob_blue");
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
                      PLAYER_STATE1_CLIMBING_LADDER | PLAYER_STATE1_ON_HORSE |
                      PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE;

// Walking in or out of a place, or waiting while the picture shows him what a switch did. The game moves him, but he looks
// the same as ever.
bool Passing(Player* p) {
    static const u8 kStanding[] = { 1, 5, 7, 8, 69, 76, 77, 83 }; // waiting, looking up at something, and the like
    if (gPlayState->csCtx.state == CS_STATE_IDLE && std::count(std::begin(kStanding), std::end(kStanding), p->csAction) != 0) {
        return !(p->stateFlags1 & kBusy & ~PLAYER_STATE1_IN_CUTSCENE);
    }
    return p->actionFunc == Player_Action_80845CA4 && p->csAction == 0 &&
           !(p->stateFlags1 & kBusy & ~(PLAYER_STATE1_LOADING | PLAYER_STATE1_IN_CUTSCENE));
}

bool sWallClimb = false;

bool HandsOccupied(Player* p) {
    return sWallClimb || (p->stateFlags1 & PLAYER_STATE1_CLIMBING_LADDER) ||
           (p->stateFlags2 & (PLAYER_STATE2_GRABBING_DYNAPOLY | PLAYER_STATE2_MOVING_DYNAPOLY)) ||
           p->actionFunc == Player_Action_8084B78C || p->actionFunc == Player_Action_8084B898 ||
           p->actionFunc == Player_Action_8084B9E4;
}

// The saber stays hidden here and the game moves Link itself.
bool Busy(Player* p) {
    if (HandsOccupied(p)) {
        return true;
    }
    if (Passing(p)) {
        return false;
    }
    return (p->stateFlags1 & kBusy) || p->csAction != 0 || (p->stateFlags2 & PLAYER_STATE2_CRAWLING);
}

// Jumping, rolling and getting hurt keep Link's own motion for now, blade still in hand.
bool CanPose(Player* p) {
    return !Busy(p) && (p->actor.bgCheckFlags & 1) && p->actionFunc != Player_Action_Roll &&
           !(p->stateFlags1 &
             (PLAYER_STATE1_JUMPING | PLAYER_STATE1_FREEFALL | PLAYER_STATE1_DAMAGED | PLAYER_STATE1_FIRST_PERSON)) &&
           !(p->stateFlags2 & PLAYER_STATE2_GRABBED_BY_ENEMY);
}

int StyleGroup() {
    return sType == DUAL ? 6 : sType == STAFF ? 7 : sStyle;
}

const char* Stance() {
    if (!sLit) {
        return "BOTH_STAND1";
    }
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
    sStaffToss = phase == LINK && sType == STAFF && clip != nullptr && clip->frames > 1 &&
                 clip == Find("BOTH_T7_TR_BL");
    sSwingFrame = 0.0f;
}

void StartSwing(Player* p) {
    SetPhase(SWING, Find(SwingName('A', kSide[sFrom], kSide[kSwingEnd[sFrom]])));
    p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0;
    const int first = sType != SINGLE ? 4 : sStyle * 3 - 2; // three sounds each for fast, medium and strong
    PlayOneOf("saber/saberhup", first, first + 2, WEAPON);
    sChain++;
}

bool Swinging() {
    return (sPhase != READY && sPhase != PARRY) || sAct == ROLL || sAct == ATTACK || sAct == KICK;
}

struct Rage {
    int level = 0;
    float age = 0.0f, duration = 0.0f, stop = 0.0f, recovery = 0.0f;
    float drainAt = 0.0f;
    int healthRemainder = 0;
} sRage;

bool ChainAllowed() {
    if (sRage.recovery > 0.0f) {
        return false;
    }
    if (sRage.level) {
        return true;
    }
    if (sType != SINGLE || sStyle == 1) {
        return true;
    }
    return sChain < (sStyle == 3 ? 2 : 5);
}

void UpdateSwing(Player* p, bool attackHeld, bool attackPressed) {
    if (sAct == ROLL || sAct == ATTACK || sAct == KICK || sAct == WALL_GRAB || sAct == DOWN) {
        sAttackQueued = false;
        return;
    }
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
            if (sType == SINGLE && sStyle == 3) {
                PlayOneOf("saber/saberhup", 1, 3, WEAPON);
            }
        }
        return;
    }
    float speed = sSwing->fps / 20.0f;
    if (sPhase == LINK && sType == SINGLE && sStyle != 2) {
        speed *= sStyle == 1 ? 1.5f : 0.75f;
    }
    if (sRage.recovery > 0.0f && sPhase != PARRY) {
        speed *= 0.75f;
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
Actor* Target(Player* p);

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
    if (const Actor* target = Target(p); target != nullptr && sThrow == AWAY) {
        goal = target->focus.pos;
    }
    const Vec3f d = { goal.x - sThrowPos.x, goal.y - sThrowPos.y, goal.z - sThrowPos.z };
    const float dist = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (sThrow == COMING && dist <= step) {
        PlaySound("saber/saber_catch");
        sThrow = HELD;
        return;
    }
    const float t = dist > 0.0f ? std::min(1.0f, step / dist) : 0.0f;
    const Vec3f next = { sThrowPos.x + d.x * t, sThrowPos.y + d.y * t, sThrowPos.z + d.z * t };
    if (sThrow == AWAY) {
        Vec3f stop;
        const bool wall = CameraLine(sThrowPos, next, &stop);
        sThrowPos = stop;
        // It stays out for a second at least. Ten points a second drain away while it does, and it comes home when they run out.
        if (wall || (sThrowTicks >= 20 && !held)) {
            sThrow = COMING;
        } else if (sThrowTicks % 2 == 0 && sForce < 1.0f) {
            sThrow = COMING;
        } else if (sThrowTicks % 2 == 0) {
            SpendForce(1.0f, 1.0f);
        }
    } else {
        sThrowPos = next; // passes through things on the way back so it can never get stuck
    }
}

// Speed builds and bleeds off the way it does in Jedi Academy, in tiny steps because the game only ticks 20 times a second.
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

bool IsSwimAction(PlayerActionFunc f) {
    return f == Player_Action_8084D610 || f == Player_Action_8084D7C4 || f == Player_Action_8084D84C ||
           f == Player_Action_8084DAB4 || f == Player_Action_8084DC48 || f == Player_Action_8084E1EC;
}

bool WantControl(Player* p) {
    return sActive && !sItem && sHandOver == 0 && !Busy(p) && p->csAction == 0 && gPlayState->msgCtx.msgMode == MSGMODE_NONE &&
           !(p->stateFlags1 & (PLAYER_STATE1_DAMAGED | PLAYER_STATE1_TALKING | PLAYER_STATE1_FIRST_PERSON)) &&
           (IsMoveAction(p->actionFunc) || IsSwimAction(p->actionFunc) || p->actionFunc == Player_Action_8084411C);
}

void Capture(bool on) {
    static bool captured = false;
    if (on != captured) {
        Ship::Context::GetRawInstance()->GetWindow()->SetMouseCapture(on);
        captured = on;
    }
}

// Runs before the game reads its buttons, so Space jumps instead of pausing and Link never reaches for his sword.
void FilterInput() {
    Capture(sControl && sActive && !sFixed && gPlayState != nullptr && gPlayState->pauseCtx.state == 0 && !MenuOpen());
    if (gPlayState == nullptr || !sActive) {
        return;
    }
    Input* in = &gPlayState->state.input[0];
    const bool pause = KeyPressed(8, ImGui::IsKeyDown(ImGuiKey_Tab));
    // The game's own key for the minimap is also Use, so it gets another.
    const bool map = KeyPressed(31, Down(ImGuiKey_M));
    if (gPlayState->pauseCtx.state != 0) {
        if (pause) { // the key that opened the menu closes it too
            in->press.button |= BTN_START;
        }
        // Use picks things in the menu as well.
        in->cur.button &= Down(ImGuiKey_E) ? ~BTN_L : ~0;
        in->press.button &= Down(ImGuiKey_E) ? ~BTN_L : ~0;
        if (KeyPressed(16, Down(ImGuiKey_E) || Down(ImGuiKey_Enter))) {
            in->press.button |= BTN_A;
        }
        return;
    }
    if (Down(ImGuiKey_E)) {
        in->cur.button &= ~BTN_L;
        in->press.button &= ~BTN_L;
    }
    if (gPlayState->msgCtx.msgMode != MSGMODE_NONE) { // reading, or playing the ocarina, where every button is a note
        const u8 mode = gPlayState->msgCtx.msgMode;
        const bool ocarina = mode >= MSGMODE_OCARINA_STARTING && mode < MSGMODE_TEXT_AWAIT_NEXT;
        if (KeyPressed(16, Down(ImGuiKey_E) || Down(ImGuiKey_Enter)) && !ocarina) {
            // While the words are still appearing it hurries them along; after that it answers. Shopkeepers would take the
            // hurry button as walking away.
            const Actor* speaker = gPlayState->msgCtx.talkActor;
            const bool shop = speaker != nullptr && speaker->id == ACTOR_EN_OSSAN;
            in->press.button |= mode <= MSGMODE_TEXT_DISPLAYING && !shop ? BTN_B : BTN_A;
        }
        if (KeyPressed(21, Down(ImGuiKey_1))) {
            in->press.button |= BTN_B;
            sKeyWas[0] = true; // stopping should not also switch the blade
        }
        return;
    }
    if (sControl) {
        in->cur.button = in->press.button = in->rel.button = 0;
        in->cur.stick_x = in->cur.stick_y = in->rel.stick_x = in->rel.stick_y = 0;
    } else {
        if (Down(ImGuiKey_Space)) {
            in->cur.button &= ~BTN_START;
            in->press.button &= ~BTN_START;
        }
        const u8 b = gSaveContext.equips.buttonItems[0];
        if (b == ITEM_NONE || b == ITEM_SWORD_KNIFE || (b >= ITEM_SWORD_KOKIRI && b <= ITEM_SWORD_BGS)) {
            in->cur.button &= ~BTN_B;
            in->press.button &= ~BTN_B;
        }
    }
    const struct {
        bool down;
        u16 button;
    } keys[] = { { Down(ImGuiKey_E) || Down(ImGuiKey_Enter), BTN_A }, { Down(ImGuiKey_H), BTN_CLEFT },
                 { Down(ImGuiKey_J), BTN_CDOWN },                    { Down(ImGuiKey_L), BTN_CRIGHT },
                 { Down(ImGuiKey_U), BTN_CUP } };
    const u16 clash = Down(ImGuiKey_H) ? BTN_DRIGHT : 0; // already means something else to the game
    in->cur.button &= ~clash;
    in->press.button &= ~clash;
    for (int i = 0; i < 5; i++) {
        const bool pressed = KeyPressed(16 + i, keys[i].down);
        in->cur.button |= keys[i].down ? keys[i].button : 0;
        in->press.button |= pressed ? keys[i].button : 0;
    }
    const bool target = Down(ImGuiKey_LeftCtrl) || Down(ImGuiKey_RightCtrl);
    in->cur.button |= target ? BTN_Z : 0;
    in->press.button |= KeyPressed(22, target) ? BTN_Z : 0;
    if (pause) {
        in->press.button |= BTN_START;
    }
    if (map) {
        in->press.button |= BTN_L;
    }
}

// What he is locked onto, if anything.
Actor* Target(Player* p) {
    return p->focusActor != nullptr && p->focusActor->update != nullptr ? p->focusActor : nullptr;
}

// These leave his feet free to walk while the arms do the work.
bool ArmsOnlyName(const std::string& n) {
    return n == "BOTH_A1_SPECIAL" || n == "BOTH_SPINATTACK6" || n == "BOTH_SPINATTACK7";
}

float Elapsed() { // milliseconds into the current whole-body move
    return sActClip == nullptr ? 0.0f : sActFrame / sActClip->fps * 1000.0f;
}

float Left() {
    return sActClip == nullptr ? 0.0f : (float)sActClip->frames / sActClip->fps * 1000.0f - Elapsed();
}

void EndAct() {
    sAct = NO_ACT;
    sActClip = nullptr;
    sActName.clear();
}

bool StartAct(Player* p, Act act, const std::string& name) {
    const Clip* clip = Find(name);
    if (clip == nullptr) {
        return false;
    }
    if (act != FLIP && act != WALL_RUN) { // flips and wall runs can be swung through
        StopSwing(p);
    }
    p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0;
    sAct = act;
    sActName = name;
    sActClip = clip;
    sActFrame = 0.0f;
    sActYaw = sYaw;
    sActF = sMoveF;
    sActR = sMoveR;
    sLand = 0;
    if (act == ATTACK) {
        PlayOneOf("saber/saberhup", 1, 3, WEAPON);
    } else if (act == ROLL) {
        PlaySound("player/roll1", BODY);
    }
    return true;
}

float BodyUnit() {
    return LINK_IS_ADULT ? kUnit : kUnit * 0.68f;
}

// Is there something solid this way, and which way does it face?
bool Wall(Player* p, float dx, float dz, float reach, Vec3f* normal, float height = 40.0f) {
    const float k = BodyUnit(), d = (20.0f + reach) * k;
    Vec3f a = { p->actor.world.pos.x, p->actor.world.pos.y + height * k, p->actor.world.pos.z };
    Vec3f b = { a.x + dx * d, a.y, a.z + dz * d }, hit;
    CollisionPoly* poly = nullptr;
    s32 bgId = 0;
    if (!BgCheck_EntityLineTest1(&gPlayState->colCtx, &a, &b, &hit, &poly, true, false, false, true, &bgId) ||
        poly == nullptr) {
        return false;
    }
    *normal = { COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y), COLPOLY_GET_NORMAL(poly->normal.z) };
    return true;
}

// Directions relative to where he is looking.
Vec3f Toward(float forward, float right) {
    const float yaw = sYaw * (3.14159265f / 180.0f);
    return { sinf(yaw) * forward - cosf(yaw) * right, 0.0f, cosf(yaw) * forward + sinf(yaw) * right };
}

void Push(float forward, float right) {
    const Vec3f v = Toward(forward, right);
    sVelX = v.x;
    sVelZ = v.z;
}

// Which way his speed takes him compared with where he faces: 0 forward, 1 back, 2 left, 3 right, -1 for too slow to say.
int Carried(float slowest, float bias) {
    const float yaw = sYaw * (3.14159265f / 180.0f);
    const float f = sVelX * sinf(yaw) + sVelZ * cosf(yaw), r = sVelZ * sinf(yaw) - sVelX * cosf(yaw);
    if (fabsf(r) > fabsf(f) * bias) {
        return fabsf(r) < slowest ? -1 : r > 0.0f ? 3 : 2;
    }
    return fabsf(f) < slowest ? -1 : f > 0.0f ? 0 : 1;
}

void Launch(Player* p, float up, u16 voice = NA_SE_VO_LI_SWORD_N) {
    const float v = up * BodyScale() / 30.0f;
    if (p->actionFunc != Player_Action_8084411C) {
        func_80838940(p, nullptr, v, gPlayState, voice);
    }
    p->actor.velocity.y = v;
    sAirWay = 0;
    sAir = true;
    sAirTicks = 0;
    sFlipped = sForced = sSlowFall = false;
    sJumped = true;
    sJumpStartY = p->actor.world.pos.y;
}

Actor* NearestEnemy(Player* p, float reach) {
    Actor* best = nullptr;
    float bestDist = reach * BodyUnit();
    for (int cat : { (int)ACTORCAT_ENEMY, (int)ACTORCAT_BOSS }) {
        for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            const float d = Math_Vec3f_DistXYZ(&a->world.pos, &p->actor.world.pos);
            if (a->update != nullptr && d < bestDist) {
                best = a;
                bestDist = d;
            }
        }
    }
    return best;
}

// How far around from where he looks something is: 0 in front, 180 behind, negative to his right.
float Bearing(Player* p, Actor* a) {
    float d = atan2f(a->world.pos.x - p->actor.world.pos.x, a->world.pos.z - p->actor.world.pos.z) * (180.0f / 3.14159265f) - sYaw;
    return d - 360.0f * floorf((d + 180.0f) / 360.0f);
}

bool TryRoll(Player* p) {
    if (sMoveF == 0 && sMoveR == 0) {
        return false;
    }
    const float f = sMoveF, r = f != 0 ? 0.0f : sMoveR;
    const Vec3f dir = Toward(f, r);
    Vec3f n;
    // Without a fight on, he only rolls where there is room for it.
    if (Wall(p, dir.x, dir.z, 60.0f, &n) && NearestEnemy(p, 600.0f) == nullptr) {
        return false;
    }
    if (!StartAct(p, ROLL, f > 0 ? "BOTH_ROLL_F" : f < 0 ? "BOTH_ROLL_B" : r > 0 ? "BOTH_ROLL_R" : "BOTH_ROLL_L")) {
        return false;
    }
    sActF = f;
    sActR = r;
    return true;
}

// The special attacks, each on the same keys as in Jedi Academy.
bool TrySpecial(Player* p, bool attack, bool alt, bool crouch, bool jump, bool ground) {
    const bool early = sPhase == WINDUP; // the keys rarely land on exactly the same tick
    const bool justThrown = sThrow == AWAY && sThrowTicks <= 3;
    if (!attack || !sLit || (sAct != NO_ACT && sAct != FLIP) || !(sPhase == READY || sPhase == PARRY || early) ||
        (sThrow != HELD && !justThrown)) {
        return false;
    }
    const bool fast = sType == SINGLE && sStyle == 1, medium = sType == SINGLE && sStyle == 2;
    if (alt && ground && !crouch && !jump && sMoveF >= 0 && sMoveR == 0) { // both buttons: the style's showpiece
        static const char* const kSingle[] = { "", "BOTH_A1_SPECIAL", "BOTH_A2_SPECIAL", "BOTH_A3_SPECIAL" };
        if (justThrown) { // both buttons were meant; the throw never happened
            sThrow = HELD;
            sForce = std::min(sForceMax, sForce + 10.0f);
        }
        if (!SpendForce(50.0f, 50.0f)) {
            return false;
        }
        return StartAct(p, ATTACK, sType == DUAL ? "BOTH_A6_SABERPROTECT" : sType == STAFF ? "BOTH_A7_SOULCAL" : kSingle[sStyle]);
    }
    if (justThrown) {
        return false;
    }
    if (jump && sMoveR != 0) { // cartwheel, aerial or butterfly
        const bool right = sMoveR > 0;
        const float side = right ? 190.0f : -190.0f;
        if (sType == STAFF) {
            Push(0.0f, side);
            return StartAct(p, ATTACK, right ? "BOTH_BUTTERFLY_RIGHT" : "BOTH_BUTTERFLY_LEFT");
        }
        Launch(p, 225.0f);
        Push(0.0f, side);
        return StartAct(p, ATTACK, right ? "BOTH_ARIAL_RIGHT" : "BOTH_CARTWHEEL_LEFT");
    }
    if (jump && sMoveF > 0 && !fast) {
        if (sType == STAFF) {
            return StartAct(p, ATTACK, Rand_ZeroOne() < 0.5f ? "BOTH_BUTTERFLY_FL1" : "BOTH_BUTTERFLY_FR1");
        }
        if (sType == DUAL) {
            return StartAct(p, ATTACK, "BOTH_JUMPATTACK6");
        }
        Launch(p, medium ? 250.0f : 180.0f);
        Push(medium ? 150.0f : 200.0f, 0.0f);
        sSlowFall = true;
        return StartAct(p, ATTACK, !medium ? "BOTH_FORCELEAP2_T__B_"
                                   : Rand_ZeroOne() < 0.5f ? "BOTH_JUMPFLIPSTABDOWN"
                                                           : "BOTH_JUMPFLIPSLASHDOWN1");
    }
    if (jump && sMoveF < 0 && sType == STAFF) {
        return StartAct(p, ATTACK, "BOTH_JUMPATTACK7");
    }
    if (!ground || jump) {
        return false;
    }
    if (crouch && sMoveF > 0 && sMoveR == 0 && (fast || sType != SINGLE)) {
        if (sType != SINGLE) {
            return StartAct(p, ATTACK, sType == DUAL ? "BOTH_SPINATTACK6" : "BOTH_SPINATTACK7");
        }
        Launch(p, 50.0f);
        Push(150.0f, 0.0f);
        return StartAct(p, ATTACK, "BOTH_LUNGE2_B__T_");
    }
    if (sMoveF < 0 && sMoveR == 0) { // somebody behind him gets it without his turning around
        Actor* enemy = NearestEnemy(p, 128.0f);
        const float behind = enemy != nullptr ? fabsf(Bearing(p, enemy)) : 0.0f;
        if ((fast || sType == STAFF) && behind > 138.0f && !crouch) {
            return StartAct(p, ATTACK, "BOTH_A2_STABBACK1");
        }
        if (!fast && sType != STAFF && behind > 90.0f) {
            return StartAct(p, ATTACK, crouch ? "BOTH_CROUCHATTACKBACK1" : "BOTH_ATTACK_BACK");
        }
    }
    return false;
}

void TryKick(Player* p, bool ground, bool jump) {
    const float height = (p->actor.world.pos.y - p->actor.floorHeight) / BodyUnit();
    bool air = !ground || jump;
    if (!ground && height <= 64.0f) {
        if (p->actor.velocity.y >= 0.0f) {
            return; // too low for one in the air, too high for one on the ground
        }
        air = false;
    }
    std::string name;
    if (sMoveR != 0) {
        name = sMoveR > 0 ? "R" : "L";
    } else if (sMoveF != 0) {
        name = sMoveF > 0 ? "F" : "B";
    } else if (Actor* enemy = NearestEnemy(p, 110.0f)) { // no direction held: he picks whoever is closest
        const float at = Bearing(p, enemy);
        int front = 0, back = 0, sides = 0;
        for (Actor* a = gPlayState->actorCtx.actorLists[ACTORCAT_ENEMY].head; a != nullptr; a = a->next) {
            if (Math_Vec3f_DistXYZ(&a->world.pos, &p->actor.world.pos) < 110.0f * BodyUnit()) {
                const float b = fabsf(Bearing(p, a));
                (b < 45.0f ? front : b > 135.0f ? back : sides)++;
            }
        }
        name = front + back + sides > 2 ? "S"
               : front && back          ? "BF"
               : sides > 1              ? "RL"
               : fabsf(at) < 45.0f      ? "F"
               : fabsf(at) > 135.0f     ? "B"
               : at < 0.0f              ? "R"
                                        : "L";
    } else {
        name = "F";
    }
    const bool single = name.size() == 1 && name != "S";
    if (jump && ground && single) {
        Launch(p, 225.0f);
    }
    StartAct(p, KICK, "BOTH_A7_KICK_" + name + (air && single ? "_AIR" : ""));
}

// Leaping beside or at a wall. Returns false when there is none, so it becomes an ordinary jump.
bool TryWallJump(Player* p) {
    const float speed = sqrtf(sVelX * sVelX + sVelZ * sVelZ);
    Vec3f n;
    auto faces = [&](const Vec3f& dir) { return -(n.x * dir.x + n.z * dir.z) > 0.7f; };
    if (sMoveR != 0 && sMoveF >= 0) {
        const Vec3f dir = Toward(0.0f, sMoveR);
        if (!Wall(p, dir.x, dir.z, 16.0f, &n) || !faces(dir)) {
            return false;
        }
        const bool right = sMoveR > 0;
        if (sMoveF > 0) {
            if (n.y < 0.0f || n.y > 0.4f) {
                return false;
            }
            Launch(p, 295.0f);
            sSlowFall = true;
            return StartAct(p, WALL_RUN, right ? "BOTH_WALL_RUN_RIGHT" : "BOTH_WALL_RUN_LEFT");
        }
        Launch(p, 262.0f);
        Push(0.0f, right ? -150.0f : 150.0f);
        sSlowFall = true;
        return StartAct(p, FLIP, right ? "BOTH_WALL_FLIP_RIGHT" : "BOTH_WALL_FLIP_LEFT");
    }
    if (sMoveF > 0 && speed > 200.0f) { // straight up it
        const Vec3f dir = Toward(1.0f, 0.0f);
        if (Wall(p, dir.x, dir.z, 32.0f, &n) && faces(dir) && n.y >= 0.0f && n.y <= 0.4f) {
            Launch(p, 295.0f);
            sSlowFall = true;
            return StartAct(p, WALL_UP, "BOTH_FORCEWALLRUNFLIP_START");
        }
        return false;
    }
    if (sMoveF < 0) { // jumping backward is always a backflip
        static const char* const kBack[] = { "BOTH_FLIP_BACK1", "BOTH_FLIP_BACK2", "BOTH_FLIP_BACK3" };
        Launch(p, 225.0f);
        Push(-150.0f, 0.0f);
        sSlowFall = true;
        return StartAct(p, FLIP, kBack[(int)(Rand_ZeroOne() * 2.99f)]);
    }
    return false;
}

// Keeps him on the wall he is running along, up, or holding. Returns true while the wall decides his speed.
bool FollowWall(Player* p, bool jumpPressed) {
    const float up = 30.0f / BodyScale();
    Vec3f n = { 0, 0, 0 };
    float vy = p->actor.velocity.y * up;
    if (sAct == WALL_RUN) {
        const bool right = sActName == "BOTH_WALL_RUN_RIGHT";
        const Vec3f side = Toward(0.0f, right ? 1.0f : -1.0f);
        const bool wall = Wall(p, side.x, side.z, 60.0f, &n) && n.y >= 0.0f && n.y <= 0.4f;
        if (wall && jumpPressed && Left() > 400.0f && Elapsed() > 400.0f) { // kick off
            const Vec3f v = Toward(0.0f, right ? -150.0f : 150.0f);
            sVelX = sVelX * 0.5f + v.x;
            sVelZ = sVelZ * 0.5f + v.z;
            StartAct(p, FLIP, right ? "BOTH_WALL_RUN_RIGHT_FLIP" : "BOTH_WALL_RUN_LEFT_FLIP");
            return true;
        }
        if (Left() <= 500.0f) {
            return true;
        }
        if (!wall) {
            StartAct(p, FLIP, right ? "BOTH_WALL_RUN_RIGHT_STOP" : "BOTH_WALL_RUN_LEFT_STOP");
            return true;
        }
        sYaw = (right ? atan2f(-n.z, n.x) : atan2f(n.z, -n.x)) * (180.0f / 3.14159265f);
        const Vec3f fwd = Toward(sMoveF < 0 ? 100.0f : sMoveF > 0 ? 250.0f : 175.0f, 0.0f);
        sVelX = fwd.x - n.x * 128.0f;
        sVelZ = fwd.z - n.z * 128.0f;
        p->actor.velocity.y = std::min(vy, 295.0f) / up;
        return true;
    }
    if (sAct == WALL_UP) {
        const Vec3f fwd = Toward(1.0f, 0.0f);
        const bool wall = Wall(p, fwd.x, fwd.z, 45.0f, &n, 10.0f) && n.y >= 0.0f && n.y <= 0.4f;
        if (!wall && Elapsed() > 100.0f) { // over the top
            Push(100.0f, 0.0f);
            p->actor.velocity.y = (std::max(vy, 0.0f) * 0.5f + 200.0f) / up;
            StartAct(p, FLIP, "BOTH_FORCEWALLRUNFLIP_ALT");
            return true;
        }
        if (Left() <= 100.0f || sMoveF <= 0 || (p->actor.bgCheckFlags & 0x10) || (jumpPressed && Elapsed() > 250.0f)) {
            Push(-150.0f, 0.0f);
            p->actor.velocity.y = 200.0f / up;
            StartAct(p, FLIP, "BOTH_FORCEWALLRUNFLIP_END");
            return true;
        }
        if (wall) {
            sYaw = atan2f(-n.x, -n.z) * (180.0f / 3.14159265f);
            sVelX = -n.x * 128.0f;
            sVelZ = -n.z * 128.0f;
        }
        if (Left() > 200.0f) {
            p->actor.velocity.y = 300.0f / up;
        }
        return true;
    }
    if (sAct == WALL_GRAB) {
        const Vec3f dir = Toward(sActF, sActF != 0 ? 0.0f : sActR);
        if (Left() > 100.0f && Wall(p, dir.x, dir.z, 60.0f, &n)) {
            sVelX = -n.x * 128.0f;
            sVelZ = -n.z * 128.0f;
            p->actor.velocity.y = 0.0f;
        } else { // spring off
            sVelX = dir.x * -200.0f;
            sVelZ = dir.z * -200.0f;
            Launch(p, 336.0f);
            PlaySound("force/jump", BODY);
            sForced = sJumpHeld = true;
            EndAct();
        }
        return true;
    }
    return false;
}

// What a whole-body move does to his travel, in place of the movement keys.
void Steer(Player* p, float& f, float& r, float& wish, bool ground) {
    const float at = Elapsed(), left = Left();
    const std::string& n = sActName;
    auto go = [&](float forward, float right, float speed) {
        f = forward;
        r = right;
        wish = speed;
    };
    auto hop = [&](bool now) {
        if (now && ground && !sAir) {
            Launch(p, 250.0f);
        }
    };
    if (sAct == ROLL) {
        go(sActF, sActR, 200.0f);
    } else if (sAct == KICK) {
        go(0, 0, 0);
    } else if (sAct == ATTACK && !ArmsOnlyName(n)) {
        go(0, 0, 0);
        if (n == "BOTH_JUMPFLIPSTABDOWN" || n == "BOTH_JUMPFLIPSLASHDOWN1") { // turns to land facing his target
            sYaw = sActYaw + 180.0f * std::clamp((at - 300.0f) / 1100.0f, 0.0f, 1.0f);
        } else if (n == "BOTH_JUMPATTACK6") {
            if (left >= 100.0f && at >= 250.0f) {
                go(1, 0, 250.0f);
            }
            hop((left >= 900.0f && at >= 950.0f) || (left >= 1600.0f && at >= 400.0f));
        } else if (n == "BOTH_BUTTERFLY_FL1" || n == "BOTH_BUTTERFLY_FR1") {
            if (left >= 100.0f && at >= 250.0f) {
                go(1, 0, 250.0f);
            }
            hop(left >= 1700.0f && left < 1800.0f);
        } else if (n == "BOTH_BUTTERFLY_LEFT" || n == "BOTH_BUTTERFLY_RIGHT") {
            if (left > 450.0f) {
                go(0, n == "BOTH_BUTTERFLY_RIGHT" ? 1.0f : -1.0f, 250.0f);
            }
            hop(left >= 1700.0f && left < 1800.0f);
        } else if (n == "BOTH_ARIAL_RIGHT" || n == "BOTH_CARTWHEEL_LEFT") {
            if (left > 100.0f) {
                go(0, n == "BOTH_ARIAL_RIGHT" ? 1.0f : -1.0f, 250.0f);
            }
        } else if (n == "BOTH_JUMPATTACK7") {
            if (left > 800.0f && at >= 400.0f && ground && !sAir) {
                Launch(p, 180.0f);
                Push(-100.0f, 0.0f);
                sSlowFall = true;
            }
        } else if (n == "BOTH_A7_SOULCAL") {
            if (left >= 2750.0f) {
                go(1, 0, 125.0f);
            }
            hop(left >= 2650.0f && left < 2850.0f);
        } else if (n == "BOTH_A2_SPECIAL") {
            if (left > 200.0f && (at < 750.0f || (at >= 1650.0f && at < 2400.0f))) {
                go(1, 0, 100.0f);
            }
        } else if (n == "BOTH_A3_SPECIAL") {
            if (at >= 350.0f && at < 1500.0f) {
                go(1, 0, 100.0f);
            }
        }
    }
}

// Jedi Academy's swimming: he goes where he looks, Space rises, C sinks, and he drifts down when left alone.
void Swim(Player* p, float depth, float yaw, float pitch, bool rise, bool sink) {
    const float up = 30.0f / BodyScale(), out = 64.0f - depth; // how far the top of his head is above the surface
    float vy = p->actor.velocity.y * up;
    float x = sinf(yaw) * cosf(pitch) * sMoveF - cosf(yaw) * sMoveR, z = cosf(yaw) * cosf(pitch) * sMoveF + sinf(yaw) * sMoveR;
    float y = -sinf(pitch) * sMoveF + (float)rise - (float)sink;
    const float len = sqrtf(x * x + y * y + z * z);
    if (len > 0.0f) {
        const float s = 250.0f / len;
        x *= s, y *= s, z *= s;
        if (out >= 12.0f) {
            y = std::min(y - 120.0f, 0.0f);
        } else if (out >= 0.0f) {
            y = std::min(y - 60.0f, 30.0f);
        }
    } else {
        y = -60.0f;
    }
    const float wish = sqrtf(x * x + y * y + z * z), capped = std::min(wish, 125.0f);
    constexpr int steps = 4;
    constexpr float dt = kTick / steps;
    for (int i = 0; i < steps; i++) {
        const float keep = std::max(0.0f, 1.0f - (out < 4.0f ? 3.0f : 2.0f) * dt);
        sVelX *= keep, vy *= keep, sVelZ *= keep;
        if (wish > 0.0f) {
            const float add = capped - (sVelX * x + vy * y + sVelZ * z) / wish;
            if (add > 0.0f) {
                const float gain = std::min(add, 4.0f * dt * capped) / wish;
                sVelX += x * gain, vy += y * gain, sVelZ += z * gain;
            }
        }
    }
    p->actor.velocity.y = vy / up;
    p->actor.gravity = 0.0f;
    p->actor.minVelocityY = -30.0f;
    p->fallStartHeight = (s16)p->actor.world.pos.y;
    if (out > 0.0f) {
        p->stateFlags2 &= ~PLAYER_STATE2_UNDERWATER;
    }
}

// Academy single-player showPowers order, omitting Absorb and Drain. Level 0 means unlearned.
enum Power {
    POWER_HEAL,
    POWER_PROTECT,
    POWER_MIND,
    POWER_SPEED,
    POWER_PUSH,
    POWER_PULL,
    POWER_SENSE,
    POWER_LIGHTNING,
    POWER_RAGE,
    POWER_GRIP,
    POWER_MAX
};
const char* const kPowerId[] = { "heal", "protect", "mind",      "speed", "push",
                                 "pull", "sense",   "lightning", "rage",  "grip" };
int sPower = POWER_PUSH; // the one the use key sets off
int sPowerShow = 0;      // ticks the selection bar stays up

int PowerLevel(int power) {
    static const char* const kLevel[] = {
        CVAR_ENHANCEMENT("JediMode.HealLevel"),      CVAR_ENHANCEMENT("JediMode.ProtectLevel"),
        CVAR_ENHANCEMENT("JediMode.MindTrickLevel"), CVAR_ENHANCEMENT("JediMode.SpeedLevel"),
        CVAR_ENHANCEMENT("JediMode.PushLevel"),      CVAR_ENHANCEMENT("JediMode.PullLevel"),
        CVAR_ENHANCEMENT("JediMode.SenseLevel"),     CVAR_ENHANCEMENT("JediMode.LightningLevel"),
        CVAR_ENHANCEMENT("JediMode.RageLevel"),      CVAR_ENHANCEMENT("JediMode.GripLevel"),
    };
    return std::clamp(CVarGetInteger(kLevel[power], 3), 0, 3);
}

// How good he is with the saber itself. Offense teaches the single blade's styles one at a time; defense decides how often
// a shot is turned aside, how truly it flies back, and how soon he can block again.
int OffenseLevel() {
    return std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.OffenseLevel"), 3), 1, 3);
}

int DefenseLevel() {
    return std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.DefenseLevel"), 3), 0, 3);
}

bool KnowsStyle(int style) {
    return style == 2 || OffenseLevel() >= (style == 1 ? 2 : 3);
}

int sGuardWait = 0; // ticks before he can block again
Actor* sGuarded = nullptr;
std::unordered_map<Actor*, bool> sShots; // shots coming at him, and whether each will slip past his guard
std::unordered_map<Actor*, std::pair<s16, int>> sMostHealth;

void PickPower(int step) {
    sPowerShow = 28;
    for (int i = 0; i < POWER_MAX; i++) {
        sPower = (sPower + step + POWER_MAX) % POWER_MAX;
        if (PowerLevel(sPower) > 0) {
            PlaySound("interface/sub_select");
            return;
        }
    }
}

// Force Speed slows everything but Link. The world only takes a step on some ticks; in between, the actors it skips keep
// the colliders and hits they had, and the picture glides from their last step to this one.
constexpr float kSpeedScale[] = { 1.0f, 0.75f, 0.5f, 0.25f };
bool sSpeed = false;
float sSpeedScale = 1.0f;
float sSpeedAge = 0.0f, sSpeedLength = 0.0f; // milliseconds of the slowed world's time
float sScale = 1.0f;                         // how fast the world runs beside him
bool sSlowing = false, sWorldRuns = true;
float sWorldAt = 1.0f; // how much of the world's current step has been shown by the end of this tick
std::vector<Collider*> sLastAC, sLastOC;
std::unordered_map<Actor*, CollisionCheckInfo> sKeptHits;
std::unordered_set<const void*> sSlowed;

void StopSpeed() {
    sSpeed = false;
}

void ForceSpeed() {
    if (sSpeed) {
        if (sSpeedAge > 1500.0f) {
            StopSpeed();
        }
        return;
    }
    const int level = PowerLevel(POWER_SPEED);
    if (level == 0 || !SpendForce(50.0f, 50.0f)) {
        return;
    }
    sSpeed = true;
    sSpeedAge = 0.0f;
    sSpeedScale = kSpeedScale[level];
    sSpeedLength = 10000.0f * sSpeedScale; // always ten of his own seconds
    PlaySound("force/speed");
}

// The view closes in and widens while it lasts.
// Force Sense shows living things, and whatever is hidden or not really there, through walls and in color.
bool sSense = false;
float sSenseAge = 0.0f, sSenseLength = 0.0f, sSenseStop = 0.0f;
float sSenseNextDrain = 0.0f, sSenseDrain = 0.0f;

void ForceSense() {
    static const float kLength[] = { 0.0f, 5000.0f, 10000.0f, 20000.0f };
    if (sSense) {
        if (sSenseAge > sSenseStop) {
            sSense = false;
        }
        return;
    }
    const int level = PowerLevel(POWER_SENSE);
    const float cost = level == 1 ? 20.0f : 10.0f;
    if (level == 0 || !SpendForce(cost, cost)) {
        return;
    }
    sSense = sForce > 0.0f;
    sSenseNextDrain = 1000.0f;
    sSenseDrain = level == 3 ? 1.0f : 2.0f;
    sSenseAge = 0.0f;
    sSenseLength = kLength[level];
    sSenseStop = sSpeed || sRage.level ? 500.0f : 1500.0f;
    PlaySound("force/see");
}

float SpeedView() {
    if (!sSpeed) {
        return 0.0f;
    }
    const float left = sSpeedLength - sSpeedAge;
    const float ease = left < 500.0f ? left / 500.0f : sSpeedAge < 1000.0f ? sSpeedAge / 1000.0f : 1.0f;
    return std::clamp(ease, 0.0f, 1.0f) * (sScale > 0.6f ? 0.5f : sScale > 0.3f ? 0.75f : 1.0f);
}

void UpdateSpeed() {
    if (sSpeed && (sSpeedAge += 50.0f * std::min(sSpeedScale, sSlowing ? sScale : 1.0f)) >= sSpeedLength) {
        StopSpeed();
    }
    if (sSense) {
        sSenseAge += 50.0f * (sSlowing ? sScale : 1.0f);
        if (sSenseAge >= sSenseNextDrain) {
            SpendForce(sSenseDrain, 0.0f);
            sSenseNextDrain += 1000.0f;
        }
        sSense = sForce > 0.0f && sSenseAge < sSenseLength;
    }
    if (sSense) {
        KeepLoop(SENSING, "force/seeloop", 1.0f, 1.0f);
        for (int cat : { (int)ACTORCAT_ENEMY, (int)ACTORCAT_BOSS }) { // a full bar is the most it has been seen to have
            for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
                auto& most = sMostHealth[a];
                most = { a->id, most.first == a->id ? std::max(most.second, (int)a->colChkInfo.health) : (int)a->colChkInfo.health };
            }
        }
    }
    if (sSpeed) {
        KeepLoop(RUSH, "force/speedloop", 1.0f, 1.0f);
    }
}

// Leaves a skipped actor open to being hit, and saves any hit it has not had the chance to answer.
void HoldActor(Actor* a, bool moved) {
    CollisionCheckContext& c = gPlayState->colChkCtx;
    if (a->colChkInfo.damage != 0 || a->colChkInfo.damageEffect != 0) {
        sKeptHits[a] = a->colChkInfo;
    }
    for (Collider* o : sLastAC) {
        if (o->actor != a || (o->acFlags & AC_HIT) || c.colACCount >= COLLISION_CHECK_AC_MAX) {
            continue;
        }
        if (moved && o->shape == COLSHAPE_CYLINDER) {
            Collider_UpdateCylinder(a, (ColliderCylinder*)o);
        }
        c.colAC[c.colACCount++] = o;
    }
    for (Collider* o : sLastOC) {
        if (o->actor == a && c.colOCCount < COLLISION_CHECK_OC_MAX) {
            c.colOC[c.colOCCount++] = o;
        }
    }
}

void AnswerHits(Actor* a) {
    auto it = sKeptHits.find(a);
    if (it == sKeptHits.end()) {
        return;
    }
    if (a->colChkInfo.damage == 0 && a->colChkInfo.damageEffect == 0) {
        a->colChkInfo.damage = it->second.damage;
        a->colChkInfo.damageEffect = it->second.damageEffect;
        a->colChkInfo.atHitEffect = it->second.atHitEffect;
        a->colChkInfo.acHitEffect = it->second.acHitEffect;
    }
    sKeptHits.erase(it);
}

// What the Force can take hold of. Anything huge, rooted or fixed to a wall resists, as Academy's biggest enemies do.
enum Grasp { NOTHING, LIVING, SPIDER, ROLLER, TOY, PICKUP, BOMB, SHOT, BUTTON };
Grasp GraspOf(const Actor* a) {
    if (a->update == nullptr || a->init != nullptr) {
        return NOTHING;
    }
    if (a->category == ACTORCAT_ENEMY) {
        switch (a->id) {
            case ACTOR_EN_DODONGO:
            case ACTOR_EN_PEEHAT:
            case ACTOR_EN_DEKUBABA:
            case ACTOR_EN_KAREBABA:
            case ACTOR_EN_DEKUNUTS:
            case ACTOR_EN_HINTNUTS:
            case ACTOR_EN_SHOPNUTS:
            case ACTOR_EN_DNS:
            case ACTOR_EN_VM:
            case ACTOR_EN_WALLMAS:
            case ACTOR_EN_SW:
            case ACTOR_EN_FD:
            case ACTOR_EN_FW:
            case ACTOR_EN_DH:
            case ACTOR_EN_DHA:
            case ACTOR_EN_BIGOKUTA:
            case ACTOR_EN_RR:
            case ACTOR_EN_BA:
            case ACTOR_EN_BX:
            case ACTOR_EN_FZ:
            case ACTOR_EN_TP:
            case ACTOR_EN_PO_SISTERS:
            case ACTOR_EN_ENCOUNT1:
            case ACTOR_EN_ENCOUNT2:
            case ACTOR_EN_CLEAR_TAG:
            case ACTOR_EN_ANUBICE_TAG:
            case ACTOR_EN_YUKABYUN:
                return NOTHING;
            case ACTOR_EN_ST: // too big to throw, but it hangs by a thread
                return a->draw != nullptr && ((const EnSt*)a)->deathTimer == 0 && a->colChkInfo.health != 0 ? SPIDER : NOTHING;
            case ACTOR_EN_OKUTA: // its rocks count as enemies too
                return a->params == 0x10 ? SHOT : NOTHING;
            default:
                return a->draw != nullptr ? LIVING : NOTHING;
        }
    }
    switch (a->id) {
        case ACTOR_OBJ_TSUBO:
        case ACTOR_OBJ_KIBAKO:
            return TOY;
        case ACTOR_EN_ISHI:
            return (a->params & 1) == 0 ? TOY : NOTHING; // not the big silver ones
        case ACTOR_EN_ITEM00:
        case ACTOR_EN_SI:
            return PICKUP;
        case ACTOR_EN_BOM:
            return a->params == BOMB_BODY ? BOMB : NOTHING;
        case ACTOR_EN_NUTSBALL:
        case ACTOR_EN_OKUTA:
            return a->id == ACTOR_EN_NUTSBALL || a->params == 0x10 ? SHOT : NOTHING;
        case ACTOR_OBJ_SWITCH:
            return BUTTON;
        case ACTOR_EN_GO2: // the two in Goron City that a bomb would stop, for as long as they roll
            return (a->params & 0x1F) <= GORON_CITY_LINK && (((const EnGo2*)a)->collider.info.bumperFlags & BUMP_ON) ? ROLLER : NOTHING;
        default:
            return NOTHING;
    }
}

Actor* sStopRolling = nullptr;
Actor* sSmashed = nullptr; // something breakable that a blade ran into

// What a bomb blows up, a saber cuts through. The rest is left out: things a bomb only sets off, and whatever takes a hammer.
bool Breaks(const Actor* a) {
    switch (a->id) {
        case ACTOR_BG_BOMBWALL:
        case ACTOR_BG_BREAKWALL:
        case ACTOR_BG_HAKA_TUBO:
        case ACTOR_BG_HAKA_ZOU:
        case ACTOR_BG_HIDAN_KOWARERUKABE:
        case ACTOR_BG_JYA_BOMBCHUIWA:
        case ACTOR_BG_JYA_BOMBIWA:
        case ACTOR_BG_MIZU_BWALL:
        case ACTOR_BG_SPOT08_BAKUDANKABE:
        case ACTOR_BG_SPOT11_BAKUDANKABE:
        case ACTOR_BG_SPOT16_BOMBSTONE:
        case ACTOR_BG_SPOT17_BAKUDANKABE:
        case ACTOR_DEMO_GJ:
        case ACTOR_DOOR_ANA:
        case ACTOR_DOOR_KILLER:
        case ACTOR_EN_GO2:
        case ACTOR_OBJ_KIBAKO2:
            return true;
        default:
            return false;
    }
}

// The hit shapes of some of these lie behind or beside the wall that stops the blade.
void Smash(Actor* a, Player* p) {
    sSmashed = a;
    for (Collider* c : sLastAC) {
        if (c->actor == a) {
            c->acFlags |= AC_HIT;
            c->ac = &p->actor;
        }
    }
}

Vec3f Middle(const Actor* a) {
    if (a->id == ACTOR_EN_HEISHI1) { // The courtyard guards never set a lock-on focus.
        return { a->world.pos.x, a->world.pos.y + 45.0f, a->world.pos.z };
    }
    if (GraspOf(a) == ROLLER) { // curled up, its head is no guide
        return { a->world.pos.x, a->world.pos.y + (float)((const EnGo2*)a)->collider.dim.radius * 0.7f, a->world.pos.z };
    }
    if (a->category == ACTORCAT_ENEMY || a->category == ACTORCAT_BOSS || a->category == ACTORCAT_NPC) {
        return a->focus.pos;
    }
    return { a->world.pos.x, a->world.pos.y + 12.0f, a->world.pos.z };
}

Vec3f Eyes(Player* p) {
    return { p->actor.world.pos.x, p->actor.world.pos.y + (sCrouch ? 36.0f : 60.0f) * BodyUnit(), p->actor.world.pos.z };
}

Vec3f Looking() {
    const float yaw = sYaw * (3.14159265f / 180.0f), pitch = sFixed ? 0.0f : sPitch * (3.14159265f / 180.0f);
    return { sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch) };
}

// The first thing along a line from his eyes. Reach comes back as how far that line got.
Actor* Ahead(Player* p, float& reach) {
    const Vec3f from = Eyes(p), dir = Looking();
    Vec3f a = from, b = { from.x + dir.x * reach, from.y + dir.y * reach, from.z + dir.z * reach }, hit;
    CollisionPoly* poly = nullptr;
    s32 bgId = 0;
    if (BgCheck_EntityLineTest1(&gPlayState->colCtx, &a, &b, &hit, &poly, true, true, true, true, &bgId)) {
        reach = Math_Vec3f_DistXYZ(&a, &hit);
    }
    Actor* best = nullptr;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        const bool body = cat == ACTORCAT_ENEMY || cat == ACTORCAT_BOSS || cat == ACTORCAT_NPC;
        for (Actor* o = gPlayState->actorCtx.actorLists[cat].head; o != nullptr; o = o->next) {
            if (o->update == nullptr || (body ? o->draw == nullptr : GraspOf(o) == NOTHING)) {
                continue;
            }
            const Vec3f m = Middle(o), d = { m.x - from.x, m.y - from.y, m.z - from.z };
            const float round = GraspOf(o) == ROLLER ? (float)((EnGo2*)o)->collider.dim.radius : 0.0f;
            const float along = d.x * dir.x + d.y * dir.y + d.z * dir.z;
            // Something small may rest against, or be part of, the very surface the line ran into.
            if (along < 0.0f || along > reach + (body || best != nullptr ? 0.0f : o->id == ACTOR_OBJ_SWITCH ? 45.0f : 25.0f)) {
                continue;
            }
            const float x = d.x - dir.x * along, y = d.y - dir.y * along, z = d.z - dir.z * along;
            if (round > 0.0f ? x * x + y * y + z * z < round * round : body ? x * x + z * z < 20.0f * 20.0f && y < 45.0f && y > -20.0f : x * x + y * y + z * z < 22.0f * 22.0f) {
                reach = along;
                best = o;
            }
        }
    }
    return best;
}

// Things in the middle of being thrown. Their own code waits while they fly, fall and get back up.
struct Thrown {
    Actor* actor = nullptr;
    Vec3f vel; // Academy units a second
    Grasp kind;
    bool flier;
    bool fromGrip = false;
    int age, down;
    float radius;
    SkelAnime* skeleton; // its own way of falling over, if it has one
    AnimationHeader* fall;
    Vec3s pose[64]; // how it stood before
    int contact;    // first grounded tick after Grip
    u32 culling;
    ColliderCylinder hit;
    bool ready = false;
};
Thrown sThrown[24];
Actor* sSwitch = nullptr; // one to set off this tick

Thrown* FindThrown(const Actor* a) {
    for (Thrown& t : sThrown) {
        if (t.actor == a) {
            return &t;
        }
    }
    return nullptr;
}

void PushFx(const Vec3f& at) {
    const float yaw = sYaw * (3.14159265f / 180.0f);
    for (float side : { 55.0f, -55.0f }) {
        Emit(PUFF, "fx_push", at, { cosf(yaw) * side, 0.0f, -sinf(yaw) * side }, 0.0f, 0.0f, { 8, 8 }, { 10, 10 }, { 0, 0 }, { 0, 0 },
             { 0.4f, 0.4f }, 0.0f, { 150, 150 });
    }
}

void LetGo(Thrown& t) {
    Actor* a = t.actor;
    a->flags = (a->flags & ~ACTOR_FLAG_UPDATE_CULLING_DISABLED) | t.culling;
    a->velocity = { 0.0f, 0.0f, 0.0f };
    if (!t.fromGrip) {
        a->speedXZ = 0.0f;
    }
    t.actor = nullptr;
    t.fromGrip = false;
}

// The falls the game made for them, played forward to go down and backward to get up again.
void FindFall(Thrown& t, bool backward) {
    Actor* a = t.actor;
    t.skeleton = nullptr;
    auto use = [&](SkelAnime& skeleton, const char* fall) {
        if (skeleton.limbCount <= 60 && skeleton.jointTable != nullptr) {
            t.skeleton = &skeleton;
            t.fall = (AnimationHeader*)fall;
            std::copy(skeleton.jointTable, skeleton.jointTable + skeleton.limbCount, t.pose);
        }
    };
    switch (a->id) {
        case ACTOR_EN_WF:
            use(((EnWf*)a)->skelAnime, gWolfosRearingUpFallingOverAnim);
            break;
        case ACTOR_EN_TEST:
            use(((EnTest*)a)->skelAnime, backward ? gStalfosFallOverBackwardsAnim : gStalfosFallOverForwardsAnim);
            break;
        case ACTOR_EN_MB:
            use(((EnMb*)a)->skelAnime, a->params == 0 /* carries a club */ ? gEnMbClubFallOnItsBackAnim : gEnMbSpearFallOnItsBackAnim);
            break;
        case ACTOR_EN_ZF:
            use(((EnZf*)a)->skelAnime, gZfKnockedBackAnim);
            break;
        case ACTOR_EN_RD:
            use(((EnRd*)a)->skelAnime, gGibdoRedeadDeathAnim);
            break;
        default:
            break;
    }
}

constexpr int kFallTicks = 25, kRiseTicks = 31; // as long as Academy's own fall and getting up

void PoseThrown(Thrown& t) {
    if (t.skeleton == nullptr) {
        return;
    }
    const int last = Animation_GetLastFrame(t.fall), left = t.down - t.age, limbs = t.skeleton->limbCount;
    const float down = std::min(1.0f, (float)t.age / (float)std::min(last, kFallTicks));
    const float up = std::clamp((float)left / (float)kRiseTicks, 0.0f, 1.0f);
    SkelAnime_GetFrameData(t.fall, (s32)((float)last * std::min(down, up)), limbs, t.skeleton->jointTable);
    // Eased out of the pose it was in, and back into it at the end.
    const float stand = std::max(1.0f - (float)t.age / 4.0f, 1.0f - (float)left / 6.0f);
    if (stand > 0.0f) {
        SkelAnime_InterpFrameTable(limbs, t.skeleton->jointTable, t.skeleton->jointTable, t.pose, std::min(1.0f, stand));
    }
}

struct GripLanding {
    const char* animation;
    int touch, crouch, finish, bendTicks, riseTicks;
};

GripLanding GripLandingFor(s16 id) {
    switch (id) {
        case ACTOR_EN_GELDB:
            return { gGerudoRedJumpAnim, 0, 3, 16, 3, 12 };
        case ACTOR_EN_ZF:
            return { gZfLandingAnim, 0, 5, 20, 4, 11 };
        case ACTOR_EN_TEST:
            return { gStalfosLandFromLeapAnim, 0, 3, 11, 3, 9 };
        case ACTOR_EN_WF:
            return { gWolfosBackflippingAnim, 8, 10, 12, 3, 8 };
        case ACTOR_EN_RD:
            return { gGibdoRedeadStandUpAnim, 31, 11, 32, 5, 18 };
        case ACTOR_EN_SKB:
            return { gStalchildWalkingAnim, 0, 0, 0, 1, 5 };
        default:
            return {};
    }
}

std::unordered_set<Actor*> sGripCry;

void GripRecoveryCry(Actor* a) {
    if (a->id != ACTOR_EN_ZF || !sGripCry.count(a)) {
        return;
    }
    auto* z = (EnZf*)a;
    // Frame 9 of the first native idle opens the jaw. A dodge or hit can interrupt it.
    if (z->action != ENZF_ACTION_3 || !a->colChkInfo.health || !(a->bgCheckFlags & BGCHECKFLAG_GROUND)) {
        sGripCry.erase(a);
    } else if (z->skelAnime.curFrame >= 9.0f) {
        Audio_PlayActorSound2(a, NA_SE_EN_RIZA_CRY);
        sGripCry.erase(a);
    }
}

void GripLandingSound(Actor* a, int elapsed) {
    // The mixer keeps the pitch and gain pointers after this update.
    static float heavy = 0.91f, soft = 0.64f, light = 1.16f, secondPaw = 0.88f, clack = 0.42f;
    auto play = [a](u16 id, float& pitch, float& gain) {
        Audio_PlaySfxGeneral(id, &a->projectedPos, 4, &pitch, &gain, &gSfxDefaultReverb);
    };
    if (elapsed == 0) {
        switch (a->id) {
            case ACTOR_EN_TEST:
                play(NA_SE_EN_RIZA_DOWN, heavy, gSfxDefaultFreqAndVolScale);
                Audio_PlayActorSound2(a, NA_SE_EN_STAL_WALK);
                break;
            case ACTOR_EN_SKB:
                Audio_PlayActorSound2(a, NA_SE_EN_STALKID_WALK);
                break;
            case ACTOR_EN_WF:
                Audio_PlayActorSound2(a, NA_SE_EN_WOLFOS_WALK);
                break;
            case ACTOR_EN_ZF:
                Audio_PlayActorSound2(a, NA_SE_EN_RIZA_ONGND);
                break;
            case ACTOR_EN_RD:
                play(NA_SE_EN_RIZA_DOWN, light, soft);
                break;
            case ACTOR_EN_GELDB:
                Audio_PlayActorSound2(a, NA_SE_EN_MUSI_LAND);
                break;
        }
    } else if (a->id == ACTOR_EN_WF && elapsed == 2) {
        play(NA_SE_EN_WOLFOS_WALK, secondPaw, secondPaw);
    } else if (a->id == ACTOR_EN_SKB && elapsed == 3) {
        play(NA_SE_EN_STALKID_WALK, light, clack);
    }
}

// Interpolate the root as a position and the limbs as rotations, including the long sword arcs.
void BlendGripDrop(SkelAnime* skel, Vec3s* from, Vec3s* to, float weight) {
    Vec3s* out = skel->jointTable;
    if (weight >= 1.0f) {
        std::copy_n(to, skel->limbCount, out);
        return;
    }
    SkelAnime_InterpFrameTable(1, out, from, to, weight);
    for (int i = 1; i < skel->limbCount; ++i) {
        const s16 a[] = { from[i].x, from[i].y, from[i].z };
        const s16 b[] = { to[i].x, to[i].y, to[i].z };
        const Quat q = Blend(FromEuler(a), FromEuler(b), weight, false);
        // At a vertical pivot the two horizontal angles are no longer independent.
        const float pitch = 2.0f * (q.w * q.y - q.z * q.x);
        if (fabsf(pitch) > 0.999999f) {
            out[i] = { 0, (s16)(pitch > 0 ? 0x4000 : -0x4000),
                       (s16)(int)lroundf(atan2f(q.z, q.w) * (65536.0f / 3.14159265f)) };
        } else {
            out[i] = ToEuler(q);
        }
    }
}

void PoseGripDrop(Thrown& t, bool ground) {
    const auto move = GripLandingFor(t.actor->id);
    if (!move.animation) {
        return;
    }
    SkelAnime* skel = t.skeleton;
    if (ground && !t.contact) {
        t.contact = t.age;
        t.down = std::max(t.down, t.contact + move.bendTicks + move.riseTicks + 1);
    }
    const int elapsed = t.contact ? t.age - t.contact : 0;
    if (ground && t.contact) {
        GripLandingSound(t.actor, elapsed);
    }
    const int rise = std::max(1, t.down - t.contact - move.bendTicks - 1);
    const float bend = std::min(1.0f, (float)elapsed / move.bendTicks);
    const float up = std::clamp((float)(elapsed - move.bendTicks) / rise, 0.0f, 1.0f);
    auto ease = [](float f) { return f * f * (3.0f - 2.0f * f); };
    const float sample = move.touch + (move.crouch - move.touch) * bend + (move.finish - move.crouch) * up;
    auto* anim = (AnimationHeader*)move.animation;
    const int last = Animation_GetLastFrame(anim);
    const int frame = std::min(last, (int)sample);
    Vec3s next[64];
    SkelAnime_GetFrameData(anim, frame, skel->limbCount, skel->jointTable);
    if (frame < last && sample > frame) {
        SkelAnime_GetFrameData(anim, frame + 1, skel->limbCount, next);
        BlendGripDrop(skel, skel->jointTable, next, sample - frame);
    }
    auto* table = skel->jointTable;
    if (t.actor->id == ACTOR_EN_GELDB) {
        // Carry the off-hand sword outside the knee as she settles into her guard.
        SkelAnime_GetFrameData((AnimationHeader*)gGerudoRedNeutralAnim, 0, skel->limbCount, next);
        std::copy(next + GELDB_LIMB_R_UPPER_ARM, next + GELDB_LIMB_L_SWORD + 1, table + GELDB_LIMB_R_UPPER_ARM);
        table[GELDB_LIMB_L_WRIST].x -= (s16)(10012.0f * (1.0f - ease(up)));
    } else if (t.actor->id == ACTOR_EN_WF) {
        // Spread the forepaws on impact so the elbows clear the floor.
        const float brace = std::min(1.0f, 2.0f * bend) * (1.0f - up);
        table[WOLFOS_LIMB_FRONT_RIGHT_UPPER_LEG].z -= (s16)(3800.0f * brace);
        table[WOLFOS_LIMB_FRONT_LEFT_UPPER_LEG].z += (s16)(3800.0f * brace);
    }
    if (t.age < 6) {
        BlendGripDrop(skel, t.pose, skel->jointTable, ease(t.age / 6.0f));
    }
    if (t.actor->id == ACTOR_EN_SKB && t.contact && elapsed < 5) {
        // Leave both feet planted and let just the ribs, skull and upper arms settle.
        static constexpr s16 rattle[] = { 610, -470, 305, -175, 76 };
        const s16 shake = rattle[elapsed];
        table[10].x += shake / 3;
        table[11].y += shake;
        table[13].z += shake;
        table[16].z -= shake;
    }
    if (up > 0.55f) {
        SkelAnime_GetFrameData((AnimationHeader*)skel->animation, 0, skel->limbCount, next);
        BlendGripDrop(skel, skel->jointTable, next, ease((up - 0.55f) / 0.45f));
    }
}

// Lets a thrown thing strike whatever it touches, or, with a bomb's force, break apart itself.
void Strike(Thrown& t, bool shatter) {
    static ColliderCylinderInit sInitHit = {
        { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
        { ELEMTYPE_UNK2, { 0x00000002, 0x00, 0x01 }, { 0x00000000, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NONE, BUMP_NONE, OCELEM_NONE },
        { 12, 24, 0, { 0, 0, 0 } }
    };
    if (!t.ready) {
        Collider_InitCylinder(gPlayState, &t.hit);
        Collider_SetCylinder(gPlayState, &t.hit, &GET_PLAYER(gPlayState)->actor, &sInitHit);
        t.ready = true;
    }
    t.hit.base.actor = &GET_PLAYER(gPlayState)->actor; // a new one in every scene
    t.hit.info.toucher.dmgFlags = shatter ? 0x00000048 : 0x00000002;
    Collider_UpdateCylinder(t.actor, &t.hit);
    CollisionCheck_SetAT(gPlayState, &gPlayState->colChkCtx, &t.hit.base);
}

// One step of flying, sliding, lying there and getting up. False once it is over and its own code may go on.
bool RunThrown(Thrown& t) {
    Actor* a = t.actor;
    for (const Collider* c : sLastAC) {
        if (c->actor == a && (c->acFlags & AC_HIT)) { // hurt while it was down
            LetGo(t);
            return false;
        }
    }
    if (t.kind == SPIDER) { // around on its thread until its soft side faces him, then it swings there for a while
        EnSt* spider = (EnSt*)a;
        const s16 turn = (s16)(a->yawTowardsPlayer + 0x8000 - a->shape.rot.y);
        const int step = std::min(std::abs((int)turn), 0x2000);
        a->shape.rot.y += (s16)(turn < 0 ? -step : step);
        a->world.rot.y = a->shape.rot.y;
        PushFx({ a->world.pos.x + Between(-20.0f, 20.0f), a->world.pos.y + Between(-20.0f, 30.0f), a->world.pos.z + Between(-20.0f, 20.0f) });
        if (++t.age < 5) {
            return true;
        }
        spider->swayTimer = 30;
        spider->rotAwayTimer = 0;
        spider->rotTowardsTimer = 1;
        spider->playSwayFlag = 0;
        t.actor = nullptr;
        return false;
    }
    const bool toy = t.kind == TOY, struck = toy && t.ready && (t.hit.base.atFlags & AT_HIT) != 0;
    t.hit.base.atFlags &= ~AT_HIT;
    if (struck && t.hit.base.at != nullptr && GraspOf(t.hit.base.at) != TOY) { // not when they only knock together
        Strike(t, true);
        LetGo(t);
        return false;
    }
    t.age++;
    bool ground = (a->bgCheckFlags & 1) != 0 && t.vel.y <= 0.0f;
    float speed = sqrtf(t.vel.x * t.vel.x + t.vel.z * t.vel.z);
    if (ground || t.flier) {
        const float keep = speed > 0.0f ? std::max(0.0f, speed - std::max(speed, 100.0f) * 6.0f * kTick) / speed : 0.0f;
        t.vel.x *= keep, t.vel.z *= keep;
        t.vel.y *= t.flier ? keep : 1.0f;
    }
    if (!t.flier) {
        t.vel.y -= 800.0f * kTick;
    }
    const Vec3f was = a->world.pos;
    const float step = kUnit * kTick, fell = t.vel.y;
    a->prevPos = was;
    a->world.pos = { was.x + t.vel.x * step, was.y + t.vel.y * step, was.z + t.vel.z * step };
    a->velocity.y = t.vel.y * step;
    Actor_UpdateBgCheckInfo(gPlayState, a, std::min(20.0f, t.radius), t.radius, t.flier ? 0.0f : 40.0f, 7);
    if (a->floorHeight <= BGCHECK_Y_MIN) { // nothing under there, so it stops at the edge
        a->world.pos = was;
        t.vel.x = t.vel.z = 0.0f;
        t.vel.y = std::min(t.vel.y, 0.0f);
        if (t.age > 40) {
            LetGo(t);
            return false;
        }
    }
    speed = sqrtf(t.vel.x * t.vel.x + t.vel.z * t.vel.z);
    const bool wall = (a->bgCheckFlags & 8) != 0;
    ground = (a->bgCheckFlags & 1) != 0 && t.vel.y <= 0.0f;
    if (toy && ((wall && speed > 250.0f) || (ground && fell < -400.0f))) {
        Strike(t, true);
        LetGo(t);
        return false;
    }
    if (wall) {
        t.vel.x = t.vel.z = 0.0f;
    }
    if (ground) {
        t.vel.y = 0.0f;
    }
    if (t.kind == LIVING) { // it runs into Link instead of through him
        const Vec3f& me = GET_PLAYER(gPlayState)->actor.world.pos;
        const float x = me.x - a->world.pos.x, z = me.z - a->world.pos.z, near_ = t.radius + 14.0f;
        if (x * x + z * z < near_ * near_ && fabsf(me.y - a->world.pos.y) < 50.0f && t.vel.x * x + t.vel.z * z > 0.0f) {
            t.vel.x = t.vel.z = 0.0f;
        }
    }
    if (t.fromGrip) {
        a->focus.pos = Add(a->focus.pos, Add(a->world.pos, was, -1.0f));
    } else if (t.age <= 12) { // the push stays visible on it for a moment
        for (int i = t.kind == LIVING ? 4 : 1; i > 0; i--) {
            PushFx({ a->world.pos.x + Between(-0.6f, 0.6f) * t.radius, a->world.pos.y + Between(5.0f, t.kind == LIVING ? 50.0f : 15.0f),
                     a->world.pos.z + Between(-0.6f, 0.6f) * t.radius });
        }
    }
    if (t.kind == LIVING) {
        const bool ready = ground && (!t.fromGrip || t.contact);
        if (t.age >= t.down && (ready || t.flier || t.age > t.down + 60)) {
            if (t.fromGrip && ready && a->id == ACTOR_EN_ZF) {
                sGripCry.insert(a);
            }
            LetGo(t);
            return false;
        }
        if (t.fromGrip) {
            PoseGripDrop(t, ground);
        } else {
            PoseThrown(t);
        }
        return true;
    }
    if (t.kind == PICKUP && Math_Vec3f_DistXYZ(&a->world.pos, &GET_PLAYER(gPlayState)->actor.world.pos) < 45.0f) {
        LetGo(t);
        return false;
    }
    if ((ground && speed < 20.0f) || t.age > 100) {
        LetGo(t);
        return false;
    }
    if (toy && speed > 200.0f) {
        Strike(t, false);
    }
    return true;
}

// Sends one thing on its way. The direction is a unit vector and the force is Academy's knockback.
void ThrowActor(Actor* a, Grasp kind, const Vec3f& dir, float force) {
    const Vec3f vel = { dir.x * force * 4.0f, std::max(dir.y * force * 7.5f, force), dir.z * force * 4.0f };
    if (kind == BOMB) { // its fuse goes on burning, so it does its own flying
        a->world.rot.y = Math_Atan2S(vel.z, vel.x);
        a->speedXZ = sqrtf(vel.x * vel.x + vel.z * vel.z) * kUnit / 30.0f;
        a->velocity.y = vel.y * kUnit / 30.0f;
        a->bgCheckFlags &= ~1;
        return;
    }
    Thrown* t = FindThrown(a);
    if (t == nullptr) {
        t = FindThrown(nullptr);
        if (t == nullptr) {
            return;
        }
        t->actor = a;
        t->kind = kind;
        t->skeleton = nullptr;
        t->culling = a->flags & ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        t->flier = kind == LIVING && !(a->bgCheckFlags & 1) && a->gravity == 0.0f;
        t->radius = kind == LIVING ? std::clamp((float)a->colChkInfo.cylRadius, 15.0f, 40.0f) : 10.0f;
        t->hit.base.atFlags = 0;
    }
    if (t->fromGrip) {
        t->skeleton = nullptr;
        t->fromGrip = false;
    }
    sGripCry.erase(a);
    t->vel = vel;
    t->age = 0;
    if (!t->flier && kind == LIVING && t->skeleton == nullptr) {
        const float facing = (float)a->shape.rot.y * (3.14159265f / 32768.0f);
        FindFall(*t, vel.x * sinf(facing) + vel.z * cosf(facing) <= 0.0f);
    }
    t->down = t->skeleton != nullptr ? kFallTicks + kRiseTicks : 20; // the rest only stagger
    a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    a->bgCheckFlags &= ~1;
}

const Clip* sCast = nullptr; // his arm, while it does the work
float sCastFrame = 0.0f;
bool sCastLegs = false;
int sCastHold = 0; // ticks before he can swing again
bool sHealUnlit = false; // his saber is away while he kneels to heal
int sRooted = 0;   // ticks before he can walk again
float sCastWait = 0.0f;           // milliseconds of the world's time before the next push or pull
Vec3f sLeftHand;

// The ripple of a push or pull, and the fading copies that trail behind him during Force Speed.
struct Ripple {
    float age = 500.0f; // milliseconds; it lasts half a second
    bool pull = false;
    Vec3f at;
} sRipple;
struct Ghost {
    Vec3s joints[kLimbs];
    Vec3f pos;
    Vec3s rot;
    float left, life;
    u32 id;
};
std::vector<Ghost> sGhosts;

void KeepGhost(Player* p) {
    const float slow = sSlowing ? sScale : 1.0f;
    for (Ghost& g : sGhosts) {
        g.left -= 50.0f * slow;
    }
    sGhosts.erase(std::remove_if(sGhosts.begin(), sGhosts.end(), [](const Ghost& g) { return g.left <= 0.0f; }), sGhosts.end());
    if (!sPoseValid || !sControl || (!sSpeed && sActName != "BOTH_FORCELONGLEAP_START")) {
        return;
    }
    Ghost g;
    const float k = LINK_IS_ADULT ? 1.0f : 0.64f;
    g.joints[0] = { (s16)(sPose.root.x * k), (s16)(sPose.root.y * k), (s16)(sPose.root.z * k) };
    for (int l = 1; l < kLimbs; l++) {
        g.joints[l] = ToEuler(sPose.rot[l]);
    }
    g.pos = { p->actor.world.pos.x, p->actor.world.pos.y + p->actor.shape.yOffset * p->actor.scale.y, p->actor.world.pos.z };
    g.rot = p->actor.shape.rot;
    g.left = g.life = 75.0f; // of the slowed world's time
    g.id = ++sFxId;
    sGhosts.push_back(g);
}

void ForceThrow(Player* p, bool pull, bool ground) {
    static const float kReach[] = { 0.0f, 384.0f, 448.0f, 512.0f }, kPushCone[] = { 1.0f, 1.0f, 0.8f, 0.6f },
                       kPullCone[] = { 1.0f, 1.0f, 1.0f, 0.8f };
    const int level = PowerLevel(pull ? POWER_PULL : POWER_PUSH);
    if (level == 0 || sCastWait > 0.0f || sHealUnlit || sAct == ROLL || sAct == ATTACK || sAct == KICK || sAct == WALL_GRAB || sAct == DOWN ||
        !SpendForce(0.0f, 15.0f)) {
        return;
    }
    StopSwing(p);
    sCast = Find(pull ? "BOTH_FORCEPULL" : "BOTH_FORCEPUSH");
    sCastFrame = 0.0f;
    sCastLegs = ground && !sCrouch && sAct == NO_ACT && sVelX * sVelX + sVelZ * sVelZ < 1.0f;
    sCastHold = pull ? 4 : 13;
    sRipple = { 0.0f, pull, sLeftHand };
    sCastWait = (float)(sCast != nullptr ? sCast->frames : 12) * 50.0f * (sSlowing ? sScale : 1.0f) + 500.0f;
    sIdleTicks = 0;
    sIdleClip = nullptr;
    PlaySound(pull ? "force/pull" : "force/push");

    const float cone = pull ? kPullCone[level] : kPushCone[level], radius = kReach[level] * kUnit;
    const Vec3f eye = Eyes(p), look = Looking(), me = p->actor.world.pos;
    float reach = radius;
    Actor* aimed = Ahead(p, reach);
    Actor* foe = Target(p) != nullptr ? Target(p) : aimed;
    if (foe != nullptr && GraspOf(foe) != LIVING && foe->category != ACTORCAT_BOSS) {
        foe = nullptr;
    }
    int count = 0;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            const Grasp kind = GraspOf(a);
            if (kind == NOTHING || a == p->heldActor || a->parent == &p->actor || (pull && (kind == SHOT || kind == BUTTON || kind == SPIDER || kind == ROLLER))) {
                continue;
            }
            const Vec3f m = Middle(a), d = { m.x - eye.x, m.y - eye.y, m.z - eye.z };
            const float dist = std::max(1.0f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z));
            const float dot = (d.x * look.x + d.y * look.y + d.z * look.z) / dist;
            if (kind == SHOT) { // these are easier to catch
                if (dot < (cone >= 1.0f ? 0.75f : cone - 0.3f) || dist > (cone >= 1.0f ? 192.0f * kUnit : radius)) {
                    continue;
                }
            } else if (dist > radius || (a != aimed && (cone >= 1.0f || kind == BUTTON || dot < cone))) {
                continue;
            }
            if (a != aimed) { // it has to be in plain sight
                Vec3f from = eye, to = m, hit;
                CollisionPoly* poly = nullptr;
                s32 bgId = 0;
                if (BgCheck_EntityLineTest1(&gPlayState->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId) &&
                    Math_Vec3f_DistXYZ(&hit, &to) > 15.0f) {
                    continue;
                }
            }
            count++;
            if (kind == SHOT) { // the game already knows how to send these back, off a shield
                Collider& c = a->id == ACTOR_EN_NUTSBALL ? ((EnNutsball*)a)->collider.base : ((EnOkuta*)a)->collider.base;
                c.atFlags |= AT_HIT | AT_BOUNCED;
                continue;
            }
            if (kind == BUTTON) {
                const int type = a->params & 7;
                if (type == 0) {
                    DynaPolyActor_SetSwitchPressed((DynaPolyActor*)a);
                    ((DynaPolyActor*)a)->interactFlags |= DYNA_INTERACT_PLAYER_ON_TOP; // most only heed his own weight
                } else if (type >= 2) {
                    sSwitch = a;
                }
                continue;
            }
            if (kind == ROLLER) {
                sStopRolling = a;
                continue;
            }
            if (kind == SPIDER) {
                if (FindThrown(a) == nullptr) {
                    if (Thrown* t = FindThrown(nullptr); t != nullptr) {
                        t->actor = a;
                        t->kind = kind;
                        t->age = 0;
                    }
                }
                continue;
            }
            Vec3f way = { a->world.pos.x - me.x, a->world.pos.y - me.y, a->world.pos.z - me.z };
            const float far_ = std::max(1.0f, sqrtf(way.x * way.x + way.y * way.y + way.z * way.z));
            way = { way.x / far_, way.y / far_, way.z / far_ };
            float force = pull ? std::min(200.0f, far_ / kUnit) : std::max(100.0f, 200.0f - far_ / kUnit);
            if (kind == LIVING && level < (pull ? 3 : 2)) {
                force /= 3.0f;
            }
            if (pull) {
                way = { -way.x, -way.y, -way.z };
                if (kind == PICKUP) { // up to his hands
                    way.y += 0.1f;
                }
            } else if ((kind == TOY || kind == BOMB) && level == 3 && foe != nullptr && foe != a) { // hurled at whoever he is facing
                const Vec3f to = { foe->world.pos.x - a->world.pos.x, foe->world.pos.y - a->world.pos.y, foe->world.pos.z - a->world.pos.z };
                const float n = std::max(1.0f, sqrtf(to.x * to.x + to.y * to.y + to.z * to.z));
                if (to.x * look.x + to.z * look.z > 0.0f) {
                    way = { to.x / n, to.y / n, to.z / n };
                }
            }
            ThrowActor(a, kind, way, force);
        }
    }
    // Several at once cost more, up to fifty. Catching nothing costs five.
    float cost = count == 0 ? 5.0f : 15.0f;
    if (count > 1 && level == 3) {
        cost = std::min(50.0f, 15.0f * (float)count);
    } else if (count > 1 && level == 2 && !pull) {
        cost = std::clamp(floorf(10.0f * (float)count), 15.0f, 50.0f);
    }
    SpendForce(cost, 0.0f);
}

// Starts his arm, or all of him, on a power's own move.
void Cast(Player* p, const char* clip, bool whole) {
    StopSwing(p);
    sCast = Find(clip);
    sCastFrame = 0.0f;
    sCastLegs = whole;
    sIdleTicks = 0;
    sIdleClip = nullptr;
}

bool TooBusy() {
    return sAct == ROLL || sAct == ATTACK || sAct == KICK || sAct == WALL_GRAB || sAct == DOWN;
}

// Force Protect takes the edge off anything that hurts him.
bool sProtect = false;
float sProtectAge = 0.0f, sProtectLength = 0.0f, sProtectStop = 0.0f;

bool CastingRage() {
    return sRage.level && sCast != nullptr && sCast == Find("BOTH_FORCE_RAGE");
}

void StopRage() {
    if (sRage.level) {
        if (CastingRage()) {
            sCast = nullptr;
            sCastHold = sRooted = 0;
        }
        const float left = std::max(0.0f, sRage.duration - sRage.age);
        sRage = {};
        sRage.recovery = 10000.0f - left;
    }
}

void ForceProtect(bool ground) {
    static const float kLength[] = { 0.0f, 10000.0f, 15000.0f, 20000.0f };
    if (sProtect) {
        if (sProtectAge > sProtectStop) {
            sProtect = false;
        }
        return;
    }
    const int level = PowerLevel(POWER_PROTECT);
    if (level == 0 || TooBusy() || !SpendForce(30.0f, 30.0f)) {
        return;
    }
    StopRage();
    sProtect = true;
    sProtectAge = 0.0f;
    sProtectLength = kLength[level];
    sProtectStop = sSpeed || sSense ? 500.0f : 1500.0f;
    PlaySound("force/protect");
    if (level < 3) { // a beginner has to stop for it
        Player* p = GET_PLAYER(gPlayState);
        Cast(p, level == 1 ? "BOTH_FORCE_PROTECT" : "BOTH_FORCE_PROTECT_FAST", ground);
        sCastHold = sCast != nullptr ? sCast->frames * 20 / (int)sCast->fps : 0;
        sRooted = level == 1 && ground ? sCastHold : 0;
    }
}

// Force Heal turns the Force back into hearts, four points for each fiftieth of his full health and never past half of it.
bool sHeal = false;
float sHealWait = 0.0f, sHealed = 0.0f, sHealFx = 0.0f, sHealAge = 0.0f;

void StopHeal() {
    if (!sHeal) {
        return;
    }
    sHeal = false;
    if (sHealUnlit) {
        sLit = true;
        sHealUnlit = false;
        sCast = Find("BOTH_FORCEHEAL_STOP");
        sCastFrame = 0.0f;
    }
}

void ForceHeal(Player* p, bool ground) {
    const int level = PowerLevel(POWER_HEAL);
    if (level == 0 || sHeal || gSaveContext.health >= gSaveContext.healthCapacity || TooBusy() || Swinging() || sThrow != HELD ||
        (level == 1 && !ground) || p->invincibilityTimer != 0 || !SpendForce(0.0f, 20.0f)) {
        return;
    }
    sHeal = true;
    sHealWait = sHealed = sHealFx = sHealAge = 0.0f;
    if (level == 1) { // on his knees, saber away
        Cast(p, "BOTH_FORCEHEAL_START", true);
        sHealUnlit = sLit;
        sLit = false;
    }
    PlaySound("force/heal");
}

void KeepHealing(Player* p, bool attacked, bool moved) {
    if (!sHeal) {
        return;
    }
    const int level = PowerLevel(POWER_HEAL);
    const float whole = (float)gSaveContext.healthCapacity;
    if (sHealed >= whole * 0.5f || gSaveContext.health >= gSaveContext.healthCapacity ||
        (level < 3 && (attacked || p->invincibilityTimer != 0)) || (level < 2 && moved)) {
        StopHeal();
        return;
    }
    if (sHealUnlit && sCast != nullptr) { // he stays down while it lasts
        sCastFrame = std::min(sCastFrame, (float)(sCast->frames - 1) - sCast->fps / 20.0f);
    }
    if ((sHealWait -= 50.0f) <= 0.0f) {
        if (sForce < 4.0f) {
            StopHeal();
            return;
        }
        SpendForce(4.0f, 4.0f);
        const float before = sHealed;
        sHealed += whole * 0.02f;
        gSaveContext.health = (s16)std::min((int)gSaveContext.healthCapacity, gSaveContext.health + (int)sHealed - (int)before);
        sHealWait = level > 2 ? 50.0f : 200.0f;
    }
    // Wide, faint clouds of blue and purple that draw in on his chest, for the first three seconds.
    sHealAge += 50.0f;
    if ((sHealFx -= 50.0f) <= 0.0f && sHealAge <= 3000.0f) {
        const float k = BodyUnit();
        const Vec3f& v = p->actor.velocity;
        for (int i = 6 + (int)(Rand_ZeroOne() * 2.99f); i > 0; i--) {
            Emit(PUFF, i % 2 == 0 ? "fx_heal2" : "fx_heal", { p->actor.world.pos.x, p->actor.world.pos.y + 44.0f * k, p->actor.world.pos.z },
                 { v.x * 30.0f / k, 0.0f, v.z * 30.0f / k }, 0.0f, 0.0f, { 56, 72 }, { 0.1f, 0.3f }, { 0, 0 }, { 0, 0 }, { 0.04f, 0.04f },
                 Between(0.1f, 0.2f), { 700, 800 }, Between(0.0f, 300.0f));
        }
        sHealFx = 300.0f;
    }
}

// Force Lightning. Beginners let off one burst along the crosshair, the next level holds it, and a master fills everything in
// front of him. Every tick of it costs a point.
struct Bolt {
    std::vector<Vec3f> line; // from the hand
    float wide;
};
bool sZap = false;
float sZapLeft = 0.0f, sZapWait = 0.0f;
bool sZapBoth = false; // both hands, with no blade in them
std::vector<Bolt> sBolts[2];
std::unordered_map<Actor*, float> sCharge; // damage not yet dealt
std::unordered_map<Actor*, int> sShocked;  // ticks that sparks keep running over it
Thrown sZapHits[8];

void StopZap() {
    if (!sZap) {
        return;
    }
    sZap = false;
    sBolts[0].clear(), sBolts[1].clear();
    const bool burst = PowerLevel(POWER_LIGHTNING) < 2;
    if (!burst) {
        sCast = sZapBoth ? Find("BOTH_FORCE_2HANDEDLIGHTNING_RELEASE")
                         : sLit && sType == DUAL ? nullptr : Find("BOTH_FORCELIGHTNING_RELEASE");
        sCastFrame = 0.0f;
    }
    sZapWait = burst ? 3000.0f : 1000.0f;
}

void ForceLightning(Player* p) {
    const int level = PowerLevel(POWER_LIGHTNING);
    if (level == 0 || sZap || sZapWait > 0.0f || TooBusy() || sThrow != HELD || !SpendForce(0.0f, 25.0f)) {
        return;
    }
    sProtect = false; // light and dark do not mix
    StopHeal();
    sZap = true;
    sZapBoth = level == 3 && !sLit;
    Cast(p, level == 1 ? "BOTH_FORCELIGHTNING" : sZapBoth ? "BOTH_FORCE_2HANDEDLIGHTNING_START" : "BOTH_FORCELIGHTNING_START", false);
    sZapLeft = level == 1 ? 950.0f : 500.0f;
    PlaySound("force/lightning");
}

// A bolt wanders off its line more and more, but always comes back to where it is going.
void AddBolt(std::vector<Bolt>& bolts, Vec3f from, Vec3f to, float wide, int forks) {
    const Vec3f d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const float far_ = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), step = std::max(8.0f, far_ / 44.0f);
    const Axes a = Around(d);
    Bolt bolt;
    bolt.wide = wide;
    bolt.line.push_back(from);
    Vec3f off = { 0.0f, 0.0f, 0.0f };
    const float stray = Between(0.8f, 2.0f) * 7.0f * sqrtf(step / 16.0f);
    for (float at = step; at < far_; at += step) {
        const float t = at / far_;
        const Vec3f o = a(Between(-3.0f, 3.0f), Between(-stray, stray), Between(-stray, stray));
        off = { off.x + o.x, off.y + o.y, off.z + o.z };
        bolt.line.push_back({ from.x + d.x * t + off.x * (1.0f - t), from.y + d.y * t + off.y * (1.0f - t), from.z + d.z * t + off.z * (1.0f - t) });
        if (forks > 0 && t < 0.4f && Rand_ZeroOne() > 0.9f) {
            forks--;
            const Vec3f c = bolt.line.back();
            AddBolt(bolts, c, { (c.x + to.x) * 0.5f + Between(-70.0f, 70.0f), (c.y + to.y) * 0.5f + Between(-70.0f, 70.0f), (c.z + to.z) * 0.5f + Between(-70.0f, 70.0f) },
                    wide * 0.6f, 0);
        }
    }
    bolt.line.push_back(to);
    bolts.push_back(std::move(bolt));
}

// Twenty points of Academy's damage make one of the weakest sword's blows.
void Shock(Actor* a, float damage) {
    const Grasp kind = GraspOf(a);
    const bool foe = a->category == ACTORCAT_ENEMY || a->category == ACTORCAT_BOSS || a->id == ACTOR_EN_SW;
    if (!foe && kind != TOY && kind != BUTTON) {
        return;
    }
    if (kind == BUTTON) {
        sSwitch = (a->params & 7) >= 2 ? a : sSwitch;
        return;
    }
    if (a->category == ACTORCAT_BOSS) {
        damage = Rand_ZeroOne() < 0.5f ? 0.0f : 1.0f;
    }
    if (foe) {
        sShocked[a] = 10;
        if (Rand_ZeroOne() < 0.12f) {
            PlayOneOf("force/lightninghit", 1, 3);
        }
    }
    float& charge = sCharge[a];
    if ((charge += damage) < 20.0f) {
        return;
    }
    charge -= 20.0f;
    for (Thrown& t : sZapHits) {
        if (t.actor == nullptr) {
            t.actor = a;
            Strike(t, false);
            t.hit.info.toucher.dmgFlags = foe ? 0x00000100 : 0x00000048;
            const Vec3f m = Middle(a);
            t.hit.dim.radius = 30, t.hit.dim.height = 60, t.hit.dim.yShift = 0;
            t.hit.dim.pos = { (s16)m.x, (s16)(m.y - 30.0f), (s16)m.z };
            break;
        }
    }
}

void KeepZapping(Player* p, bool held) {
    for (Thrown& t : sZapHits) {
        t.actor = nullptr;
    }
    for (auto it = sShocked.begin(); it != sShocked.end();) {
        it = --it->second <= 0 ? sShocked.erase(it) : std::next(it);
    }
    sZapWait = std::max(0.0f, sZapWait - 50.0f);
    if (!sZap) {
        sCharge.clear();
        return;
    }
    const int level = PowerLevel(POWER_LIGHTNING);
    sZapLeft = level > 1 && held ? 500.0f : sZapLeft - 50.0f;
    if (sZapLeft <= 0.0f || sForce < 1.0f || TooBusy()) {
        StopZap();
        return;
    }
    sForce -= sZapBoth && sForce >= 2.0f ? 2.0f : 1.0f;
    sCastHold = 2;
    sCastWait = std::max(sCastWait, 100.0f);
    if (level > 1) {
        // Move clears a finished cast before this tick's pose is drawn. Start or repeat the full hold here.
        if (sCast == nullptr) {
            sCast = Find(sZapBoth ? "BOTH_FORCE_2HANDEDLIGHTNING_HOLD" : "BOTH_FORCELIGHTNING_HOLD");
            sCastFrame = 0.0f;
        }
        KeepLoop(ZAPPING, "force/lightning2", 1.0f, 1.0f);
    }
    const Vec3f eye = Eyes(p), look = Looking();
    sBolts[0].clear(), sBolts[1].clear();
    if (level < 3) {
        float reach = 2048.0f * kUnit;
        Actor* a = Ahead(p, reach);
        const Vec3f end = { eye.x + look.x * reach, eye.y + look.y * reach, eye.z + look.z * reach };
        for (int i = 0; i < 3; i++) {
            AddBolt(sBolts[0], sLeftHand, end, Between(3.0f, 7.0f) * 0.7f, 2);
        }
        if (a != nullptr) {
            Shock(a, 1.0f + floorf(Rand_ZeroOne() * 2.99f));
        }
        return;
    }
    const Axes to = Around(look);
    for (int hand = 0; hand < (sZapBoth ? 2 : 1); hand++) {
        const Vec3f from = hand == 0 ? sLeftHand : sHandPos;
        for (int i = 0; i < 8; i++) {
            const Vec3f o = to(Between(500.0f, 524.0f), Between(-384.0f, 384.0f), Between(-2.0f, 2.0f));
            Vec3f end = { from.x + o.x * kUnit, from.y + o.y * kUnit, from.z + o.z * kUnit }, start = from, hit;
            CollisionPoly* poly = nullptr;
            s32 bgId = 0;
            if (BgCheck_EntityLineTest1(&gPlayState->colCtx, &start, &end, &hit, &poly, true, true, true, true, &bgId)) {
                end = hit;
            }
            AddBolt(sBolts[hand], from, end, Between(3.0f, 7.0f) * 0.7f, 1);
        }
    }
    const float radius = 512.0f * kUnit;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            if (a->update == nullptr || a->draw == nullptr || a == &p->actor || (cat != ACTORCAT_ENEMY && cat != ACTORCAT_BOSS && a->id != ACTOR_EN_SW && GraspOf(a) == NOTHING)) {
                continue;
            }
            Vec3f m = Middle(a), from = eye, hit;
            const Vec3f d = { m.x - eye.x, m.y - eye.y, m.z - eye.z };
            const float far_ = std::max(1.0f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z)), dist = far_ / kUnit;
            const float dot = (d.x * look.x + d.y * look.y + d.z * look.z) / far_;
            if (far_ > radius || dot < 0.5f) {
                continue;
            }
            CollisionPoly* poly = nullptr;
            s32 bgId = 0;
            if (BgCheck_EntityLineTest1(&gPlayState->colCtx, &from, &m, &hit, &poly, true, true, true, true, &bgId) && Math_Vec3f_DistXYZ(&hit, &m) > 20.0f) {
                continue;
            }
            const float damage = 1.0f + (dist < 100.0f ? 2.0f : dist < 200.0f ? 1.0f : 0.0f) + (dot > 0.9f ? 2.0f : dot > 0.7f ? 1.0f : 0.0f);
            Shock(a, damage * (sZapBoth ? 2.0f : 1.0f));
        }
    }
}

// Academy gives Rage the world speed of the preceding Speed level. Both timers run on the same clock.
void ForceRage(Player* p, bool ground) {
    if (sRage.level) {
        if (sRage.age > sRage.stop) {
            StopRage();
        }
        return;
    }
    const int level = PowerLevel(POWER_RAGE);
    if (level == 0 || sRage.recovery > 0.0f || gSaveContext.health <= 0 || 4 * gSaveContext.health < gSaveContext.healthCapacity ||
        (level < 3 && (TooBusy() || sZap || sHealUnlit)) || !SpendForce(50.0f, 50.0f)) {
        return;
    }
    sProtect = false;
    sRage = {};
    sRage.level = level;
    sRage.duration = 10000.0f * kSpeedScale[level - 1];
    sRage.stop = sSpeed || sSense ? 500.0f : 1500.0f;
    PlaySound("force/rage");
    if (level < 3) {
        Cast(p, "BOTH_FORCE_RAGE", level == 1 && ground);
        sCastHold = sCast != nullptr ? (int)ceilf(sCast->frames * 20.0f / sCast->fps) : 0;
        sRooted = sCastLegs ? sCastHold : 0;
        if (sRooted) {
            sMoveF = sMoveR = sVelX = sVelZ = 0.0f;
        }
    }
}

void UpdateRage() {
    static const float kInterval[] = { 0.0f, 100.0f, 250.0f, 500.0f };
    const float elapsed = 50.0f * (sSlowing ? sScale : 1.0f);
    if (!sRage.level) {
        sRage.recovery = std::max(0.0f, sRage.recovery - elapsed);
        return;
    }
    if (gSaveContext.health <= 0 || PowerLevel(POWER_RAGE) == 0) {
        StopRage();
        sRage = {};
        return;
    }
    if (!sControl && (Busy(GET_PLAYER(gPlayState)) || gPlayState->msgCtx.msgMode != MSGMODE_NONE)) {
        return;
    }
    KeepLoop(RAGING, "force/rageloop", 1.0f, 1.0f);
    if (sRage.age >= sRage.drainAt) {
        // Keep the fraction of a health point so the same two percent works even at three hearts.
        sRage.healthRemainder += 2 * gSaveContext.healthCapacity;
        gSaveContext.health = (s16)std::max(1, gSaveContext.health - sRage.healthRemainder / 100);
        sRage.healthRemainder %= 100;
        sRage.drainAt += kInterval[sRage.level];
    }
    sRage.age += std::min(elapsed, 50.0f * kSpeedScale[sRage.level - 1]);
    if (sRage.age >= sRage.duration) {
        StopRage();
    }
}

// Only replace the action routine for aimless wandering. Combat runs on the native AI.
struct MindTrick {
    int age = 0, duration = 0, turn = 0;
    s16 heading = 0;
};
std::unordered_map<Actor*, MindTrick> sMinds;
Actor* sAlly = nullptr;

extern "C" s32 JediMode_MindAffected(Actor* a) {
    return !sMinds.empty() && sMinds.count(a);
}

// Only the normal combat variants listed here are recruitable. The two stronger
// Iron Knuckles resist level 1, and can never consume the ally slot.
bool MindRecruit(Actor* a) {
    return a->id == ACTOR_EN_TEST || a->id == ACTOR_EN_ZF || a->id == ACTOR_EN_WF ||
           (a->id == ACTOR_EN_IK && a->params == 1) || a->id == ACTOR_EN_GOMA;
}

bool MindAlive(Actor* a) {
    return a->update && (a->colChkInfo.health || a->id == ACTOR_EN_GE2 || a->id == ACTOR_EN_HEISHI1);
}

bool MindReady(Actor* a) {
    if (!a || a->init || !a->draw || !MindAlive(a)) {
        return false;
    }
    if (a->id == ACTOR_EN_GE2) {
        auto f = ((EnGe2*)a)->actionFunc;
        return !(a->params & 0xFF) && a->update == EnGe2_Update &&
               (f == EnGe2_Walk || f == EnGe2_AboutTurn || f == EnGe2_TurnPlayerSpotted);
    }
    if (a->id == ACTOR_EN_HEISHI1) {
        auto f = ((EnHeishi1*)a)->actionFunc;
        return f == EnHeishi1_Walk || f == EnHeishi1_Wait || f == EnHeishi1_WaitNight;
    }
    if (a->category != ACTORCAT_ENEMY) {
        return false;
    }
    // Spear patrols and distant Dodongos can be visible without a lock-on flag.
    if (a->id == ACTOR_EN_MB) {
        return a->params != 0 && ((EnMb*)a)->state >= ENMB_STATE_IDLE && GET_PLAYER(gPlayState)->actor.parent != a;
    }
    if (a->id != ACTOR_EN_DODONGO && !(a->flags & ACTOR_FLAG_ATTENTION_ENABLED)) {
        return false;
    }
    switch (a->id) {
        case ACTOR_EN_TEST: {
            const int state = ((EnTest*)a)->unk_7C8;
            return state >= 0xA && state != 0xB;
        }
        case ACTOR_EN_ZF: {
            const auto* z = (EnZf*)a;
            return a->params >= ENZF_TYPE_DINOLFOS && a->params <= ENZF_TYPE_LIZALFOS_MINIBOSS_B &&
                   z->alpha == 255 && !z->swordSheathed && z->action > ENZF_ACTION_DROP_IN && z->action < ENZF_ACTION_STUNNED;
        }
        case ACTOR_EN_IK:
            return ((EnIk*)a)->unk_2F8 >= 4 && (a->params == 1 ||
                   ((a->params == 2 || a->params == 3) && PowerLevel(POWER_MIND) >= 2));
        case ACTOR_EN_WF:
            return ((EnWf*)a)->action >= WOLFOS_ACTION_WAIT && ((EnWf*)a)->action != WOLFOS_ACTION_STUNNED;
        case ACTOR_EN_GOMA: {
            auto* g = (EnGoma*)a;
            return g->gomaType == ENGOMA_NORMAL && (g->actionFunc == EnGoma_Stand ||
                   g->actionFunc == EnGoma_ChasePlayer || g->actionFunc == EnGoma_PrepareJump);
        }
        case ACTOR_EN_RD: {
            int state = ((EnRd*)a)->action;
            return state == 0 || (state >= 2 && state <= 7);
        }
        case ACTOR_EN_DH: {
            auto f = ((EnDh*)a)->actionFunc;
            return PowerLevel(POWER_MIND) == 3 && (f == EnDh_Walk || f == EnDh_Attack || f == EnDh_Retreat);
        }
        case ACTOR_EN_DODOJR:
            return ((EnDodojr*)a)->actionFunc == EnDodojr_CrawlTowardsTarget;
        case ACTOR_EN_SKJ:
            return (a->flags & ACTOR_FLAG_HOSTILE) && !(a->flags & ACTOR_FLAG_FRIENDLY);
        case ACTOR_EN_SW:
            return !(a->params & 0xE000); // exclude Gold Skulltulas
        case ACTOR_EN_OKUTA:
            return a->params == 0; // never an Octorok's rock
        case ACTOR_EN_EIYER:
            return a->params == 0 || a->params == 10; // not the formation's decoys
        case ACTOR_EN_ST:
            return a->params >= 0 && a->params <= 2;
        case ACTOR_EN_DODONGO:
        case ACTOR_EN_SKB:
        case ACTOR_EN_TITE:
        case ACTOR_EN_BW:
        case ACTOR_EN_FIREFLY:
        case ACTOR_EN_CROW:
        case ACTOR_EN_WEIYER:
        case ACTOR_EN_VM:
            return true;
        default:
            return false; // includes all Bubbles, ghosts, bosses and boss components
    }
}

bool ClearSight(Vec3f from, Vec3f to) {
    Vec3f hit;
    CollisionPoly* poly = nullptr;
    s32 bgId = 0;
    return !BgCheck_EntityLineTest1(&gPlayState->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId);
}

void StartAlliance(Actor* a);

void ForceMindTrick(Player* p) {
    const int level = PowerLevel(POWER_MIND);
    if (!level || TooBusy() || sCastHold || sCastWait > 0.0f || sZap || sHealUnlit || sThrow != HELD) {
        return;
    }
    float reach = 2048.0f * kUnit;
    Actor* a = Target(p);
    if (a == nullptr) {
        a = Ahead(p, reach);
    } else {
        Vec3f eye = Eyes(p);
        Vec3f aim = Middle(a);
        if (Math_Vec3f_DistXYZ(&eye, &aim) > reach || !ClearSight(eye, aim)) {
            return;
        }
    }
    if (!MindReady(a) || sMinds.count(a) || FindThrown(a) != nullptr) {
        return;
    }
    const bool charm = level == 3 && sAlly == nullptr && MindRecruit(a);
    const float cost = charm ? 50.0f : 20.0f;
    if (!SpendForce(cost, cost)) {
        return;
    }
    if (charm) {
        StartAlliance(a);
    }
    static constexpr int seconds[] = { 0, 10, 15, 30 };
    sMinds[a].duration = (a->id == ACTOR_EN_DH ? 5 : seconds[level]) * 20;
    Cast(p, "BOTH_MINDTRICK1", false);
    sCastHold = 20;
    sCastWait = 1000.0f * (sSlowing ? sScale : 1.0f);
    PlaySound("force/distract");
}

// A fight exists only while one ally is active. A null target on a hostile
// actor means Link, so all the ordinary player interaction paths still apply.
struct Fight {
    Actor* target = nullptr;
    int commitment = 0, recovery = 0;
    bool hitByLink = false, hitByAlly = false;
};
std::unordered_map<Actor*, Fight> sFights;
std::unordered_map<Actor*, Actor*> sDuelShots;
Actor* sActing = nullptr;
Actor* sOpponent = nullptr;
Player sCombatView{};

bool CanFight(Actor* a, Actor* b) {
    return b && b != a && b->category == ACTORCAT_ENEMY && b->update && !b->init && b->draw &&
           b->colChkInfo.health && (b->flags & ACTOR_FLAG_HOSTILE) && !(b->flags & ACTOR_FLAG_FRIENDLY) &&
           fabsf(b->world.pos.y - a->world.pos.y) < 150.0f;
}

bool InReach(Actor* a, Actor* b, float range) {
    return CanFight(a, b) && Actor_WorldDistXZToActor(a, b) <= range && ClearSight(a->focus.pos, b->focus.pos);
}

Actor* NearestFoe(Actor* a) {
    Actor* best = nullptr;
    float distance = 480.0f;
    for (Actor* other = gPlayState->actorCtx.actorLists[ACTORCAT_ENEMY].head; other; other = other->next) {
        if ((other->flags & ACTOR_FLAG_ATTENTION_ENABLED) && InReach(a, other, distance)) {
            best = other;
            distance = Actor_WorldDistXZToActor(a, other);
        }
    }
    return best;
}

void StartAlliance(Actor* a) {
    sAlly = a;
    sFights[a].target = NearestFoe(a);
}

void EndAlliance() {
    sAlly = nullptr;
    sFights.clear();
    // Shots already fired may finish travelling but must not switch to Link.
    for (auto& entry : sDuelShots) {
        entry.second = nullptr;
    }
}

void RemoveCombatant(Actor* a) {
    sMinds.erase(a);
    sDuelShots.erase(a);
    if (a == sAlly) {
        EndAlliance();
    } else if (sAlly) {
        sFights.erase(a);
        auto it = sFights.find(sAlly);
        if (it != sFights.end() && it->second.target == a) {
            it->second.target = nullptr;
        }
        for (auto& shot : sDuelShots) {
            if (shot.second == a) {
                shot.second = nullptr;
            }
        }
    }
}

// Record real weapon contacts, including guards. Decide between threats once
// per world step, after all collisions, never halfway through the attack list.
extern "C" void JediMode_CombatHit(Collider* attack, Collider* defense) {
    Actor* a = attack->actor;
    Actor* b = defense->actor;
    if (!sAlly || !a || !b || b == sAlly || b->category != ACTORCAT_ENEMY || !b->colChkInfo.health) {
        return;
    }
    if (a == sAlly) {
        sFights[b].hitByAlly = true;
    } else if (a->category == ACTORCAT_PLAYER || (attack->atFlags & AT_TYPE_PLAYER)) {
        auto it = sFights.find(b);
        if (it != sFights.end()) {
            it->second.hitByLink = true;
        }
    }
}

void ResumeCombat(Actor* a);

void ChooseOpponents() {
    if (!sAlly || !sWorldRuns) {
        return;
    }
    Actor* link = &GET_PLAYER(gPlayState)->actor;
    Fight& ally = sFights[sAlly];
    // Keep a chosen opponent through jumps and short loss of lock-on.
    if (!InReach(sAlly, ally.target, 640.0f)) {
        ally.target = NearestFoe(sAlly);
        if (ally.target) {
            ResumeCombat(sAlly);
        }
    }
    for (auto& entry : sFights) {
        Actor* a = entry.first;
        Fight& f = entry.second;
        if (f.recovery) {
            --f.recovery;
        }
        if (a == sAlly) {
            continue;
        }
        if (f.commitment) {
            --f.commitment;
        }
        const bool available = MindAlive(a) && !JediMode_MindAffected(a) && InReach(a, sAlly, 640.0f);
        if (!available || f.hitByLink) {
            f.target = nullptr;
            f.commitment = f.hitByLink ? 40 : 0;
        } else if (f.hitByAlly) {
            f.target = sAlly;
            f.commitment = 40;
        } else if (!f.commitment) {
            float toLink = Actor_WorldDistXZToActor(a, link);
            float toAlly = Actor_WorldDistXZToActor(a, sAlly);
            // Hysteresis keeps an enemy from spinning when the two are equally close.
            if (toAlly + 45.0f < toLink || !ClearSight(a->focus.pos, link->focus.pos)) {
                f.target = sAlly;
            } else if (toLink + 45.0f < toAlly) {
                f.target = nullptr;
            }
        }
        f.hitByLink = f.hitByAlly = false;
    }
}

Actor* CombatTarget(Actor* a) {
    if (!sAlly || !a || (a != sAlly && JediMode_MindAffected(a))) {
        return nullptr;
    }
    auto it = sFights.find(a);
    if (it == sFights.end() || !it->second.target || !it->second.target->update ||
        !it->second.target->colChkInfo.health) {
        return nullptr;
    }
    return it->second.target;
}

// Only combat reads opt in to this view. Link, the camera, save data and the
// player actor list never move. Scripts that actually act on Link use GET_PLAYER.
extern "C" Player* JediMode_CombatPlayer(PlayState* play) {
    return sOpponent ? &sCombatView : GET_PLAYER(play);
}

extern "C" Actor* JediMode_Rival(Actor* actor) {
    return actor == sActing ? sOpponent : nullptr;
}

extern "C" s32 JediMode_UpdateDuel(PlayState* play, Actor* a) {
    if (!sAlly || a->category != ACTORCAT_ENEMY || !a->colChkInfo.health || sActing) {
        return false;
    }
    Actor* foe = CombatTarget(a);
    if (!foe || GET_PLAYER(play)->actor.parent == a) {
        return false;
    }
    const float xz = a->xzDistToPlayer, y = a->yDistToPlayer, sq = a->xyzDistToPlayerSq;
    const s16 yaw = a->yawTowardsPlayer;
    const auto lock = a->isTargeted;
    a->xzDistToPlayer = Actor_WorldDistXZToActor(a, foe);
    a->yDistToPlayer = Actor_HeightDiff(a, foe);
    a->xyzDistToPlayerSq = SQ(a->xzDistToPlayer) + SQ(a->yDistToPlayer);
    a->yawTowardsPlayer = Actor_WorldYawTowardActor(a, foe);
    a->isTargeted = CombatTarget(foe) == a;

    auto& view = sCombatView;
    view.actor.world = foe->world;
    view.actor.focus = foe->focus;
    view.actor.shape.rot = foe->shape.rot;
    view.actor.velocity = foe->velocity;
    view.actor.speedXZ = view.linearVelocity = foe->speedXZ;
    view.actor.floorHeight = foe->floorHeight;
    view.actor.floorPoly = foe->floorPoly;
    view.actor.bgCheckFlags = foe->bgCheckFlags;
    view.actor.yDistToWater = foe->yDistToWater;
    view.yaw = foe->shape.rot.y;
    view.focusActor = a->isTargeted ? a : nullptr;
    view.stateFlags1 = a->isTargeted ? PLAYER_STATE1_HOSTILE_LOCK_ON : 0;
    view.stateFlags2 = 0;
    view.meleeWeaponState = 0;
    view.heldItemAction = PLAYER_IA_NONE;
    // Native dodge, guard and counter decisions read the opponent's actual attack.
    switch (foe->id) {
        case ACTOR_EN_TEST: view.meleeWeaponState = ((EnTest*)foe)->meleeWeaponState > 0; break;
        case ACTOR_EN_ZF: view.meleeWeaponState = ((EnZf*)foe)->action == ENZF_ACTION_SLASH; break;
        case ACTOR_EN_WF: view.meleeWeaponState = ((EnWf*)foe)->action == WOLFOS_ACTION_SLASH; break;
        case ACTOR_EN_IK: view.meleeWeaponState = ((EnIk*)foe)->unk_2F8 == 6; break;
        case ACTOR_EN_GOMA: view.meleeWeaponState = ((EnGoma*)foe)->actionFunc == EnGoma_Jump; break;
    }
    sActing = a;
    sOpponent = foe;
    a->update(a, play);
    sOpponent = sActing = nullptr;
    a->xzDistToPlayer = xz;
    a->yDistToPlayer = y;
    a->xyzDistToPlayerSq = sq;
    a->yawTowardsPlayer = yaw;
    a->isTargeted = lock;
    return true;
}

extern "C" void JediMode_CombatSpawn(Actor* projectile) {
    if (sOpponent && projectile && (projectile->id == ACTOR_EN_NUTSBALL || projectile->id == ACTOR_EN_SKJNEEDLE ||
        (projectile->id == ACTOR_EN_OKUTA && (projectile->params & 0xFF) == 0x10))) {
        sDuelShots[projectile] = sOpponent;
    }
}

// Collision receivers keep pointers to the attack until their next update.
// Preserve stable storage per weapon, including independent joint/triangle data.
struct DuelWeapon {
    ColliderQuad blade;
    ColliderCylinder body;
    ColliderJntSph joints;
    ColliderTris tris;
    std::vector<ColliderJntSphElement> spheres;
    std::vector<ColliderTrisElement> faces;
};
std::unordered_map<Collider*, DuelWeapon> sDuelWeapons;
std::unordered_map<Actor*, ColliderCylinder> sDuelContact;

// For enemies whose only attack normally grabs or directly hurts Link.
// Register a short contact attack instead of running a player cutscene on a monster.
extern "C" void JediMode_CombatContact(PlayState* play, Actor* a, s16 radius, s16 height) {
    if (!JediMode_Rival(a) || sFights.at(a).recovery) {
        return;
    }
    ColliderCylinder& c = sDuelContact[a];
    c.base.actor = a;
    c.base.shape = COLSHAPE_CYLINDER;
    // No ordinary collision mask if the alliance ends before collision processing.
    c.base.atFlags = AT_ON;
    c.info.toucherFlags = TOUCH_ON;
    c.dim.radius = radius;
    c.dim.height = height;
    Collider_UpdateCylinder(a, &c);
    CollisionCheck_SetAT(play, &play->colChkCtx, &c.base);
}

extern "C" Collider* JediMode_CombatAttack(Collider* attack, Actor** only) {
    Actor* a = attack->actor;
    if (!a || (!sAlly && sDuelShots.empty() && sMinds.empty())) {
        return attack;
    }
    auto shot = sDuelShots.find(a);
    Actor* foe = shot == sDuelShots.end() ? CombatTarget(a) : shot->second;
    if (!foe) {
        return (JediMode_MindAffected(a) || shot != sDuelShots.end()) ? nullptr : attack;
    }
    // Larvae register an attack cylinder even while standing. Only the jump hurts.
    if (!foe->update || !foe->colChkInfo.health || !ClearSight(a->focus.pos, foe->focus.pos) ||
        (shot == sDuelShots.end() && sFights.at(a).recovery) ||
        (a->id == ACTOR_EN_GOMA && ((EnGoma*)a)->actionFunc != EnGoma_Jump)) {
        return nullptr;
    }
    auto arm = [](ColliderInfo& info) {
        info.toucher.dmgFlags = DMG_SLASH_MASTER;
        info.toucher.damage = 2;
        info.toucher.effect = 0;
    };
    auto& w = sDuelWeapons[attack];
    Collider* result;
    switch (attack->shape) {
        case COLSHAPE_QUAD:
            w.blade = *(ColliderQuad*)attack;
            arm(w.blade.info);
            result = &w.blade.base;
            break;
        case COLSHAPE_CYLINDER:
            w.body = *(ColliderCylinder*)attack;
            arm(w.body.info);
            result = &w.body.base;
            break;
        case COLSHAPE_JNTSPH:
            w.joints = *(ColliderJntSph*)attack;
            if (w.joints.count <= 0 || !w.joints.elements) return nullptr;
            w.spheres.assign(w.joints.elements, w.joints.elements + w.joints.count);
            for (auto& e : w.spheres) arm(e.info);
            w.joints.elements = w.spheres.data();
            result = &w.joints.base;
            break;
        case COLSHAPE_TRIS:
            w.tris = *(ColliderTris*)attack;
            if (w.tris.count <= 0 || !w.tris.elements) return nullptr;
            w.faces.assign(w.tris.elements, w.tris.elements + w.tris.count);
            for (auto& e : w.faces) arm(e.info);
            w.tris.elements = w.faces.data();
            result = &w.tris.base;
            break;
        default:
            return nullptr;
    }
    *only = foe;
    result->atFlags = AT_ON | AT_TYPE_PLAYER;
    result->at = nullptr;
    return result;
}

extern "C" void JediMode_CombatResult(Collider* weapon, Collider* result, Actor* foe) {
    const int flags = result->atFlags & (AT_HIT | AT_BOUNCED);
    if (!flags) return;
    // A real hit or blocked swing must drive the attacker's own recovery AI.
    weapon->at = foe;
    weapon->atFlags |= flags;
    auto it = sFights.find(weapon->actor);
    if (it != sFights.end()) {
        it->second.recovery = 10;
    }
}



void MindIdle(EnWf* w) {
    w->slashStatus = 0;
    EnWf_SetupWait(w);
}

void MindIdle(EnIk* k) {
    k->unk_2FE = 0;
    k->axeCollider.base.atFlags &= ~AT_HIT;
    func_80A7489C(k);
}

void MindIdle(EnTest* st) {
    st->meleeWeaponState = 0;
    st->unk_7DE = 0;
    EnTest_SetupIdle(st);
}

void MindIdle(EnZf* z) {
    func_80B45384(z); // EnZf's standing combat idle
}

bool MindStep(Actor* a, s16 yaw) {
    Vec3f foot = a->world.pos;
    foot.x += Math_SinS(yaw) * 32.0f;
    foot.z += Math_CosS(yaw) * 32.0f;
    foot.y += 20.0f;
    CollisionPoly* floor = nullptr;
    s32 bg = 0;
    float height = BgCheck_EntityRaycastFloor4(&gPlayState->colCtx, &floor, &bg, a, &foot);
    return floor && fabsf(height - a->world.pos.y) < 18.0f;
}

// Shared wandering uses a floor probe before each step. These actors still run
// their own animation, physics, damage, stun, death and room-clear logic.
void MindHeading(Actor* a, MindTrick& m) {
    if (--m.turn <= 0 || (a->bgCheckFlags & BGCHECKFLAG_WALL)) {
        m.heading = (s16)((a->bgCheckFlags & BGCHECKFLAG_WALL ? a->wallYaw : a->shape.rot.y + 0x8000) +
                          (int)Between(-0x5800, 0x5800));
        m.turn = (int)Between(20, 52);
    }
}

extern "C" void JediMode_MindWander(Actor* a, f32 speed) {
    auto& m = sMinds.at(a);
    MindHeading(a, m);
    Math_SmoothStepToS(&a->shape.rot.y, m.heading, 3, 0x700, 0x100);
    a->world.rot.y = a->shape.rot.y;
    if (!MindStep(a, a->world.rot.y)) {
        speed = 0.0f;
        m.turn = 0;
    }
    a->speedXZ = speed;
}

void MindLarva(EnGoma* g, PlayState*) {
    JediMode_MindWander(&g->actor, 2.0f);
    SkelAnime_Update(&g->skelanime);
}

template <class Enemy> void MindAction(Enemy* enemy, PlayState*) {
    JediMode_MindWander(&enemy->actor, 1.5f);
    enemy->skelAnime.playSpeed = enemy->actor.speedXZ * 0.42f;
    SkelAnime_Update(&enemy->skelAnime);
}

template <class Enemy> void MindWalk(Enemy* enemy, const char* walk) {
    if (enemy->actionFunc != MindAction<Enemy>) {
        MindIdle(enemy);
        Animation_MorphToLoop(&enemy->skelAnime, (AnimationHeader*)walk, -4.0f);
        enemy->actionFunc = MindAction<Enemy>;
    }
}

// Release only actions installed by wandering. Never reset a native attack,
// jump, stun, damage, tag-team transition or death just to change its target.
void ResumeCombat(Actor* a) {
    if (a->id == ACTOR_EN_TEST && ((EnTest*)a)->actionFunc == MindAction<EnTest>) {
        MindIdle((EnTest*)a);
    } else if (a->id == ACTOR_EN_ZF && ((EnZf*)a)->actionFunc == MindAction<EnZf>) {
        MindIdle((EnZf*)a);
    } else if (a->id == ACTOR_EN_WF && ((EnWf*)a)->actionFunc == MindAction<EnWf>) {
        MindIdle((EnWf*)a);
    } else if (a->id == ACTOR_EN_IK && ((EnIk*)a)->actionFunc == MindAction<EnIk>) {
        MindIdle((EnIk*)a);
    } else if (a->id == ACTOR_EN_GOMA && ((EnGoma*)a)->actionFunc == MindLarva) {
        EnGoma_SetupChasePlayer((EnGoma*)a);
    }
}

void UpdateMinds() {
    for (auto it = sMinds.begin(); it != sMinds.end();) {
        Actor* a = it->first;
        auto& m = it->second;
        if (sWorldRuns) {
            ++m.age;
        }
        if (MindAlive(a) && sActive && PowerLevel(POWER_MIND) && m.age < m.duration) {
            ++it;
            continue;
        }
        if (a->update) {
            ResumeCombat(a);
        }
        if (a->update && a->id == ACTOR_EN_SKJ && a->colChkInfo.health) {
            a->speedXZ = 0.0f;
        }
        if (sAlly == a) {
            EndAlliance();
        }
        it = sMinds.erase(it);
    }
    ChooseOpponents();
}

// Grip motion is in the victim's local frame. Distances are fractions of one arm's reach.
enum class GripKind { None, Laugh, Rattle, Limp, Paw, Claw, Blades, Guard };

GripKind GripReaction(s16 id, int level) {
    if (level < 1 || level > 3) {
        return GripKind::None;
    }
    switch (id) {
        case ACTOR_EN_TEST:
            return level >= 2 ? GripKind::Laugh : GripKind::None;
        case ACTOR_EN_SKB:
            return level >= 2 ? GripKind::Rattle : GripKind::None;
        case ACTOR_EN_RD:
            return GripKind::Limp;
        case ACTOR_EN_WF:
            return GripKind::Paw;
        case ACTOR_EN_ZF:
            return GripKind::Claw;
        case ACTOR_EN_GELDB:
            return level == 3 ? GripKind::Blades : GripKind::None;
        case ACTOR_EN_GE2:
            return GripKind::Guard;
        default:
            return GripKind::None;
    }
}

bool GripSkeleton(GripKind kind) {
    return kind == GripKind::Laugh || kind == GripKind::Rattle;
}

int GripHalfUnits(GripKind kind, int level) {
    if (level < 2 || level > 3 || GripSkeleton(kind) || kind == GripKind::Guard || kind == GripKind::None) {
        return 0;
    }
    return 1;
}

struct GripMotion {
    float chest, lean, nod, shake, jaw;
    float knee[2];
    Vec3f wrist[2], blade[2];
};

// Deliberately uneven attacks. Key times are 20 Hz simulation ticks.
// Each side is expressed outward from its own shoulder, then mirrored for the right arm.
void GripFlurry(GripMotion& m, float t) {
    struct Cut {
        Vec3f hand, edge;
    };
    constexpr Cut high = { { 0.41f, 0.71f, 0.19f }, { 0.33f, 0.95f, -0.21f } };
    constexpr Cut hook = { { -0.55f, -0.28f, 0.71f }, { -0.88f, -0.56f, 0.37f } };
    constexpr Cut wide = { { 0.82f, 0.04f, 0.28f }, { 0.83f, 0.28f, 0.58f } };
    constexpr Cut low = { { 0.48f, -0.63f, 0.31f }, { 0.55f, -0.79f, 0.28f } };
    constexpr Cut thrust = { { -0.07f, 0.03f, 0.98f }, { -0.16f, 0.03f, 1.0f } };
    constexpr Cut guard = { { 0.14f, -0.28f, 0.42f }, { -0.25f, 0.68f, 0.84f } };
    constexpr Cut chop = { { -0.04f, -0.67f, 0.66f }, { -0.15f, -0.88f, 0.47f } };
    constexpr Cut backhand = { { 0.69f, 0.49f, 0.47f }, { 0.98f, 0.43f, 0.23f } };
    constexpr Cut cross = { { -0.58f, 0.13f, 0.69f }, { -0.94f, 0.23f, 0.39f } };
    struct Beat {
        float frame;
        Cut arm[2];
        float tilt, lean;
    };
    static constexpr Beat beats[] = {
        { 0, { guard, low }, -18, -4 },    { 5, { high, wide }, -21, 12 },    { 8, { thrust, wide }, 0, 3 },
        { 10, { hook, wide }, 5, -13 },    { 13, { low, high }, -17, -15 },   { 16, { low, thrust }, -2, 1 },
        { 18, { wide, chop }, 7, 13 },     { 21, { cross, low }, 2, -8 },     { 25, { backhand, guard }, -16, 9 },
        { 28, { wide, thrust }, 4, 11 },   { 31, { guard, guard }, -20, -3 }, { 34, { thrust, low }, 3, -11 },
        { 36, { guard, wide }, -10, 0 },   { 40, { high, high }, -23, -5 },   { 43, { thrust, high }, -4, 4 },
        { 45, { chop, thrust }, 8, 11 },   { 47, { low, hook }, 9, 6 },       { 52, { wide, backhand }, -15, -8 },
        { 56, { guard, cross }, 1, 9 },    { 59, { low, wide }, -9, -8 },     { 62, { high, guard }, -17, 7 },
        { 67, { high, low }, -20, 13 },    { 70, { thrust, wide }, 4, -2 },   { 72, { hook, wide }, 3, -14 },
        { 75, { backhand, low }, -10, 8 }, { 78, { wide, thrust }, 3, 11 },   { 80, { guard, low }, -18, -4 }
    };
    const float frame = fmodf(t * 20.0f, 80.0f);
    int k = 1;
    while (beats[k].frame < frame)
        ++k;
    const Beat &a = beats[k - 1], &b = beats[k];
    const float f = (frame - a.frame) / (b.frame - a.frame);
    const float w = f * f * (3.0f - 2.0f * f);
    auto mix = [w](Vec3f a, Vec3f b) { return Add(a, Add(b, a, -1.0f), w); };
    // Let the blades travel in broad arcs between two bursts of directed cuts.
    const float cycle = fmodf(frame + 1.0f, 40.0f);
    const float arc = std::clamp(std::min(cycle / 6.0f, (23.0f - cycle) / 6.0f), 0.0f, 1.0f);
    const float flow = 0.16f + 0.84f * arc * arc * (3.0f - 2.0f * arc);
    const float spin = frame * (6.2831853f / 80.0f);
    m.chest = a.tilt + (b.tilt - a.tilt) * w;
    m.lean = a.lean + (b.lean - a.lean) * w;
    m.chest += (-12.0f + 6.5f * sinf(6.0f * spin) - m.chest) * flow;
    m.lean += (10.0f * sinf(5.0f * spin) - m.lean) * flow;
    for (int i = 0; i < 2; ++i) {
        m.wrist[i] = mix(a.arm[i].hand, b.arm[i].hand);
        m.blade[i] = mix(a.arm[i].edge, b.arm[i].edge);
        const float phase = spin * 6.0f + (i ? 2.65f : -0.32f) + (i ? 0.48f : -0.39f) * sinf(3.0f * spin);
        const float wind = cosf(phase);
        const Vec3f sweep = { 0.12f + 0.57f * wind, 0.51f * sinf(phase) - 0.08f, 0.66f - 0.18f * wind };
        const Vec3f edge = { 0.2f + 0.91f * cosf(phase - 0.48f), 0.95f * sinf(phase - 0.48f), 0.58f - 0.35f * wind };
        m.wrist[i] = Add(m.wrist[i], Add(sweep, m.wrist[i], -1.0f), flow);
        m.blade[i] = Add(m.blade[i], Add(edge, m.blade[i], -1.0f), flow);
        // Push the low part of each sweep forward so the hilt clears the thigh.
        const float lowReach = std::clamp((-m.wrist[i].y - 0.12f) * 2.3f, 0.0f, 1.0f);
        m.wrist[i].z += 0.22f * lowReach;
        m.wrist[i].y += (i ? 0.16f : 0.18f) * lowReach;
        m.blade[i].z += 0.18f * lowReach;
        // With the fist turned forward, leave space for the curved guard on the return.
        Vec3f& h = m.wrist[i];
        // Arc the left hilt above the raised knee as the jab comes back.
        if (i) {
            const float lift = std::max(0.0f, 1.0f - fabsf(frame - 31.5f) / 4.0f);
            h.y += 0.18f * lift * lift * (3.0f - 2.0f * lift);
        }
        const float clearance = 0.91f - 0.43f * std::max(0.0f, h.x);
        h.z = std::max(h.z, std::min(clearance, sqrtf(std::max(0.0f, 0.965f - h.x * h.x - h.y * h.y))));
        if (!i) {
            m.wrist[i].x *= -1.0f;
            m.blade[i].x *= -1.0f;
        }
    }
}

GripMotion SampleGrip(GripKind kind, float t, bool raised) {
    GripMotion m{};
    const float breath = sinf(4.2f * t), sway = sinf(3.1f * t);
    const float startled = expf(-6.0f * t);
    const float rattle = sinf(32.0f * t) * (0.73f + 0.27f * sinf(7.2f * t));

    m.chest = -9.0f + 3.0f * breath;
    m.lean = 4.0f * sway;
    m.nod = -13.0f - 12.0f * startled + 5.0f * sinf(t * 10.0f);
    m.shake = 8.0f * sinf(8.0f * t);
    if (kind == GripKind::Limp) {
        m.chest = (raised ? 8.0f : 3.0f) + 1.5f * breath;
        m.lean = 3.0f + 2.0f * sway;
        m.nod = (raised ? 10.0f : 5.0f) + 3.0f * sinf(3.0f * t - 0.6f);
        m.shake = 4.0f * sway;
    } else if (kind == GripKind::Laugh) {
        // NA_SE_EN_STAL_WARAU starts on tick 2 of 40. Follow the recorded bursts and their decay.
        static constexpr float open[40] = { 0,    0,    .08f, .37f, .56f, .86f, 1,    .44f, .12f, 0,
                                            .04f, .36f, .78f, .73f, .18f, 0,    .09f, .42f, .59f, .34f,
                                            .05f, 0,    .11f, .41f, .45f, .11f, 0,    .07f, .28f, .19f,
                                            .04f, 0,    0,    0,    0,    0,    0,    0,    0,    0 };
        const int tick = (int)lroundf(t / kTick) % 40;
        const float laugh = 0.25f * open[(tick + 39) % 40] + 0.5f * open[tick] + 0.25f * open[(tick + 1) % 40];
        m.jaw = -4.0f + 19.0f * open[tick];
        m.chest = -8.0f - 5.0f * laugh;
        m.nod = -12.0f - 15.0f * laugh;
        m.shake = 8.0f * sway;
    } else if (kind == GripKind::Rattle) {
        m.chest = 6.0f * rattle;
        m.lean = 7.0f * rattle;
        m.nod = 11.0f * rattle;
        m.shake = 12.0f * sinf(t * 27.0f);
    } else if (kind == GripKind::Blades) {
        GripFlurry(m, t);
        m.nod = -11.0f - 19.0f * startled - 0.6f * m.chest;
        m.shake = 6.0f * sinf(12.0f * t);
    }
    for (int i = 0; i < 2; ++i) {
        const float sign = i ? 1.0f : -1.0f;
        const float base = t * (i ? 12.0f : 11.3f) + i * 2.8f + 0.35f * sinf(5.0f * t);
        const float pull = 0.5f + 0.5f * sinf(base);
        m.knee[i] = !raised                  ? 0.0f
                    : kind == GripKind::Limp ? 6.0f + sign * 3.0f * sway
                                             : 16.0f + 13.0f * sinf(base * 0.65f);
        if (kind == GripKind::Paw || (kind == GripKind::Claw && i == 1)) {
            // Draw the paw up, rake down, then lift it clear on the way back.
            const float lift = std::max(0.0f, cosf(base));
            if (kind == GripKind::Paw) {
                m.wrist[i] = { sign * (0.33f + lift * 0.13f), -0.55f + pull * 0.34f, 0.27f + 0.18f * lift };
                m.blade[i] = { -sign * 0.58f, 0.84f - 0.52f * pull, -0.46f };
            } else {
                m.wrist[i] = { sign * (0.20f + lift * 0.10f), -0.53f + pull * 0.26f, 0.24f + 0.11f * lift };
                m.blade[i] = { -sign * 0.47f, 0.78f, -0.45f };
            }
        } else if (kind == GripKind::Blades) {
            continue;
        } else if (kind == GripKind::Limp) {
            m.wrist[i] = { sign * 0.12f + 0.07f * sinf(3.1f * t - 0.7f), -0.98f, 0.07f + 0.08f * breath };
        } else {
            const float jiggle = kind == GripKind::Rattle ? 0.13f * rattle : 0.035f * breath;
            m.wrist[i] = { sign * (0.38f + jiggle), -0.61f + jiggle, 0.54f };
        }
    }
    return m;
}

// Solve in model space so long forearms and short upper arms stay connected during a reach.
Vec3f GripElbow(Vec3f reach, Vec3f pole, float upper, float lower) {
    const Vec3f dir = Scaled(reach, 1.0f);
    const float length = std::clamp(sqrtf(Dot(reach, reach)), fabsf(upper - lower) + 0.001f, upper + lower - 0.001f);
    const float along = (upper * upper + length * length - lower * lower) * 0.5f / length;
    const float out = sqrtf(std::max(0.0f, upper * upper - along * along));
    return Add(Scaled(dir, along), Scaled(Add(pole, dir, -Dot(pole, dir)), out));
}

struct GripRig {
    SkelAnime* skel;
    const char* stand;
    int torso, head;
    int arms[2][3], legs[2][2];
};

GripRig GripRigFor(Actor* a) {
    switch (a->id) {
        case ACTOR_EN_ZF:
            return { &((EnZf*)a)->skelAnime,
                     gZfCryingAnim,
                     ENZF_LIMB_UPPER_BODY_ROOT,
                     ENZF_LIMB_HEAD_ROOT,
                     { { ENZF_LIMB_RIGHT_UPPER_ARM_ROOT, ENZF_LIMB_RIGHT_FOREARM_ROOT, ENZF_LIMB_SWORD_ROOT },
                       { ENZF_LIMB_LEFT_UPPER_ARM_ROOT, ENZF_LIMB_LEFT_FOREARM_ROOT, ENZF_LIMB_LEFT_HAND_ROOT } },
                     { { ENZF_LIMB_RIGHT_THIGH_ROOT, ENZF_LIMB_RIGHT_SHIN_ROOT },
                       { ENZF_LIMB_LEFT_THIGH_ROOT, ENZF_LIMB_LEFT_SHIN_ROOT } } };
        case ACTOR_EN_WF:
            return { &((EnWf*)a)->skelAnime,
                     gWolfosWaitingAnim,
                     WOLFOS_LIMB_THORAX,
                     WOLFOS_LIMB_HEAD_ROOT,
                     { { WOLFOS_LIMB_FRONT_RIGHT_UPPER_LEG, WOLFOS_LIMB_FRONT_RIGHT_LOWER_LEG,
                         WOLFOS_LIMB_FRONT_RIGHT_CLAW },
                       { WOLFOS_LIMB_FRONT_LEFT_UPPER_LEG, WOLFOS_LIMB_FRONT_LEFT_LOWER_LEG,
                         WOLFOS_LIMB_FRONT_LEFT_CLAW } },
                     { { WOLFOS_LIMB_BACK_RIGHT_THIGH, WOLFOS_LIMB_BACK_RIGHT_SHIN },
                       { WOLFOS_LIMB_BACK_LEFT_THIGH, WOLFOS_LIMB_BACK_LEFT_SHIN } } };
        case ACTOR_EN_RD:
            return { &((EnRd*)a)->skelAnime, gGibdoRedeadIdleAnim, 12, 23, {}, {} };
        case ACTOR_EN_GELDB:
            return { &((EnGeldB*)a)->skelAnime,
                     gGerudoRedNeutralAnim,
                     GELDB_LIMB_TORSO,
                     GELDB_LIMB_NECK,
                     { { GELDB_LIMB_R_UPPER_ARM, GELDB_LIMB_R_FOREARM, GELDB_LIMB_R_WRIST },
                       { GELDB_LIMB_L_UPPER_ARM, GELDB_LIMB_L_FOREARM, GELDB_LIMB_L_WRIST } },
                     { { GELDB_LIMB_R_THIGH, GELDB_LIMB_R_SHIN }, { GELDB_LIMB_L_THIGH, GELDB_LIMB_L_SHIN } } };
        case ACTOR_EN_TEST:
            return { &((EnTest*)a)->skelAnime,
                     gStalfosMiddleGuardAnim,
                     STALFOS_LIMB_UPPERBODY_ROOT,
                     STALFOS_LIMB_HEAD_ROOT,
                     {},
                     { { STALFOS_LIMB_THIGH_R_ROOT, STALFOS_LIMB_LOWERLEG_R_ROOT },
                       { STALFOS_LIMB_THIGH_L_ROOT, STALFOS_LIMB_LOWERLEG_L_ROOT } } };
        case ACTOR_EN_SKB:
            return { &((EnSkb*)a)->skelAnime, gStalchildWalkingAnim, 1, 11, {}, {} };
        default:
            return {};
    }
}

struct ForceHold {
    Actor* target = nullptr;
    GripKind kind = GripKind::None;
    int level = 0, age = 0, nextDamage = 20;
    u32 culling = 0;
    Vec3f anchor{}, velocity{}, neck{};
    GripRig rig{};
    Vec3s entry[64]{}, neutral[64]{};
    int parent[64]{};
    Quat handFrame[2]{};
};
ForceHold sGrip;

// Four 20 Hz poses cover the lifetime of Academy's 120 ms hand and neck puffs.
struct GripSource {
    Vec3f hand, neck;
    float neckUnit;
    u32 frame;
    bool valid;
};
GripSource sGripTrail[4]{};

// Native enemy HP is integral. Keep unpaid halves with the actor across releases.
std::unordered_set<Actor*> sGripHalf;

struct GripSounds {
    u16 pickup, hurt;
};

GripSounds GripVoice(GripKind kind) {
    switch (kind) {
        case GripKind::Paw:
            return { NA_SE_EN_WOLFOS_APPEAR, NA_SE_EN_WOLFOS_DAMAGE };
        case GripKind::Claw:
            return { NA_SE_EN_RIZA_CRY, NA_SE_EN_RIZA_DAMAGE };
        case GripKind::Limp:
            return { NA_SE_EN_REDEAD_ATTACK, NA_SE_EN_REDEAD_DAMAGE };
        case GripKind::Blades:
            return { NA_SE_EN_GERUDOFT_BREATH, NA_SE_EN_GERUDOFT_DAMAGE };
        case GripKind::Laugh:
            return { NA_SE_EN_STAL_WARAU, 0 };
        case GripKind::Rattle:
            return { NA_SE_EN_STALKID_WALK, 0 };
        default:
            return {};
    }
}

void PlayGripSound(Actor* a, bool hurt) {
    if (sGrip.level < 2) {
        return;
    }
    const auto voice = GripVoice(sGrip.kind);
    if (sGrip.kind == GripKind::Rattle) {
        // The walking clack has no weapon swing. The mixer retains pointers to pitch and gain.
        static constexpr int beats[] = { 0, 3, 6, 10 };
        static float pitch[] = { 1.0f, 1.08f, 0.955f, 1.04f };
        static float gain[] = { 1.0f, 0.72f, 0.88f, 0.65f };
        if (!sGrip.age) {
            Audio_StopSfxByPosAndId(&a->projectedPos, NA_SE_EN_STALKID_ATTACK);
        }
        for (int i = 0; i < 4; ++i) {
            if (sGrip.age % 14 == beats[i]) {
                Audio_StopSfxByPosAndId(&a->projectedPos, voice.pickup);
                Audio_PlaySfxGeneral(voice.pickup, &a->projectedPos, 4, &pitch[i], &gain[i], &gSfxDefaultReverb);
            }
        }
    } else if (sGrip.kind == GripKind::Laugh) {
        if (sGrip.age % 40 == 2) {
            Audio_PlayActorSound2(a, voice.pickup);
        }
    } else if (voice.hurt && (hurt || !sGrip.age)) {
        Audio_StopSfxByPosAndId(&a->projectedPos, voice.pickup);
        Audio_StopSfxByPosAndId(&a->projectedPos, voice.hurt);
        Audio_PlayActorSound2(a, hurt ? voice.hurt : voice.pickup);
    }
}

// Match the game's ZYX limb rotations, including the helper joints on reptile skeletons.
struct GripJoints {
    Vec3f pos[64]{};
    Quat rot[64]{ { 1, 0, 0, 0 } };

    void Read() {
        const SkelAnime& skel = *sGrip.rig.skel;
        for (int i = 1; i < skel.limbCount; ++i) {
            const int p = sGrip.parent[i];
            const Vec3s j = ((StandardLimb*)skel.skeleton[i - 1])->jointPos;
            const Vec3s v = skel.jointTable[i];
            const s16 r[] = { v.x, v.y, v.z };
            rot[i] = Mul(rot[p], FromEuler(r));
            pos[i] = Add(pos[p], Rotated(rot[p], { (float)j.x, (float)j.y, (float)j.z }));
        }
    }

    void TurnJoint(int i, Quat q) {
        if (!i) {
            return;
        }
        sGrip.rig.skel->jointTable[i] = ToEuler(Mul(Back(rot[sGrip.parent[i]]), Mul(q, rot[i])));
    }

    void Tilt(int i, float x, float y, float z) {
        constexpr float unit = 32768.0f / 180.0f;
        const s16 r[] = { (s16)(x * unit), (s16)(y * unit), (s16)(z * unit) };
        TurnJoint(i, FromEuler(r));
    }

    // Aim the bone in model space first, then turn about its own length.
    // This lets a crouched thigh straighten without carrying its old roll into the boot.
    void Point(int joint, int tip, Vec3f direction, float toe = 0.0f) {
        if (!joint || joint >= sGrip.rig.skel->limbCount || tip >= sGrip.rig.skel->limbCount)
            return;
        const Vec3f along = tip ? Add(pos[tip], pos[joint], -1.0f) : Rotated(rot[joint], { 1, 0, 0 });
        if (Dot(along, along) < 0.01f)
            return;
        const Vec3f dir = Scaled(direction, 1.0f);
        const Quat aim = Arc(along, dir);
        const Vec3f oldSide = Rotated(Mul(aim, rot[joint]), { 0, 0, 1 });
        const Vec3f side = { 1, 0, -toe };
        const Quat roll = Arc(Add(oldSide, dir, -Dot(oldSide, dir)), Add(side, dir, -Dot(side, dir)));
        TurnJoint(joint, Mul(roll, aim));
        Read();
    }

    void SuspendTorso(float t) {
        const auto& rig = sGrip.rig;
        const float sway = 0.042f * sinf(3.1f * t);
        if (sGrip.kind == GripKind::Paw) {
            // Wolfos has a long, normally horizontal thorax. Lift it through the shoulders.
            Point(rig.torso, rig.head, { sway, 1.0f, 0.19f + 0.04f * sinf(3.7f * t) });
            Tilt(rig.head, -12.0f + 5.0f * sinf(9.0f * t), 6.0f * sinf(8.0f * t), 0.0f);
        } else if (sGrip.kind == GripKind::Claw) {
            Point(ENZF_LIMB_BODY_ROOT, rig.torso, { sway, 1.0f, 0.02f });
            // Keep the tail behind the hips and the scabbard outside the left thigh.
            Point(ENZF_LIMB_TAIL_BASE_ROOT, ENZF_LIMB_TAIL_TIP_ROOT, { 0, 0.08f, -1.0f });
            Point(ENZF_LIMB_TAIL_TIP_ROOT, 0, { sway, 0.38f, -1.0f });
            Point(ENZF_LIMB_SCABBARD_ROOT, 0, { 0.75f, -0.5f, -0.91f });
            Point(rig.torso, ENZF_LIMB_NECK_ROOT, { sway, 1.0f, 0.10f });
            Point(ENZF_LIMB_NECK_ROOT, rig.head, { 0, 1.0f, 0.17f + 0.05f * sinf(4.8f * t) });
            Point(rig.head, 0, { 0.12f * sinf(6.4f * t), 0.54f + 0.08f * sinf(9.6f * t), 1.0f });
        } else if (sGrip.kind == GripKind::Limp) {
            Point(13, 14, { sway, 1.0f, -0.04f });
            Point(14, rig.head, { sway, 1.0f, 0.02f });
            Tilt(rig.head, -47.0f + 2.5f * sinf(3.5f * t), 2.5f * sinf(3.0f * t), 0.0f);
        }
        Read();
    }

    void HangLeg(int side, float t) {
        const auto kind = sGrip.kind;
        const int thigh = sGrip.rig.legs[side][0], shin = sGrip.rig.legs[side][1];
        const int ankle = shin + 1;
        const float sign = side ? 1.0f : -1.0f;
        const float swing = 0.065f * sinf(3.6f * t + sign * 0.8f);
        const float outward = sign * (kind == GripKind::Claw ? 0.16f : 0.095f);
        const float toe = sign * (kind == GripKind::Laugh ? 0.35f : 0.19f);
        if (kind == GripKind::Paw) {
            Point(thigh, shin, { outward, -1.0f, 0.34f + swing }, toe);
            Point(shin, ankle, { outward * .4f, -1.0f, -0.34f + swing }, toe);
            Point(ankle, ankle + 1, { 0, -1.0f, 0.16f + swing }, toe);
            Point(ankle + 1, 0, { toe, -0.64f, 0.72f }, toe);
        } else {
            Point(thigh, shin, { outward, -1.0f, 0.075f + swing }, toe);
            Point(shin, ankle, { outward * 0.25f, -1.0f, -0.13f + swing }, toe);
            const int foot = kind == GripKind::Laugh ? ankle + 2 : ankle;
            Point(foot, 0, { toe, -0.58f + swing, 0.77f }, toe);
        }
    }

    void Arm(int side, const GripMotion& m) {
        const auto& rig = sGrip.rig;
        const auto& arm = rig.arms[side];
        const int shoulder = arm[0], elbow = arm[1], wrist = arm[2];
        if (!shoulder || !elbow || !wrist) {
            return;
        }
        Vec3f one = Add(pos[elbow], pos[shoulder], -1.0f), two = Add(pos[wrist], pos[elbow], -1.0f);
        const float upper = sqrtf(Dot(one, one)), lower = sqrtf(Dot(two, two));
        if (upper < 1.0f || lower < 1.0f) {
            return;
        }
        const bool paw = sGrip.kind == GripKind::Paw || (sGrip.kind == GripKind::Claw && side == 1);
        const float sign = pos[shoulder].x >= pos[rig.head].x ? 1.0f : -1.0f;
        Vec3f offset = m.wrist[side];
        offset.x *= side ? sign : -sign;
        const Vec3f goal = Add(paw ? pos[rig.head] : pos[shoulder], offset, upper + lower);
        const Vec3f reach = Add(goal, pos[shoulder], -1.0f);
        const Vec3f pole = { sign * (paw ? 0.8f : 0.5f), -1.0f, paw ? 0.55f : -0.5f };
        const Vec3f bend = GripElbow(reach, pole, upper, lower);
        const Quat fore = Mul(Arc(two, Add(reach, bend, -1.0f)), rot[elbow]);
        TurnJoint(shoulder, Arc(one, bend));
        Read();
        TurnJoint(elbow, Mul(fore, Back(rot[elbow])));
        if (paw) {
            Read();
            Vec3f dir = m.blade[side];
            dir.x *= side ? sign : -sign;
            const Vec3f axis = sGrip.kind == GripKind::Paw ? Vec3f{ 1, 0.5f, 0 } : Vec3f{ 1, 0, 0 };
            TurnJoint(wrist, Arc(Rotated(rot[wrist], axis), dir));
        } else if (sGrip.kind == GripKind::Blades) {
            Read();
            const int blade = side ? GELDB_LIMB_L_SWORD : GELDB_LIMB_R_SWORD;
            Vec3f dir = m.blade[side];
            dir.x *= side ? sign : -sign;
            // X runs from the wrist into the fist. The blade points down local Y.
            // Keep its aim and roll the grip around the hilt to face away from the elbow.
            const Vec3f aim = Scaled(dir, 1.0f);
            const Vec3f forearm = Scaled(Add(pos[wrist], pos[elbow], -1.0f), 1.0f);
            auto& last = sGrip.handFrame[side];
            const bool first = (last.w == 0 && last.x == 0 && last.y == 0 && last.z == 0);
            const Quat start = first ? rot[blade] : last;
            const Quat aligned = Mul(Arc(Rotated(start, { 0, -1, 0 }), aim), start);
            const Vec3f across = Rotated(aligned, { 1, 0, 0 });
            const float x = Dot(across, forearm), y = Dot(Cross(across, forearm), aim);
            // During a straight jab the forearm is almost parallel to the sword.
            // Carry the preceding orientation through this point to avoid a sudden half-turn.
            const float step = first ? 3.141593f : std::clamp(4.0f * sqrtf(x * x + y * y), 0.50f, 1.04f);
            const float delta = atan2f(y, x);
            const float limit = std::max(step, fabsf(delta) - 1.50f);
            const float half = 0.5f * std::clamp(delta, -limit, limit);
            const float sn = sinf(half);
            const Quat roll = { cosf(half), sn * aim.x, sn * aim.y, sn * aim.z };
            last = Mul(roll, aligned);
            const float norm = sqrtf(last.w * last.w + last.x * last.x + last.y * last.y + last.z * last.z);
            last = { last.w / norm, last.x / norm, last.y / norm, last.z / norm };
            TurnJoint(wrist, Mul(last, Back(rot[blade])));
        }
    }
};

bool PrepareGripRig(Actor* a) {
    auto& r = sGrip.rig;
    r = GripRigFor(a);
    if (!r.skel || !r.skel->skeleton || !r.skel->jointTable || r.skel->limbCount < 2 || r.skel->limbCount > 64) {
        return false;
    }
    const int n = r.skel->limbCount;
    for (int i = 1; i < n; ++i) {
        auto* limb = (StandardLimb*)r.skel->skeleton[i - 1];
        if (!limb || (i > 1 && !sGrip.parent[i])) {
            return false;
        }
        if (limb->child != 0xFF && limb->child + 1 < n) {
            sGrip.parent[limb->child + 1] = i;
        }
        if (limb->sibling != 0xFF && limb->sibling + 1 < n) {
            sGrip.parent[limb->sibling + 1] = sGrip.parent[i];
        }
    }
    std::copy_n(r.skel->jointTable, n, sGrip.entry);
    SkelAnime_GetFrameData((AnimationHeader*)r.stand, 0, n, sGrip.neutral);
    if (a->id == ACTOR_EN_RD) {
        if (n != 26) {
            return false;
        }
        // Both undead share the same skeleton. The shoulder pivot follows the collarbone.
        for (int side = 0; side < 2; ++side) {
            r.legs[side][0] = 3 + 5 * side;
            r.legs[side][1] = 4 + 5 * side;
            for (int k = 0; k < 3; ++k) {
                r.arms[side][k] = 16 + 4 * side + k;
            }
        }
    }
    return true;
}

void PoseGrip() {
    auto& r = sGrip.rig;
    const auto kind = sGrip.kind;
    const float t = (float)sGrip.age * kTick;
    const auto m = SampleGrip(kind, t, sGrip.level > 1);
    auto* table = r.skel->jointTable;
    const int n = r.skel->limbCount;
    std::copy_n(sGrip.neutral, n, table);
    GripJoints joints;
    joints.Read();
    const bool hanging = sGrip.level > 1 && (kind == GripKind::Claw || kind == GripKind::Paw || kind == GripKind::Limp);
    if (hanging) {
        joints.SuspendTorso(t);
        // Hold the base of the skull steady while the body swings below it.
        const Vec3f offset = Add(joints.pos[1], joints.pos[r.head], -1.0f);
        table[0].x += (s16)lroundf(offset.x);
        table[0].z += (s16)lroundf(offset.z);
    } else {
        joints.Tilt(r.torso, m.chest, kind == GripKind::Blades ? 30.0f : 0.0f, m.lean);
        joints.Read();
        joints.Tilt(r.head, m.nod, m.shake - (kind == GripKind::Blades ? 24.0f : 0.0f), 0);
    }
    if (kind == GripKind::Laugh) {
        // The hinge follows the skull's lateral axis, even during a head turn.
        joints.Read();
        const s16 delta[] = { 0, 0, (s16)lroundf(m.jaw * (32768.0f / 180.0f)) };
        const Quat skull = joints.rot[r.head];
        joints.TurnJoint(STALFOS_LIMB_JAW_ROOT, Mul(skull, Mul(FromEuler(delta), Back(skull))));
    } else if (kind == GripKind::Rattle) {
        joints.Tilt(13, m.shake, 0, 2.0f * m.lean);
        joints.Tilt(16, -m.shake, 0, -2.0f * m.lean);
    }
    for (int i = 0; i < 2; ++i) {
        joints.Read();
        joints.Arm(i, m);
        if (sGrip.level > 1 && (kind == GripKind::Paw || kind == GripKind::Claw || kind == GripKind::Laugh)) {
            joints.Read();
            joints.HangLeg(i, t);
        } else if (sGrip.level > 1) {
            joints.Read();
            joints.Tilt(r.legs[i][0], -m.knee[i], 0, 0);
            joints.Read();
            joints.Tilt(r.legs[i][1], 1.4f * m.knee[i], 0, 0);
        }
    }
    if (sGrip.level > 1) {
        // The straight legs extend below the floor of the original crouch.
        if (kind == GripKind::Paw)
            table[0].y += 1650;
        if (kind == GripKind::Claw)
            table[0].y += 1400;
        if (kind == GripKind::Laugh)
            table[0].y += 1150;
    }
    const float weight = std::min(1.0f, t / 0.25f);
    SkelAnime_InterpFrameTable(n, table, sGrip.entry, table, weight * weight * (3.0f - 2.0f * weight));

    // Each rig's head pivot is at the neck. Root translation comes from the final blended pose.
    joints.Read();
    const Actor* a = sGrip.target;
    Vec3f neck = Add(joints.pos[r.head], joints.pos[1], -1.0f);
    neck.x += table[0].x;
    neck.y += table[0].y;
    neck.z += table[0].z;
    const auto& rot = a->shape.rot;
    MtxF model;
    SkinMatrix_SetTranslateRotateYXZScale(&model, a->scale.x, a->scale.y, a->scale.z, rot.x, rot.y, rot.z,
                                          a->world.pos.x, a->world.pos.y + a->shape.yOffset * a->scale.y,
                                          a->world.pos.z);
    SkinMatrix_Vec3fMtxFMultXYZ(&model, &neck, &sGrip.neck);
}

bool GripReady(Actor* a, GripKind kind, int level) {
    if (kind == GripKind::None || !a || a->init || !a->draw || !a->update ||
        GET_PLAYER(gPlayState)->actor.parent == a || FindThrown(a) || sMinds.count(a)) {
        return false;
    }
    if (kind == GripKind::Guard) {
        auto action = ((EnGe2*)a)->actionFunc;
        return (a->params & 0xFF) <= 1 && a->update == EnGe2_Update &&
               (action == EnGe2_Walk || action == EnGe2_AboutTurn || action == EnGe2_TurnPlayerSpotted ||
                action == EnGe2_Stand);
    }
    if (a->category != ACTORCAT_ENEMY || !a->colChkInfo.health || !(a->flags & ACTOR_FLAG_ATTENTION_ENABLED) ||
        (level == 1 && !(a->bgCheckFlags & BGCHECKFLAG_GROUND))) {
        return false;
    }
    if (kind == GripKind::Blades) {
        const auto* thief = (EnGeldB*)a;
        return thief->action >= 5 && thief->action != 15 && thief->spinAttackState < 2 && !thief->invisible;
    }
    if (kind == GripKind::Rattle) {
        const int state = ((EnSkb*)a)->actionState;
        return state >= 3 && state <= 5;
    }
    return MindReady(a);
}

void GripRecover(Actor* a) {
    switch (a->id) {
        case ACTOR_EN_ZF:
            MindIdle((EnZf*)a);
            break;
        case ACTOR_EN_WF:
            MindIdle((EnWf*)a);
            break;
        case ACTOR_EN_TEST:
            MindIdle((EnTest*)a);
            break;
        case ACTOR_EN_SKB:
            ((EnSkb*)a)->setColliderAT = 0;
            func_80AFD0A4((EnSkb*)a);
            break;
        case ACTOR_EN_RD:
            EnRd_SetupIdle((EnRd*)a);
            break;
        case ACTOR_EN_GELDB:
            EnGeldB_SetupReady((EnGeldB*)a);
            break;
    }
}

void StopGrip(bool fling) {
    Actor* a = sGrip.target;
    if (!a) {
        return;
    }
    if (sCast && sCast == Find("BOTH_FORCEGRIP_HOLD")) {
        sCast = Find("BOTH_FORCEGRIP_RELEASE");
        sCastFrame = 0;
        sCastHold = 2;
    }
    a->flags = (a->flags & ~ACTOR_FLAG_UPDATE_CULLING_DISABLED) | sGrip.culling;
    if (sGrip.level > 1 && sGrip.age > 0) {
        Audio_StopSfxByPosAndId(&a->projectedPos, GripVoice(sGrip.kind).pickup);
    }
    if (a->update && a->colChkInfo.health) {
        Thrown* drop = nullptr;
        if (fling && sGrip.level > 1 && sGrip.age && !(a->bgCheckFlags & BGCHECKFLAG_GROUND)) {
            if (Thrown* t = FindThrown(nullptr)) {
                t->actor = a;
                t->kind = LIVING;
                t->age = 0;
                t->down = 10 * sGrip.level;
                t->flier = false;
                t->fromGrip = true;
                t->culling = sGrip.culling;
                t->radius = std::clamp((float)a->colChkInfo.cylRadius, 12.0f, 32.0f);
                drop = t;
                t->contact = 0;
                t->skeleton = sGrip.rig.skel;
                std::copy_n(t->skeleton->jointTable, t->skeleton->limbCount, t->pose);
                t->vel = sGrip.velocity;
                if (Dot(t->vel, t->vel) > 500.0f * 500.0f) {
                    t->vel = Scaled(t->vel, 500.0f);
                }
                a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
            }
        }
        GripRecover(a);
        if (drop) {
            // Idle setup can overwrite the table or save the suspended pose for a later morph.
            drop->skeleton->morphWeight = 0.0f;
            std::copy_n(drop->pose, drop->skeleton->limbCount, drop->skeleton->jointTable);
        }
    }
    sGrip = {};
}

void ForceGrip(Player* p) {
    const int level = PowerLevel(POWER_GRIP);
    if (!level || sGrip.target || TooBusy() || sCastHold || sCastWait > 0.0f || sZap || sHealUnlit || sThrow != HELD) {
        return;
    }
    float reach = 512.0f * kUnit;
    Actor* a = Target(p);
    if (!a) {
        a = Ahead(p, reach);
    }
    const auto kind = a ? GripReaction(a->id, level) : GripKind::None;
    if (!GripReady(a, kind, level)) {
        return;
    }
    Vec3f eye = Eyes(p), aim = Middle(a);
    if (Math_Vec3f_DistXYZ(&eye, &aim) > 512.0f * kUnit || !ClearSight(eye, aim)) {
        return;
    }
    sGrip = {};
    if ((kind != GripKind::Guard && !PrepareGripRig(a)) || !SpendForce(20.0f, 26.0f)) {
        sGrip = {};
        return;
    }
    StopHeal();
    sProtect = false;
    Cast(p, level == 1 || kind == GripKind::Guard ? "BOTH_FORCEGRIP1" : "BOTH_FORCEGRIP_HOLD", false);
    sCastHold = 5;
    sCastWait = 500.0f;
    if (kind == GripKind::Guard) {
        // Follow EnGe2's ordinary hit path, including her own recovery and capture checks.
        auto& collider = ((EnGe2*)a)->collider;
        collider.info.acHitInfo = nullptr;
        collider.base.acFlags |= AC_HIT;
        return;
    }
    sGripCry.erase(a);
    sGrip.target = a;
    sGrip.level = level;
    sGrip.kind = kind;
    sGrip.anchor = a->world.pos;
    sGrip.anchor.y += 48.0f * kUnit;
    sGrip.culling = a->flags & ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    a->speedXZ = 0;
    a->velocity = {};
    switch (kind) {
        case GripKind::Laugh:
            ((EnTest*)a)->meleeWeaponState = 0;
            ((EnTest*)a)->headRot = {};
            break;
        case GripKind::Rattle:
            ((EnSkb*)a)->setColliderAT = 0;
            break;
        case GripKind::Limp:
            ((EnRd*)a)->upperBodyYRotation = ((EnRd*)a)->headYRotation = 0;
            break;
        case GripKind::Paw:
            ((EnWf*)a)->slashStatus = 0;
            ((EnWf*)a)->unk_4D4 = {};
            break;
        case GripKind::Claw:
            ((EnZf*)a)->headRot = 0;
            break;
        case GripKind::Blades: {
            auto* thief = (EnGeldB*)a;
            thief->headRot = {};
            thief->meleeWeaponState = -1;
            break;
        }
        default:
            break;
    }
}

void KeepGripping(bool held) {
    if (!sGrip.target) {
        return;
    }
    if (PowerLevel(POWER_GRIP) != sGrip.level || !sGrip.target->update || !sGrip.target->colChkInfo.health ||
        TooBusy() || sForce < 1.0f || (sGrip.level > 1 && !held)) {
        StopGrip(true);
    } else if (sGrip.level > 1) {
        sCastHold = 2;
        sCastWait = std::max(sCastWait, 100.0f);
        if (sCast && sCast == Find("BOTH_FORCEGRIP_HOLD")) {
            sCastFrame = std::min(sCastFrame, (float)(sCast->frames - 1) - sCast->fps / 20.0f);
        }
    }
}

// A killing hit must run the native defeat and drop code.
bool GripDamage(Actor* a) {
    // Pickup is tick zero. Interpolated display frames never advance this clock.
    const bool due = sGrip.level > 1 && sGrip.age >= sGrip.nextDamage;
    PlayGripSound(a, due);
    if (!due) {
        return false;
    }
    sGrip.nextDamage = sGrip.age + (int)roundf(Between(25.0f, 35.0f));
    SpendForce(3.0f, 0.0f);
    const int halves = GripHalfUnits(sGrip.kind, sGrip.level);
    if (!halves) {
        return false;
    }
    const int total = halves + (int)sGripHalf.erase(a);
    if (total & 1) {
        sGripHalf.insert(a);
    }
    const int damage = total / 2;
    if (a->colChkInfo.health > damage) {
        a->colChkInfo.health -= damage;
        Actor_SetColorFilter(a, 0x4000, 0xA0, 0, 3);
        return false;
    }
    ColliderCylinder* body = nullptr;
    switch (a->id) {
        case ACTOR_EN_WF:
            body = &((EnWf*)a)->colliderCylinderBody;
            break;
        case ACTOR_EN_ZF:
            body = &((EnZf*)a)->bodyCollider;
            break;
        case ACTOR_EN_RD:
            body = &((EnRd*)a)->collider;
            break;
        case ACTOR_EN_GELDB:
            body = &((EnGeldB*)a)->bodyCollider;
            break;
        default:
            return false;
    }
    StopGrip(false);
    body->info.acHitInfo = nullptr;
    body->base.acFlags |= AC_HIT;
    a->colChkInfo.damage = (u8)damage;
    a->colChkInfo.damageEffect = a->id == ACTOR_EN_RD ? 0xF : 0;
    return true;
}

bool MoveGrip(Actor* a) {
    Player* p = GET_PLAYER(gPlayState);
    Vec3f from = sLeftHand, eye = Eyes(p);
    if (!sPoseValid || Math_Vec3f_DistXYZ(&from, &eye) > 80.0f) {
        from = eye;
    }
    const Vec3f focus = Middle(a);
    const Vec3f ray = Add(focus, from, -1);
    const float dist = sqrtf(Dot(ray, ray));
    if (!ClearSight(from, focus) ||
        (sGrip.level == 2 && (dist > 512.0f * kUnit || Dot(ray, Looking()) < dist * 0.3f))) {
        return false;
    }
    Vec3f to = Add(sGrip.anchor, a->world.pos, -1.0f);
    if (sGrip.level == 3) {
        const float yaw = sYaw * (3.14159265f / 180.0f);
        const float pitch = ((sFixed ? 0.0f : sPitch) - 10.0f) * (3.14159265f / 180.0f);
        const Vec3f aim = { sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch) };
        const float reach = std::clamp(dist, 128.0f * kUnit, 256.0f * kUnit);
        to = Add(Scaled(aim, reach), ray, -1);
        // A tall target can reach Young Link's hand height with its feet still planted.
        const float levelFeet = from.y + reach * sinf(10.0f * (3.14159265f / 180.0f)) - (focus.y - a->world.pos.y);
        to.y += std::max(0.0f, p->actor.world.pos.y + 28.0f * kUnit - levelFeet);
    }
    const float d = sqrtf(Dot(to, to)) / kUnit;
    const float speed = sGrip.level == 2 ? d : d < 6.0f ? 0.0f : std::min(d * d / 9.0f, d / kTick);
    const Vec3f was = a->world.pos;
    const float radius = std::clamp((float)a->colChkInfo.cylRadius, 12.0f, 32.0f);
    const float height = std::max(35.0f, focus.y - was.y + 12.0f);
    const float step = kUnit * kTick;
    const Vec3f motion = Scaled(to, speed * step);
    const int steps = std::clamp((int)ceilf(speed * step / radius), 1, 48);
    for (int i = 0; i < steps; ++i) {
        a->prevPos = a->world.pos;
        a->world.pos = Add(a->prevPos, motion, 1.0f / steps);
        a->velocity.y = motion.y / steps;
        Actor_UpdateBgCheckInfo(gPlayState, a, 15.0f, radius, height, 7);
        if (a->floorHeight <= BGCHECK_Y_MIN) {
            a->world.pos = a->prevPos;
            break;
        }
        if (a->bgCheckFlags & (BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING)) {
            break;
        }
    }
    const Vec3f moved = Add(a->world.pos, was, -1);
    a->focus.pos = Add(focus, moved);
    a->velocity = {};
    sGrip.velocity = Add({}, moved, 1.0f / step);
    Math_SmoothStepToS(&a->shape.rot.y, a->yawTowardsPlayer, 2, 0x1800, 1);
    a->world.rot.y = a->shape.rot.y;
    return true;
}

bool RunGrip(Actor* a) {
    if (!sActive || !sControl || !WantControl(GET_PLAYER(gPlayState)) || PowerLevel(POWER_GRIP) != sGrip.level ||
        !a->colChkInfo.health || a->colChkInfo.damage || a->colChkInfo.damageEffect ||
        (a->id == ACTOR_EN_RD && gSaveContext.sunsSongState != SUNSSONG_INACTIVE)) {
        StopGrip(false);
        return false;
    }
    if ((sGrip.level == 1 && (sGrip.age >= 100 || !(a->bgCheckFlags & BGCHECKFLAG_GROUND))) ||
        (sGrip.level > 1 && !MoveGrip(a))) {
        StopGrip(true);
        if (FindThrown(a)) {
            HoldActor(a, true);
            return true;
        }
        return false;
    }
    if (GripDamage(a)) {
        return false;
    }
    PoseGrip();
    ++sGrip.age;
    HoldActor(a, true);
    return true;
}

void UsePower(Player* p, int power, bool ground) {
    if (sGrip.target && power != POWER_SENSE && power != POWER_SPEED) {
        return;
    }
    if (CastingRage() && power != POWER_RAGE && power != POWER_PROTECT && power != POWER_SPEED && power != POWER_SENSE) {
        return;
    }
    if (power == POWER_SPEED) {
        ForceSpeed();
    } else if (power == POWER_SENSE) {
        ForceSense();
    } else if (power == POWER_HEAL) {
        ForceHeal(p, ground);
    } else if (power == POWER_PROTECT) {
        ForceProtect(ground);
    } else if (power == POWER_LIGHTNING) {
        ForceLightning(p);
    } else if (power == POWER_RAGE) {
        ForceRage(p, ground);
    } else if (power == POWER_MIND) {
        ForceMindTrick(p);
    } else if (power == POWER_GRIP) {
        ForceGrip(p);
    } else {
        ForceThrow(p, power == POWER_PULL, ground);
    }
}

// Eye and crystal switches answer to being shot, so they get a tap of the right kind.
void TapSwitch() {
    static Thrown tap;
    if (sSwitch != nullptr && sSwitch->update != nullptr) {
        tap.actor = sSwitch;
        Strike(tap, false);
        tap.hit.info.toucher.dmgFlags = (sSwitch->params & 7) == 2 ? 0x0001F820 : 0x00000100;
        tap.hit.dim.radius = 25;
        tap.hit.dim.height = 50;
        tap.hit.dim.yShift = -20;
        Collider_UpdateCylinder(sSwitch, &tap.hit);
        tap.actor = nullptr;
    }
    sSwitch = nullptr;
}


void ForgetThrown() {
    sStopRolling = sSmashed = nullptr;
    for (Thrown& t : sThrown) {
        t.actor = nullptr;
    }
    sGripCry.clear();
    for (auto& source : sGripTrail) {
        source.valid = false;
    }
    sKeptHits.clear();
    sSlowed.clear();
    sLastAC.clear();
    sLastOC.clear();
    sSwitch = nullptr;
    sSpeed = sSlowing = false;
    sRage = {};
    sWorldRuns = true;
    sCast = nullptr;
    sCastHold = sRooted = 0;
    sGrip = {};
    sZap = sHeal = sSense = sProtect = false;
    sLit |= sHealUnlit;
    sHealUnlit = false;
    sBolts[0].clear(), sBolts[1].clear();
    sCharge.clear();
    sShocked.clear();
    sRipple.age = 500.0f;
    sGhosts.clear();
    sCastWait = 0.0f;
}

// Stands in for the game's own movement code.
void Move(Player* p) {
    const float k = BodyScale();
    s32 mx = 0, my = 0;
    if (!MenuOpen() && !sFixed) {
        Mouse_GetDelta(&mx, &my);
    }
    const bool down = sAct == DOWN;
    const bool turned = down || sAct == WALL_RUN || sAct == WALL_UP || sAct == WALL_GRAB || sActName == "BOTH_ROLL_STAB" ||
                        sActName == "BOTH_JUMPFLIPSTABDOWN" || sActName == "BOTH_JUMPFLIPSLASHDOWN1";
    const Actor* target = Target(p);
    const bool carrying = sGrip.target && sGrip.level == 3;
    if (target != nullptr && !turned && !carrying) { // locked on: he keeps facing it, so moving sideways circles it
        const float dx = target->focus.pos.x - p->actor.world.pos.x, dz = target->focus.pos.z - p->actor.world.pos.z;
        const float dist = sqrtf(dx * dx + dz * dz);
        if (dist > 10.0f) { // too close overhead or underfoot to have a direction
            float turn = atan2f(dx, dz) * (180.0f / 3.14159265f) - sYaw;
            turn -= 360.0f * floorf((turn + 180.0f) / 360.0f);
            sYaw += turn * 0.4f;
        }
        const float drop = p->actor.world.pos.y + 60.0f * BodyUnit() - target->focus.pos.y;
        const float pitch = std::clamp(atan2f(drop, std::max(dist, 60.0f)) * (180.0f / 3.14159265f), -30.0f, 40.0f);
        sPitch += (pitch - sPitch) * 0.3f;
    } else {
        sYaw -= turned ? 0.0f : (float)mx * 5.0f * 0.022f;
        sPitch = std::clamp(sPitch + (float)my * 5.0f * 0.022f, -55.0f, 75.0f); // steeper puts the camera under his feet
    }

    sMoveF = (float)(Down(ImGuiKey_W) || Down(ImGuiKey_UpArrow)) - (float)(Down(ImGuiKey_S) || Down(ImGuiKey_DownArrow));
    sMoveR = (float)(Down(ImGuiKey_D) || Down(ImGuiKey_Period)) - (float)(Down(ImGuiKey_A) || Down(ImGuiKey_Comma));
    sWalk = Down(ImGuiKey_LeftShift) || Down(ImGuiKey_RightShift);
    sRooted = std::max(0, sRooted - 1);
    if (sRooted > 0 || down) {
        sMoveF = sMoveR = 0.0f;
    }
    if (down && Down(ImGuiKey_Space) && !sJumpHeld && sActName.rfind("BOTH_KNOCKDOWN", 0) == 0 && !sAir) {
        // Pressing jump springs him back up with the Force, sooner the better he can jump.
        static const float kSoonest[] = { 250.0f, 350.0f, 550.0f, 750.0f };
        if (Left() <= kSoonest[std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.JumpLevel"), 3), 0, 3)] && sForce >= 1.0f) {
            const std::string way = sActName == "BOTH_KNOCKDOWN3" ? "F" + std::to_string(1 + (int)(Rand_ZeroOne() * 1.99f))
                                                                  : "B" + std::to_string(1 + (int)(Rand_ZeroOne() * 3.99f));
            StartAct(p, DOWN, "BOTH_FORCE_GETUP_" + way);
            PlaySound("force/jump", BODY);
            sJumpHeld = true;
        }
    }
    const bool jump = Down(ImGuiKey_Space) && sRooted == 0, jumpPressed = jump && !sJumpHeld && !down, crouch = Down(ImGuiKey_C) && !down;
    const bool held = !down && !MenuOpen() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool attackPressed = KeyPressed(10, held);
    const bool alt = (!MenuOpen() && ImGui::IsMouseDown(ImGuiMouseButton_Right)) || Down(ImGuiKey_LeftAlt) ||
                     Down(ImGuiKey_RightAlt);
    const bool altPressed = KeyPressed(12, alt);
    if (attackPressed || altPressed) {
        sLit = true;
    }

    // Those moves were made for an empty left hand, and lowering it swings a blade through his body. With two he goes straight
    // back to his stance instead.
    const bool two = sLit && sType == DUAL && (sCast == Find("BOTH_FORCEPUSH") || sCast == Find("BOTH_FORCEPULL") || sCast == Find("BOTH_FORCELIGHTNING"));
    if (sCast != nullptr && (sCastFrame += sCast->fps / 20.0f) >= (float)sCast->frames * (two ? 0.6f : 1.0f)) {
        sCast = nullptr;
    }
    sCastHold = std::max(0, sCastHold - 1);
    sCastWait = std::max(0.0f, sCastWait - 50.0f * (sSlowing ? sScale : 1.0f));

    if (sAct != NO_ACT) {
        sActFrame += sActClip->fps / 20.0f;
        // A flip that is over keeps its last pose until he lands. Other moves that end in the air settle into a hanging one.
        const bool flip = sAir && (sAct == DOWN || (sAct == FLIP && sActName.rfind("BOTH_FLIP_", 0) == 0));
        if (Left() <= 0.0f && sAct == DOWN && !sAir && sActName.rfind("BOTH_KNOCKDOWN", 0) == 0) {
            StartAct(p, DOWN, "BOTH_GETUP" + sActName.substr(14));
        } else if (Left() <= 0.0f && !flip) {
            sAirClip = sAct == FLIP || sAct == WALL_RUN || sAct == WALL_UP ? "BOTH_FORCEINAIR1" : "BOTH_INAIR1";
            EndAct();
        }
    }

    const bool ground = (p->actor.bgCheckFlags & 1) != 0 && p->actionFunc != Player_Action_8084411C;
    const float depth = p->actor.yDistToWater / BodyUnit(); // how deep his feet are
    const bool useHeld = Down(ImGuiKey_F);
    if (KeyPressed(24, useHeld) && PowerLevel(sPower) > 0) {
        UsePower(p, sPower, ground);
    }
    static constexpr ImGuiKey kPowerKey[POWER_MAX] = {
        ImGuiKey_5,  ImGuiKey_None, ImGuiKey_None, ImGuiKey_F3,   ImGuiKey_F1,
        ImGuiKey_F2, ImGuiKey_F4,   ImGuiKey_None, ImGuiKey_None, ImGuiKey_None,
    };
    KeepGripping(sPower == POWER_GRIP && useHeld);
    KeepZapping(p, sPower == POWER_LIGHTNING && useHeld);
    KeepHealing(p, attackPressed || altPressed, sMoveF != 0 || sMoveR != 0 || jumpPressed);
    for (int i = 0; i < POWER_MAX; i++) {
        if (kPowerKey[i] != ImGuiKey_None && KeyPressed(32 + i, Down(kPowerKey[i]))) {
            UsePower(p, i, ground);
        }
    }
    const bool castingRage = CastingRage();
    if (sLeaving && (p->actor.velocity.y <= 0.0f || depth < 0.0f)) {
        sLeaving = false;
    }
    sSwim = depth > 31.0f && p->currentBoots != PLAYER_BOOTS_IRON && !sLeaving;

    float yaw = sYaw * (3.14159265f / 180.0f);
    const bool byScreen = sFixed && (sMoveF != 0 || sMoveR != 0);
    if (byScreen) {
        // The keys follow the picture on screen instead. He turns to face that way, so to him it is forward: a roll or a
        // jump goes where he is heading. While he is locked on or swinging he keeps his facing, and the keys are read from it.
        const View& v = gPlayState->view;
        yaw = atan2f(v.lookAt.x - v.eye.x, v.lookAt.z - v.eye.z) + atan2f(-sMoveR, sMoveF);
        float turn = yaw * (180.0f / 3.14159265f) - sYaw;
        turn -= 360.0f * floorf((turn + 180.0f) / 360.0f);
        if (target == nullptr && !Swinging() && !turned) {
            sYaw += turn * (jumpPressed || altPressed || (crouch && !sCrouch) ? 1.0f : 0.5f);
            sMoveF = 1.0f;
            sMoveR = 0.0f;
        } else {
            const float c = cosf(turn * (3.14159265f / 180.0f)), n = sinf(turn * (3.14159265f / 180.0f));
            sMoveF = c > 0.38f ? 1.0f : c < -0.38f ? -1.0f : 0.0f;
            sMoveR = n > 0.38f ? -1.0f : n < -0.38f ? 1.0f : 0.0f;
        }
    }

    if (sSwim) {
        sAir = sSlowFall = sCrouch = false;
        if (sAct != NO_ACT) {
            EndAct();
        }
        const Vec3f fwd = { sinf(yaw), 0.0f, cosf(yaw) };
        Vec3f n;
        if (jumpPressed && depth < 64.0f) { // the Force carries him right out of the water
            sSwim = false;
            Launch(p, 225.0f);
            sLeaving = sJumpHeld = true;
        } else if ((sMoveF > 0 || jump) && depth < 60.0f && Wall(p, fwd.x, fwd.z, 15.0f, &n, 48.0f) &&
                   !Wall(p, fwd.x, fwd.z, 25.0f, &n, 66.0f)) { // up onto a bank
            sSwim = false;
            Launch(p, 350.0f + (depth - 24.0f) * 2.0f);
            sVelX = fwd.x * 200.0f;
            sVelZ = fwd.z * 200.0f;
            sLeaving = true;
        } else {
            if (byScreen) {
                sMoveF = 1.0f;
                sMoveR = 0.0f;
            }
            Swim(p, depth, yaw, sFixed ? 0.0f : sPitch * (3.14159265f / 180.0f), jump, crouch);
        }
    } else {
        // Coming down.
        if (ground && sAir) {
            sAir = false;
            if (sAirTicks > 8) {
                PlaySound("player/land1");
            }
            const bool hard = sFallSpeed * sFallSpeed * 0.0001f > 10.0f;
            const bool backward = sActName.rfind("BOTH_FLIP_B", 0) == 0, leap = sActName == "BOTH_FORCELONGLEAP_START";
            const bool airKick = sAct == KICK && sActName.find("_AIR") != std::string::npos;
            if (sAct == FLIP || sAct == WALL_RUN || sAct == WALL_UP || sAct == WALL_GRAB || airKick) {
                EndAct();
            }
            if (crouch && sAirTicks > 10 && sAct == NO_ACT && TryRoll(p)) {
                // rolled out of it
            } else if (sAct == NO_ACT && (hard || sForced || sSlowFall)) {
                sVelX *= 0.5f;
                sVelZ *= 0.5f;
                static const char* const kLand[][4] = { { "BOTH_LAND1", "BOTH_LANDBACK1", "BOTH_LANDLEFT1", "BOTH_LANDRIGHT1" },
                                                        { "BOTH_FORCELAND1", "BOTH_FORCELANDBACK1", "BOTH_FORCELANDLEFT1", "BOTH_FORCELANDRIGHT1" } };
                sLandClip = leap ? "BOTH_FORCELONGLEAP_LAND" : backward ? "BOTH_LANDBACK1" : kLand[sForced][sAirWay];
                const Clip* land = Find(sLandClip);
                sLand = land != nullptr ? land->frames : 5;
            }
            sSlowFall = sForced = sFlipped = false;
        }
        // Special attacks first, since they use the jump and crouch keys too.
        const bool jumping = (ground && jumpPressed) || (sAir && !ground && sAirTicks <= 5 &&
                                                            (!sSlowFall || sActName.rfind("BOTH_FLIP_BACK", 0) == 0));
        const bool special = held && (sPhase != READY || attackPressed || jumpPressed || altPressed || sAirTicks <= 5);
        bool busy = !sGrip.target && !castingRage && sRage.recovery <= 0.0f &&
                    TrySpecial(p, special, alt, crouch, jumping, ground);
        if (busy) {
            sJumpHeld = sJumpHeld || jump;
        } else if (sAct == ROLL && sActName == "BOTH_ROLL_F" && Left() <= 250.0f && held) {
            StartAct(p, ATTACK, "BOTH_ROLL_STAB");
        } else if (!sGrip.target && !castingRage && sType == STAFF && altPressed && !crouch &&
                   (sPhase == READY || sPhase == PARRY || sPhase == RECOVER) &&
                   (sAct == NO_ACT || (sAct == FLIP && Left() <= 250.0f))) {
            TryKick(p, ground, jumpPressed);
            busy = sAct == KICK;
        }
        // Running and ducking is a roll.
        const bool wasCrouch = sCrouch;
        sCrouch = crouch && ground && !sAir && sAct != KICK && sAct != ATTACK;
        if (!castingRage && sCrouch && !wasCrouch && sRunning && sAct == NO_ACT && !Swinging()) {
            TryRoll(p);
        }
        const int jumpLevel = sRage.recovery > 0.0f ? 0 : std::clamp(CVarGetInteger(CVAR_ENHANCEMENT("JediMode.JumpLevel"), 3), 0, 3);
        if (!castingRage && ground && !sAir && jumpPressed && !busy && sSpeed && sSpeedAge <= 250.0f && PowerLevel(POWER_SPEED) == 3 &&
            jumpLevel == 3 && sMoveF > 0 && sMoveR == 0 && sForce >= 20.0f) { // spends the speed on one enormous leap
            StopSpeed();
            Launch(p, 320.0f);
            Push(475.0f, 0.0f);
            StartAct(p, FLIP, "BOTH_FORCELONGLEAP_START");
            sSlowFall = true;
            SpendForce(20.0f, 20.0f);
            PlaySound("force/jump", BODY);
        } else if (ground && !sAir && jumpPressed && !busy && !crouch && (sAct == NO_ACT || sAct == FLIP) && sForce >= 10.0f &&
                   sRage.recovery <= 0.0f && !castingRage && TryWallJump(p)) {
            SpendForce(10.0f, 10.0f);
            PlaySound("force/jump", BODY);
        } else if (sRooted == 0 && ground && !sAir && jumpPressed && !busy && !crouch && (sAct == NO_ACT || sAct == FLIP)) {
            Launch(p, 225.0f);
            sAirClip = sMoveF > 0 ? "BOTH_JUMP1" : sMoveR < 0 ? "BOTH_JUMPLEFT1" : sMoveR > 0 ? "BOTH_JUMPRIGHT1" : "BOTH_JUMP1";
        } else if (!ground && !sAir) { // walked off a ledge
            sAir = true;
            sAirTicks = 6;
            sJumpStartY = p->actor.world.pos.y;
            sAirClip = "BOTH_INAIR1";
            sJumpHeld = jump;
            sJumped = false;
            sSlowFall = sForced = sFlipped = false;
        } else if (!ground) {
            sAirTicks++;
            const float height = (p->actor.world.pos.y - sJumpStartY) / k;
            const int level = jumpLevel;
            if (jump && sJumpHeld && sJumped && p->actor.velocity.y > 0.0f && !sSlowFall && level > 0 && sAct != ATTACK) {
                // Holding jump rides the Force upward at a steady climb. Letting go leaves an ordinary jump's push.
                static const float kHeights[] = { 32.0f, 96.0f, 192.0f, 384.0f }, kStrengths[] = { 225.0f, 420.0f, 590.0f, 840.0f };
                const bool power = height <= 32.0f || sForce > 0.0f;
                if (!power && height < kHeights[level] - 32.0f) { // out of Force: only an ordinary jump's push is left
                    p->actor.velocity.y = std::min(p->actor.velocity.y, 225.0f * k / 30.0f);
                } else if (height < kHeights[level]) {
                    const float left = (kHeights[level] - height) / kHeights[level];
                    p->actor.velocity.y = (left * kStrengths[level] / 10.0f + 225.0f) * k / 30.0f;
                } else {
                    p->actor.velocity.y = 0.0f; // as high as this level goes
                }
                if (height > 32.0f && (power || sForced)) {
                    if (power && sAirTicks % 2 == 0) { // fifty points a second for as long as it lifts him
                        SpendForce(5.0f, 0.0f); // Drain even the last half point without triggering the warning.
                    }
                    const bool starting = !sForced;
                    if (starting) {
                        PlaySound("force/jump", BODY);
                    }
                    sForced = true;
                    if (!sFlipped && sAct == NO_ACT && (sMoveF != 0 || sMoveR != 0)) {
                        sFlipped = true;
                        StartAct(p, FLIP, sMoveF > 0   ? "BOTH_FLIP_F"
                                          : sMoveF < 0 ? "BOTH_FLIP_B"
                                          : sMoveR > 0 ? "BOTH_FLIP_R"
                                                       : "BOTH_FLIP_L");
                    } else if (starting && level > 1 && sAct == NO_ACT) { // carried along without steering
                        static const char* const kUp[] = { "BOTH_FORCEJUMP1", "BOTH_FORCEJUMPBACK1", "BOTH_FORCEJUMPLEFT1", "BOTH_FORCEJUMPRIGHT1" };
                        if (const int way = Carried(150.0f, 1.5f); way >= 0) {
                            sAirWay = way;
                            sAirClip = kUp[way];
                        }
                    }
                }
            } else if (jumpPressed && level == 3 && (sMoveF != 0 || sMoveR != 0) && (sAct == NO_ACT || sAct == FLIP)) {
                // Jumping again into a wall catches it and springs off.
                const float f = sMoveF, r = f != 0 ? 0.0f : sMoveR;
                const Vec3f dir = Toward(f, r);
                Vec3f n;
                if (Wall(p, dir.x, dir.z, 16.0f, &n) && fabsf(n.y) < 0.4f && -(n.x * dir.x + n.z * dir.z) > 0.7f) {
                    StartAct(p, WALL_GRAB, std::string("BOTH_FORCEWALLREBOUND_") + (f > 0 ? "FORWARD" : f < 0 ? "BACK" : r > 0 ? "RIGHT" : "LEFT"));
                }
            }
        }

        float f = sMoveF, r = sMoveR, wish = 250.0f * (sWalk ? 0.504f : 1.0f) * (sCrouch ? 0.5f : 1.0f);
        if (sRage.recovery > 0.0f) {
            wish *= 0.75f;
        }
        if (depth > 0.0f) { // wading
            wish = std::min(wish, 250.0f * (depth > 1.0f ? 0.833f : 1.0f));
        }
        if (!FollowWall(p, jumpPressed)) {
            Steer(p, f, r, wish, ground);
            if (sFixed && (sAct == ROLL || sAct == ATTACK)) { // these go by his facing, not the picture's
                yaw = sYaw * (3.14159265f / 180.0f);
            } else if (byScreen && (f != 0 || r != 0)) {
                f = 1.0f;
                r = 0.0f;
            }
            float wx = sinf(yaw) * f - cosf(yaw) * r, wz = cosf(yaw) * f + sinf(yaw) * r;
            const float len = sqrtf(wx * wx + wz * wz);
            if (len > 0.0f && !(sSlowFall && sAir) && !(sLeaving && sAir && !sJumpHeld)) {
                wx /= len;
                wz /= len;
            } else {
                wx = wz = wish = 0.0f;
            }
            // Bumping into something should not leave speed stored up.
            if (ground && (p->actor.bgCheckFlags & 8) && len == 0.0f) {
                sVelX = sVelZ = 0.0f;
            }
            Accelerate(wx, wz, wish, ground && !sAir);
        }
        if (sAir) {
            p->actor.gravity = -800.0f * (sAct == WALL_GRAB ? 0.0f : sSlowFall ? 0.5f : 1.0f) * k * kTick / 30.0f;
            p->actor.minVelocityY = -30.0f;
            // A Force jump never hurts to land from; only the drop below where it began counts.
            p->fallStartHeight = (s16)std::min((float)p->fallStartHeight, sJumpStartY);
            sFallSpeed = p->actor.velocity.y * 30.0f / k;
        }
    }
    sJumpHeld = jump && (jumpPressed || sJumpHeld);

    const float speed = sqrtf(sVelX * sVelX + sVelZ * sVelZ);
    sRunning = !sAir && !sSwim && !sCrouch && speed > 160.0f;
    p->linearVelocity = speed * k / 30.0f;
    if (p->linearVelocity > 0.01f) {
        p->yaw = Math_Atan2S(sVelZ, sVelX);
    }
    p->actor.shape.rot.y = ToBinang(sYaw);
    p->stateFlags2 |= PLAYER_STATE2_DISABLE_ROTATION_ALWAYS;

    if (!sGrip.target && !castingRage && sType != STAFF && altPressed && !Swinging() &&
        (sAct == NO_ACT || (sAct == FLIP && Left() <= 0.0f)) && sThrow == HELD && sLit && sExtend >= kAttackLength) {
        if (SpendForce(10.0f, 20.0f)) { // ten to throw it, but not without twenty to spare
            sThrow = AWAY;
            sThrowPos = sHandPos;
            sThrowTicks = 0;
            p->meleeWeaponInfo[1].active = 0;
        }
    }
    UpdateThrow(p, alt);
    const bool free = sLit && sExtend >= kAttackLength && sCastHold == 0 &&
                      (sGuardWait <= 2 || DefenseLevel() > 1); // a beginner's block ties him up
    UpdateSwing(p, held && free, attackPressed && free);
    // Five quiet seconds with no fight on, then he fidgets, if this stance has one.
    const bool quiet = sMoveF == 0 && sMoveR == 0 && !jump && !crouch && !held && !alt && speed < 1.0f && ground && !sAir &&
                       !sSwim && sAct == NO_ACT && sPhase == READY && sCast == nullptr && sThrow == HELD && sLand == 0 && target == nullptr;
    if (!quiet || NearestEnemy(p, 200.0f) != nullptr) {
        sIdleTicks = 0;
        sIdleClip = nullptr;
    } else if (sIdleClip != nullptr) {
        sIdleFrame += sIdleClip->fps / 20.0f;
        if (sIdleFrame >= (float)sIdleClip->frames) {
            sIdleClip = nullptr;
            sIdleTicks = -(int)(Rand_ZeroOne() * 40.0f);
        }
    } else if (++sIdleTicks > 100) {
        sIdleClip = Find(!sLit ? "BOTH_STAND1IDLE1" : Rand_ZeroOne() < 0.5f ? "BOTH_STAND2IDLE1" : "BOTH_STAND2IDLE2");
        sIdleFrame = 0.0f;
    }
    if (KeyPressed(11, !MenuOpen() && ImGui::IsMouseDown(ImGuiMouseButton_Middle))) {
        sIdleClip = nullptr;
        if (sType == SINGLE) {
            do {
                sStyle = sStyle % 3 + 1;
            } while (!KnowsStyle(sStyle));
        }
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
    StopGrip(false);
    if (CastingRage()) {
        sCastHold = sRooted = 0;
    }
    StopSwing(p);
    EndAct();
    sSlowFall = sSwim = sLeaving = sRunning = false;
    sThrow = HELD;
    sCast = nullptr;
    sWasYaw = sYaw;
    sControl = sCamValid = false;
    sIdleClip = nullptr;
    sIdleTicks = 0;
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
    const bool ground = (p->actor.bgCheckFlags & 1) != 0, fresh = !sControl;
    if (!sControl) {
        sControl = true;
        if (sShowedOff) { // he turned to the camera to hold something up; now he turns back
            p->actor.shape.rot.y = p->yaw = ToBinang(sWasYaw);
            sShowedOff = false;
        }
        sYaw = (float)p->actor.shape.rot.y * (360.0f / 65536.0f);
        sPitch = 0.0f;
        const float yaw = (float)p->yaw * (3.14159265f / 32768.0f), v = p->linearVelocity * 30.0f / BodyScale();
        sVelX = sinf(yaw) * v;
        sVelZ = cosf(yaw) * v;
        sAir = false;
        sAirTicks = 0;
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
            sAir = sSlowFall = false;
            EndAct();
            return;
        }
    } else if (ground && fresh && !IsSwimAction(p->actionFunc)) {
        func_80839F90(p, gPlayState);
    }
    if (ground && sPhase == READY && sAct == NO_ACT && !sSwim) {
        if (input->press.button & (BTN_CLEFT | BTN_CDOWN | BTN_CRIGHT | BTN_CUP)) { // the game takes items out itself
            sHandOver = 15;
            p->linearVelocity = 0.0f;
            Leave(p);
            return;
        }
        // Doors, chests, lifting, mounting and talking are still the game's. Only those are asked, because its A button
        // would otherwise also roll, side-hop or jump-slash.
        // They go by the way he last moved, which here need not be the way he faces, and would turn him around.
        const s16 way = p->yaw;
        const float speed = p->linearVelocity;
        p->yaw = p->actor.shape.rot.y;
        if (sMoveF <= 0) {
            p->linearVelocity = 0.0f;
        }
        if (Player_ActionHandler_1(p, gPlayState) || Player_ActionHandler_2(p, gPlayState) ||
            Player_ActionHandler_3(p, gPlayState) || Player_ActionHandler_Talk(p, gPlayState)) {
            Leave(p);
            *should = false;
            return;
        }
        p->yaw = way;
        p->linearVelocity = speed;
    }
    // Holding Use takes hold of blocks and enters crawlspaces. Walking into a ladder or vines climbs it, if that is on; the
    // game only starts a climb when he is moving.
    // After letting go he does not take hold again until those keys have been let go too.
    static bool wasOn = false;
    const bool climb = CVarGetInteger(CVAR_ENHANCEMENT("JediMode.Climb"), 0) != 0, use = (input->cur.button & BTN_A) != 0;
    const bool forward = Down(ImGuiKey_W) || Down(ImGuiKey_UpArrow);
    const bool back = Down(ImGuiKey_S) || Down(ImGuiKey_DownArrow) || input->rel.stick_y < -15;
    wasOn = wasOn && (use || forward || back);
    const bool mount = climb && !back && (use || (forward && sMoveF > 0));
    if (!wasOn && (p->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_WALL_INTERACT) && !sSwim && (use || mount)) {
        p->linearVelocity = mount ? std::max(p->linearVelocity, 1.0f) : 0.0f;
        if (Player_ActionHandler_5(p, gPlayState)) {
            wasOn = true;
            Leave(p);
            *should = false;
            return;
        }
    }
    Move(p);
    *should = false;
}

// The moves between swings that take him all the way around.
bool Spins(const Clip* clip) {
    static std::unordered_map<const Clip*, bool> known;
    auto [it, fresh] = known.try_emplace(clip, false);
    if (fresh) {
        // Academy flags these dual-saber turns as spins even when the hips turn less than 4.4 radians.
        if (clip == Find("BOTH_T6__R__L") || clip == Find("BOTH_T6__L__R") || clip == Find("BOTH_T6_TR_BL")) {
            it->second = true;
            return true;
        }
        float total = 0.0f, last = 0.0f;
        for (int f = 0; f < clip->frames; f++) {
            const Quat q = Sample(*clip, (float)f).rot[2]; // his hips, whose third axis points to his side
            const float yaw = atan2f(2.0f * (q.x * q.z + q.w * q.y), 1.0f - 2.0f * (q.x * q.x + q.y * q.y));
            total += f == 0 ? 0.0f : remainderf(yaw - last, 2.0f * 3.14159265f);
            last = yaw;
            it->second |= fabsf(total) > 4.4f;
        }
    }
    return it->second;
}

// Academy's draw starts with the hilt in hand. Reach the belt first on Link's shorter rig.
constexpr int kTakeHilt = 3;
constexpr int kHangHilt = kBladeTicks;

Vec3f BeltPosition(int hand) {
    const float k = LINK_IS_ADULT ? 1.0f : kChildScale;
    return { (sType == STAFF ? 560.0f : 480.0f) * k, (sType == STAFF ? 615.0f : 550.0f) * k,
             (hand ? 715.0f : -715.0f) * k };
}

Quat BeltRotation() {
    const float angle = sType == STAFF ? -2.62f : -2.84f;
    return { cosf(angle * 0.5f), 0.0f, 0.0f, sinf(angle * 0.5f) };
}

bool OnBelt() {
    if (sThrow != HELD) {
        return false;
    }
    if (!sChange.clip) {
        return !sChange.out;
    }
    return sChange.out ? sChange.tick < kTakeHilt : sChange.tick >= kHangHilt;
}

float ReachBelt() {
    if (!sChange.clip) {
        return 0.0f;
    }
    const int t = sChange.tick - (sChange.out ? kTakeHilt : kHangHilt);
    const float weight = std::max(0.0f, 1.0f - abs(t) * 0.25f);
    return weight * weight * (3.0f - 2.0f * weight);
}

void UpdateSaberChange(Player* p, bool hidden) {
    if (hidden) {
        sChange = {};
        return;
    }
    const bool busy = sAct != NO_ACT || sCast || sPhase != READY || sThrow != HELD || sSwim;
    if (sChange.out != sLit) {
        static const char* const draw[] = { "BOTH_STAND1TO2", "BOTH_S1_S6", "BOTH_S1_S7" };
        static const char* const putAway[] = { "BOTH_STAND2TO1", "BOTH_S6_S1", "BOTH_S7_S1" };
        const bool running = fabsf(p->linearVelocity) * 30.0f >= 160.0f * BodyScale();
        // A second toggle before the transfer leaves the hilt where it already is.
        const bool reverse = sChange.clip && (sLit ? !OnBelt() : OnBelt());
        sChange = { running || reverse ? nullptr : Find(sLit ? draw[sType] : putAway[sType]), 0, 0.0f, sLit };
        sIdleClip = nullptr;
        sIdleTicks = 0;
    } else if (sChange.clip) {
        ++sChange.tick;
    }
    if (busy) {
        sChange.clip = nullptr;
    }
    if (const Clip* clip = sChange.clip) {
        const int elapsed = std::max(0, sChange.tick - (sLit ? kTakeHilt : 0));
        const float frame = elapsed * clip->fps / 20.0f;
        const float last = (float)(clip->frames - 1);
        // STAND2TO1 aliases the same samples as STAND1TO2 with a negative rate in animation.cfg.
        sChange.frame = sType == SINGLE && !sLit ? std::max(0.0f, last - frame) : std::min(last, frame);
        if (frame >= clip->frames && (sLit || sChange.tick >= kHangHilt + 4)) {
            sChange.clip = nullptr;
        }
    }
}

// The converted talus bones roll in opposite directions around the toe axis. Remove that bind offset even
// on a lifted foot. Near the floor, fit the sole to Link's ankle height before the game's terrain adjustment.
void FitBoots(Player* p) {
    if (p->skelAnime.skeleton == nullptr) {
        return;
    }
    const Quat waist = sPose.rot[PLAYER_LIMB_WAIST], lower = Mul(waist, sPose.rot[PLAYER_LIMB_LOWER]);
    const float root = sPose.root.y * (LINK_IS_ADULT ? 1.0f : 0.64f);
    const float pelvis =
        root + JointOffset(p, PLAYER_LIMB_WAIST).y + Rotated(waist, JointOffset(p, PLAYER_LIMB_LOWER)).y;
    const float floor = LINK_IS_ADULT ? 520.0f : 320.0f;
    for (int l : { PLAYER_LIMB_R_THIGH, PLAYER_LIMB_L_THIGH }) {
        const float side = l == PLAYER_LIMB_R_THIGH ? -1.0f : 1.0f;
        const float half = side * 17.0f * (3.14159265f / 360.0f);
        Quat& foot = sPose.rot[l + 2];
        foot = Mul(foot, { cosf(half), sinf(half), 0.0f, 0.0f });
        if (sAir || sSwim || sAct == FLIP || sAct == WALL_RUN || sAct == WALL_UP || sAct == WALL_GRAB) {
            continue;
        }
        const Quat thigh = Mul(lower, sPose.rot[l]), shin = Mul(thigh, sPose.rot[l + 1]);
        const Vec3f one = Rotated(thigh, JointOffset(p, l + 1)), two = Rotated(shin, JointOffset(p, l + 2));
        const float height = pelvis + Rotated(lower, JointOffset(p, l)).y + one.y + two.y;
        const float plant = std::clamp(3.0f - 2.0f * height / floor, 0.0f, 1.0f);
        if (plant <= 0.0f) {
            continue;
        }
        Quat boot = Mul(shin, foot);
        const Vec3f sole = Rotated(boot, { 0.0f, 1.0f, 0.0f });
        // Leave toe-off and heel strikes alone. The shortest rotation keeps the stance's own heading.
        const float level = plant * std::clamp((-sole.y - 0.82f) / 0.15f, 0.0f, 1.0f);
        boot = Blend(boot, Mul(Arc(sole, { 0.0f, -1.0f, 0.0f }), boot), level, false);
        // Straighten an inward lead toe before the strafe turn. Leave open stances and attack pivots alone.
        const Vec3f toe = Rotated(boot, { 1.0f, 0.0f, 0.0f });
        if (sAct == NO_ACT && sPhase == READY && side * toe.x < 0.0f && toe.z > 0.75f) {
            const float weight = plant * std::clamp((toe.z - 0.75f) / 0.2f, 0.0f, 1.0f);
            const Quat ahead = Arc({ toe.x, 0.0f, toe.z }, { 0.0f, 0.0f, 1.0f });
            boot = Blend(boot, Mul(ahead, boot), weight, false);
        }
        Quat knee = shin;
        if (height < floor && height > 0.0f) {
            // Bend in the existing knee plane, keeping the ankle's horizontal position and both bone lengths.
            Vec3f reach = Add(one, two);
            reach.y += floor - height;
            const float len = sqrtf(Dot(reach, reach)), a = Dot(one, one), b = Dot(two, two);
            if (len > 1.0f && len * len > fabsf(a - b)) {
                const Vec3f dir = Scaled(reach, 1.0f);
                const float along = (a + len * len - b) / (2.0f * len);
                const Vec3f pole = Add(one, dir, -Dot(one, dir));
                if (Dot(pole, pole) > 1.0f) {
                    const Vec3f bend = Add(Scaled(dir, along), Scaled(pole, sqrtf(std::max(0.0f, a - along * along))));
                    const Quat hip = Mul(Arc(one, bend), thigh);
                    knee = Mul(Arc(two, Add(reach, bend, -1.0f)), shin);
                    sPose.rot[l] = Mul(Back(lower), hip);
                    sPose.rot[l + 1] = Mul(Back(hip), knee);
                }
            }
        }
        foot = Mul(Back(knee), boot);
    }
}

// Link's head is far bigger than the one these moves were made for, so a hand or a blade can end up inside it. The arm then
// reaches out around his head, up and over where it can, and the blade keeps the angle it had.
void ClearHands(Player* p) {
    if (p->skelAnime.skeleton == nullptr) {
        return;
    }
    const Vec3f head =
        Add(JointOffset(p, kHead), Rotated(sPose.rot[kHead], { 150.0f, LINK_IS_ADULT ? -330.0f : -420.0f, 0.0f }));
    const bool youngHeavy = !LINK_IS_ADULT && sType == SINGLE && sTorso.clip == Find("BOTH_SABERSLOW_STANCE");
    const float grow = LINK_IS_ADULT ? 1.0f : kChildScale, room = 880.0f;
    struct Arm {
        Quat upper, fore, hand;
        Vec3f shoulder, elbow, wrist, by;
    } arms[2];
    for (int i = 0; i < 2; i++) {
        const int l = i == 0 ? PLAYER_LIMB_R_SHOULDER : PLAYER_LIMB_L_SHOULDER;
        Arm& a = arms[i];
        a.upper = sPose.rot[l];
        a.fore = Mul(a.upper, sPose.rot[l + 1]);
        a.hand = Mul(a.fore, sPose.rot[l + 2]);
        a.shoulder = JointOffset(p, l);
        a.elbow = Add(a.shoulder, Rotated(a.upper, JointOffset(p, l + 1)));
        a.wrist = Add(a.elbow, Rotated(a.fore, JointOffset(p, l + 2)));
        a.by = { 0.0f, 0.0f, 0.0f };
        if ((i == 1 && sType != DUAL) || (i == 0 && sThrow != HELD)) {
            continue;
        }
        const Hilt& h = sHilts[sType == STAFF ? "saber_dual_1" : "saber_1"];
        const Vec3f grip = Add(a.wrist, Rotated(a.hand, { 0.0f, LINK_IS_ADULT ? 300.0f : 200.0f, 0.0f }));
        if (const float weight = ReachBelt(); weight > 0.0f) {
            const Quat upper = Back(sPose.rot[kUpper]), waist = sPose.rot[PLAYER_LIMB_WAIST];
            const Vec3f origin = Add(JointOffset(p, PLAYER_LIMB_WAIST), JointOffset(p, kUpper), -1.0f);
            const Vec3f at = Rotated(upper, Add(origin, Rotated(waist, BeltPosition(i))));
            a.by = Add({}, Add(at, grip, -1.0f), weight);
            const Quat belt = Mul(Mul(Back(a.hand), upper), Mul(waist, BeltRotation()));
            sPose.blade[i] = Blend(sPose.blade[i], belt, weight, false);
            continue;
        }
        if (i == 0 && sStaffToss && sTorso.clip == sSwing) {
            // The pack stores the grip rotation but not the toss translation. Arc over his cap to the catch.
            const float f = 8.0f * sTorso.frame / (sSwing->frames - 1);
            const float fromPeak = f - 2.0f;
            const float reach = std::clamp((f - 5.0f) * 0.5f, 0.0f, 1.0f);
            const float caught = reach * reach;
            const Vec3f at = { -550.0f + 26.0f * f * f, 4300.0f - 180.0f * fromPeak * fromPeak, -1250.0f };
            const Vec3f arc = Lerp(at, { 850.0f, 200.0f, -850.0f }, caught);
            const Vec3f target = Rotated(Back(sPose.rot[kUpper]), Add({}, arc, grow));
            const Vec3f travel = Add(target, grip, -1.0f);
            const float released = std::min((f + 1.0f) * 0.5f, 1.0f);
            sPose.staffOffset = Rotated(Back(a.hand), Add({}, travel, released - caught));
            a.by = Add({}, travel, caught);
            continue;
        }
        const Vec3f way = Rotated(Mul(a.hand, sPose.blade[i]), { 1.0f, 0.0f, 0.0f });
        const float ahead = (h.blade1 + h.length * sExtend) * grow, behind = h.blade2 != 0.0f ? -ahead : 0.0f;
        for (int n = 0; n < 4; n++) {
            const Vec3f at = Add(grip, a.by);
            const float t = std::clamp(Dot(Add(head, at, -1.0f), way), behind, ahead);
            const Vec3f off = Add(Add(at, way, t), head, -1.0f);
            const float d = sqrtf(Dot(off, off));
            if (d >= room - 1.0f) {
                break;
            }
            if (youngHeavy) {
                // Keep the grip within both short arms' reach. ClearHead tilts the blade the rest of the way.
                a.by = Scaled(off, std::min(room - d, 260.0f));
                break;
            }
            const float over = off.x > -0.4f * room ? 0.6f : 0.0f;
            const Vec3f to = Scaled({ off.x / room + over, off.y / room, off.z / room }, 1.0f);
            const float along = Dot(off, to);
            a.by = Add(a.by, to, sqrtf(along * along + room * room - d * d) - along);
        }
    }
    const Vec3f apart = Add(arms[0].wrist, arms[1].wrist, -1.0f);
    if (sType != DUAL && Dot(apart, apart) < 700.0f * 700.0f) {
        arms[1].by = arms[0].by; // both hands on one hilt
    }
    for (int i = 0; i < 2; i++) {
        const int l = i == 0 ? PLAYER_LIMB_R_SHOULDER : PLAYER_LIMB_L_SHOULDER;
        const Arm& a = arms[i];
        if (Dot(a.by, a.by) < 1.0f) {
            continue;
        }
        const Vec3f one = Add(a.elbow, a.shoulder, -1.0f), two = Add(a.wrist, a.elbow, -1.0f);
        const float u = sqrtf(Dot(one, one)), f = sqrtf(Dot(two, two));
        const Vec3f reach = Add(Add(a.wrist, a.by), a.shoulder, -1.0f), dir = Scaled(reach, 1.0f);
        const float len = std::clamp(sqrtf(Dot(reach, reach)), fabsf(u - f) + 20.0f, (u + f) * 0.995f);
        const float along = (u * u + len * len - f * f) / (2.0f * len), out = sqrtf(std::max(0.0f, u * u - along * along));
        Vec3f pole = one;
        if (youngHeavy) {
            pole.x -= 0.35f * u; // Bend the elbows down instead of out at shoulder height.
        }
        const Vec3f bend = Scaled(Add(pole, dir, -Dot(pole, dir)), 1.0f);
        const Vec3f elbow = Add(Scaled(dir, along), bend, out), fore = Add(Scaled(dir, len), elbow, -1.0f);
        const Quat newUpper = Mul(Arc(one, elbow), a.upper), newFore = Mul(Arc(two, fore), a.fore);
        sPose.rot[l] = newUpper;
        sPose.rot[l + 1] = Mul(Back(newUpper), newFore);
        sPose.rot[l + 2] = Mul(Back(newFore), a.hand);
    }
}

void PickLegs(Player* p) {
    const float going = sControl ? p->linearVelocity * 30.0f / BodyScale() : 0.0f;
    if (sControl && sAct != NO_ACT && !(sAct == ATTACK && ArmsOnlyName(sActName) && going > 10.0f)) {
        Play(sLegs, sActClip, sActFrame, kQuickFade);
        Finish(sLegs, false);
        return;
    }
    if (sControl && sCast != nullptr && sCastLegs && going < 10.0f && !sAir && !sSwim) {
        Play(sLegs, sCast, sCastFrame);
        Finish(sLegs, false);
        return;
    }
    if (sChange.clip && going < 10.0f && !sAir && !sCrouch) {
        Play(sLegs, sChange.clip, sChange.frame, 7);
        Finish(sLegs, false);
        return;
    }
    if (sControl && sIdleClip != nullptr) {
        // Only the medium stance has fidgets of its own. The others borrow its arm and head movements on top of their pose.
        const bool own = !sLit || strcmp(Stance(), "BOTH_STAND2") == 0;
        Play(sLegs, own ? sIdleClip : Find(Stance()), own ? sIdleFrame : 0.0f);
        Finish(sLegs, false);
        return;
    }
    if (sControl && sSwim) {
        const Clip* swim = Find(sMoveF != 0 || sMoveR != 0 || Down(ImGuiKey_Space) ? "BOTH_SWIMFORWARD" : "BOTH_SWIM_IDLE1");
        Play(sLegs, swim, sLegs.clip == swim ? fmodf(sLegs.frame + swim->fps / 20.0f, (float)swim->frames) : 0.0f);
        Finish(sLegs, true);
        return;
    }
    // Swinging from a standstill uses the whole body, and so does turning right around with the blade, wherever he is.
    if (sControl && sPhase != READY && sSwing != nullptr && ((going < 10.0f && !sAir && !sCrouch) || Spins(sSwing))) {
        Play(sLegs, sSwing, sSwingFrame, sPhase == PARRY ? 1 : kQuickFade);
        Finish(sLegs, false);
        return;
    }
    // A dip in the ground is not a fall yet, so his feet keep going.
    if (sControl && sAir && !(sAirTicks >= 6 && sAirTicks < 9 && strcmp(sAirClip, "BOTH_INAIR1") == 0)) {
        const Clip* up = Find(sAirClip);
        if (p->actor.velocity.y <= 0.0f && !sJumpHeld) { // on the way down, and no longer asking for more
            static const char* const kHang[][4] = { { "BOTH_INAIR1", "BOTH_INAIRBACK1", "BOTH_INAIRLEFT1", "BOTH_INAIRRIGHT1" },
                                                    { "BOTH_FORCEINAIR1", "BOTH_FORCEINAIRBACK1", "BOTH_FORCEINAIRLEFT1", "BOTH_FORCEINAIRRIGHT1" } };
            sAirWay = std::max(0, Carried(1.0f, 1.0f));
            Play(sLegs, Find(kHang[sForced][sAirWay]), 0.0f);
        } else if (up != nullptr) { // the leap itself, then its last pose
            Play(sLegs, up, sLegs.clip == up ? std::min(sLegs.frame + up->fps / 20.0f, (float)(up->frames - 1)) : 0.0f, kQuickFade);
        }
        Finish(sLegs, false);
        return;
    }
    const float speed = sControl ? p->linearVelocity * 30.0f / BodyScale() : fabsf(p->linearVelocity) * 30.0f / kUnit;
    const bool back = sControl ? sMoveF < 0 && !sFixed : ABS((s16)(p->yaw - p->actor.shape.rot.y)) > 0x5000;
    const Clip* clip;
    float stepWidth = 0.0f; // minimum separation in hip widths for upright strides
    float natural = 0.0f; // speed at which the clip plays at its own rate
    if (sLand > 0 && speed < 20.0f && !sCrouch) {
        const Clip* land = Find(sLandClip);
        Play(sLegs, land, sLegs.clip == land ? sLegs.frame + land->fps / 20.0f : 0.0f, kQuickFade);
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
        clip = !sLit ? Find(back ? "BOTH_WALKBACK1" : "BOTH_WALK1") : Find(back ? kWalkBack[sType] : kWalk[sType]);
        natural = 110.0f;
        // The child's boots are wider relative to the distance between the hip joints.
        stepWidth = LINK_IS_ADULT ? 1.5f : 1.85f;
    } else {
        clip = !sLit ? Find(back ? "BOTH_RUNBACK1" : "BOTH_RUN1") : Find(back ? kRunBack[sType] : kRun[sType]);
        natural = 250.0f;
        stepWidth = 1.25f;
    }
    if (clip == nullptr) {
        return;
    }
    const float rate = natural > 0.0f ? std::clamp(speed / natural, 0.4f, 1.5f) : 1.0f;
    const float frame = sLegs.clip == clip ? fmodf(sLegs.frame + clip->fps / 20.0f * rate, (float)clip->frames) : 0.0f;
    Play(sLegs, clip, frame);
    Finish(sLegs, true, stepWidth);
}

void PickTorso(Player* p) {
    if (sControl && (sAct == ROLL || sAct == ATTACK || sAct == KICK || sAct == WALL_GRAB || sAct == DOWN)) {
        Play(sTorso, sActClip, sActFrame, kQuickFade);
        Finish(sTorso, false);
        return;
    }
    if (sControl && sCast != nullptr) {
        Play(sTorso, sCast, sCastFrame);
        Finish(sTorso, false);
        return;
    }
    if (sControl && sPhase != READY && sSwing != nullptr) {
        Play(sTorso, sSwing, sSwingFrame, sPhase == PARRY ? 1 : kQuickFade);
        Finish(sTorso, false);
        return;
    }
    if (sControl && sThrow != HELD) { // arm out, guiding it
        const Clip* pull = Find("BOTH_SABERPULL");
        Play(sTorso, pull, sTorso.clip == pull ? std::min(sTorso.frame + 1.0f, 6.0f) : 0.0f);
        Finish(sTorso, false);
        return;
    }
    if (sChange.clip) {
        Play(sTorso, sChange.clip, sChange.frame, 7);
        Finish(sTorso, false);
        return;
    }
    // Walking with one blade and crouching keep the upper body in its stance; everything else moves as a whole.
    const bool stance = (sControl && sCrouch) || (sLit && sType == SINGLE && (sLegs.clip == Find("BOTH_WALK2") ||
                                                                      sLegs.clip == Find("BOTH_WALKBACK2")));
    if (stance) {
        Play(sTorso, Find(Stance()), 0.0f);
    } else {
        Play(sTorso, sLegs.clip, sLegs.frame, sAir ? kQuickFade : kFadeTicks);
    }
    Finish(sTorso, sLand == 0 && !sAir && sAct == NO_ACT);
}

// Shields are out of use, and a sword he does not own is not put in his hand when he changes age.
void PutAwayOldGear(Player* p) {
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) != EQUIP_VALUE_SHIELD_NONE) {
        Inventory_ChangeEquipment(EQUIP_TYPE_SHIELD, EQUIP_VALUE_SHIELD_NONE);
    }
    if (p->currentShield != PLAYER_SHIELD_NONE) {
        p->currentShield = PLAYER_SHIELD_NONE;
    }
    for (int i = 1; i < (int)ARRAY_COUNT(gSaveContext.equips.buttonItems); i++) { // he can carry sticks, but not hold one
        if (gSaveContext.equips.buttonItems[i] == ITEM_STICK) {
            gSaveContext.equips.buttonItems[i] = ITEM_NONE;
            gSaveContext.equips.cButtonSlots[i - 1] = SLOT_NONE;
        }
    }
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_KOKIRI && !CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_KOKIRI)) {
        Inventory_ChangeEquipment(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_NONE);
        if (gSaveContext.equips.buttonItems[0] == ITEM_SWORD_KOKIRI) {
            gSaveContext.equips.buttonItems[0] = ITEM_NONE;
        }
    }
}

// A footstep on whatever he is standing on.
void Step(Player* p, bool heavy) {
    // In the game's own order: earth, sand, stone, flesh, shallow and deep water, tall grass, lava, grass, bridge, wood, soft
    // earth, ice, carpet. Academy steps on flesh and ice as if they were stone.
    static const char* const kFloor[] = { "dirt", "sand", "stone", "stone", "water", "water", "grass", "mud",
                                          "grass", "wood", "wood", "dirt", "stone", "rug", "dirt", "snow" };
    static const bool kStep[] = { true, false, true, true, false, false, true, false,
                                  true, false, false, true, true, true, true, true };
    if (!(p->actor.bgCheckFlags & 1) && sAct != WALL_RUN && sAct != WALL_UP) {
        return;
    }
    const int floor = std::min<int>(p->floorSfxOffset, 15);
    PlayOneOf(std::string("step/") + kFloor[floor] + (heavy ? "_run" : kStep[floor] ? "_step" : "_walk"), 1, 4);
}

// Sounds go with the frames that went by since the last tick, whichever clip it is.
void PlayEvents(Player* p, const Track& t, const Clip* was, float wasAt, bool legs) {
    if (t.clip == nullptr || !sControl) {
        return;
    }
    const bool same = t.clip == was, wrapped = same && t.frame < wasAt;
    for (const Event& e : t.clip->events) {
        const float f = (float)e.frame;
        const bool passed = !same ? f <= t.frame : wrapped ? f > wasAt || f <= t.frame : f > wasAt && f <= t.frame;
        if (e.legs != legs || !passed || (e.chance != 0 && Rand_ZeroOne() * 100.0f >= (float)e.chance)) {
            continue;
        }
        if (e.sound == "step") {
            Step(p, e.heavy);
        } else if (e.sound.rfind("saber/", 0) == 0 && !sLit) {
            continue;
        } else if (e.high > 0) {
            PlayOneOf(e.sound, e.low, e.high);
        } else {
            PlaySound(e.sound);
        }
    }
}

int sWallWait = 0;

// Attacks that let the Force come back while they run.
bool FreeMove(const std::string& n) {
    return n == "BOTH_ROLL_STAB" || n == "BOTH_LUNGE2_B__T_" || n == "BOTH_A2_STABBACK1" || n == "BOTH_ATTACK_BACK" ||
           n == "BOTH_CROUCHATTACKBACK1" || n == "BOTH_SPINATTACK6" || n == "BOTH_SPINATTACK7";
}

// What the blade, or a boot, met since the last tick. Link's own update wipes this, so it runs just before.
void HitSounds(Player* p) {
    static int hitWait = 0;
    hitWait = std::max(0, hitWait - 1);
    for (int i = 0; i < 2; i++) {
        ColliderQuad& quad = p->meleeWeaponQuads[i];
        if (sControl && (quad.base.atFlags & AT_HIT)) {
            if (hitWait == 0) {
                hitWait = 3;
                if (sAct == KICK) {
                    PlayOneOf("melee/punch", 1, 4);
                } else if (quad.base.atFlags & AT_BOUNCED) {
                    PlayOneOf("saber/saberblock", 1, 9);
                } else {
                    PlayOneOf("saber/saberhit", 1, 3);
                }
            }
            quad.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
        }
    }
}

void UpdateSound(Player* p, bool on, bool scene, bool byHand) {
    UpdateFx();
    if (sGrip.target && sGrip.level > 1) {
        KeepLoop(GRIPPING, "force/grip", 1.0f, 1.0f);
    }
    const bool wasSensing = sSense;
    UpdateSpeed();
    UpdateRage();
    TapSwitch();
    if (sProtect && (sProtectAge += 50.0f * (sSlowing ? sScale : 1.0f)) >= sProtectLength) {
        sProtect = false;
    }
    if (sProtect) {
        KeepLoop(GUARDING, "force/protectloop", 1.0f, 1.0f);
    }
    if (!sControl) { // something else took over
        StopGrip(false);
        StopZap();
        StopHeal();
    }
    if (sRipple.age < 500.0f) {
        if (sRipple.age < 200.0f) { // stays with his hand at first
            sRipple.at = sLeftHand;
        }
        sRipple.age += 50.0f * (sSlowing ? sScale : 1.0f);
    }
    Math_StepToF(&sBodyRoom, sAir && !Swinging() ? 1.0f : 0.0f, 0.34f);
    Math_StepToF(&sHeadRoom, Swinging() ? 0.0f : LINK_IS_ADULT ? 3.5f : 2.0f, 1.0f);
    sGlowSize = Between(2.55f, 3.0f);
    sCoreSize = Between(0.775f, 1.225f);
    sHiltGlow = Between(5.5f, 5.75f);
    // The blade lights up whatever is near it.
    if (sLight == nullptr) {
        Lights_PointNoGlowSetInfo(&sLightInfo, 0, 0, 0, 0, 0, 0, 0);
        sLight = LightContext_InsertLight(gPlayState, &gPlayState->lightCtx, &sLightInfo);
    }
    static const u8 kShine[][3] = { { 51, 102, 255 }, { 51, 255, 51 }, { 255, 51, 51 }, { 255, 255, 51 }, { 255, 128, 26 }, { 230, 51, 255 } };
    const u8* c = kShine[sColor];
    const float reach = on ? ((sType == STAFF ? 35.2f : 44.0f) * 1.4f + Between(0.0f, 3.0f)) * sExtend * (LINK_IS_ADULT ? 0.866f : 0.6f) : 0.0f;
    Lights_PointNoGlowSetInfo(&sLightInfo, (s16)sBladeMiddle.x, (s16)sBladeMiddle.y, (s16)sBladeMiddle.z, c[0], c[1], c[2], (s16)reach);
    static bool wasOn = false;
    if (on && sExtend == 0.0f) {
        PlaySound("saber/saberon", WEAPON);
    } else if (!on && wasOn && !scene) {
        PlaySound(byHand ? "saber/saberoff" : "saber/saberoffquick", WEAPON);
    }
    wasOn = on;
    if (on && (sThrow == HELD || sType == DUAL)) {
        KeepLoop(HUM, "saber/saberhum4", 1.0f, 1.0f);
    }
    if (on && sThrow != HELD) { // fades with distance and leans to whichever side it is on
        const View& v = gPlayState->view;
        const Vec3f d = { sThrowPos.x - v.eye.x, sThrowPos.y - v.eye.y, sThrowPos.z - v.eye.z };
        const float dist = std::max(1.0f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z));
        const float yaw = atan2f(v.lookAt.x - v.eye.x, v.lookAt.z - v.eye.z);
        const float side = (d.z * sinf(yaw) - d.x * cosf(yaw)) / dist; // 1 is straight to the right
        const float loud = std::clamp(1.0f - (dist / kUnit - 256.0f) * 0.0008f, 0.0f, 1.0f);
        KeepLoop(FLYING, sThrow == AWAY ? "saber/saberspin1" : "saber/saberhum4", loud * std::min(1.0f, 1.0f - side),
                 loud * std::min(1.0f, 1.0f + side));
    }
    sWallWait = std::max(0, sWallWait - 1);
    // The Force comes back ten points a second, but not while the saber is out there or in the middle of acrobatics.
    const bool using_ = sSpeed || sRage.level || wasSensing || sProtect || sHeal || sZap || sGrip.target ||
                        sThrow != HELD || (sAir && sForced) || sAct == FLIP || sAct == WALL_RUN || sAct == WALL_UP ||
                        sAct == WALL_GRAB || (sAct == ATTACK && !FreeMove(sActName));
    if (!using_ && !(sUsingForcePool && gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS)) {
        sForce = std::min(sForceMax, sForce + (sRage.recovery > 0.0f ? 0.25f : 0.5f));
    }
    if (sForceFlash > 0) {
        if (sForceFlash % 8 == 4) {
            PlaySound("force/noforce");
        }
        sForceFlash--;
    }
}

void SetType(int type, Player* p) {
    sType = type;
    sChange = {};
    sIdleClip = nullptr;
    sIdleTicks = 0;
    sExtend = 0.0f;
    StopSwing(p);
    sThrow = HELD;
}

void Update() {
    if (gPlayState == nullptr) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    const bool toggle = KeyPressed(0, ImGui::IsKeyDown(ImGuiKey_1)), nextType = KeyPressed(1, ImGui::IsKeyDown(ImGuiKey_2)),
               nextColor = KeyPressed(2, ImGui::IsKeyDown(ImGuiKey_3));

    const bool on = CVarGetInteger(CVAR_ENHANCEMENT("JediMode.Enabled"), 1) != 0;
    if (sActive && !on) {
        Leave(p);
        StopSpeed();
        StopHeal();
        sSense = sProtect = false;
        sRage = {};
    }
    sActive = on;
    if (!on) {
        sMenuSaber = -1;
    }
    const s8 held = p->heldItemAction;
    if (sActive && held >= PLAYER_IA_SWORD_CS && held <= PLAYER_IA_SWORD_BIGGORON) { // he has a better one now
        Player_UseItem(gPlayState, p, ITEM_NONE);
    }
    sItem = held != PLAYER_IA_NONE;
    sHandOver = sItem || !sActive ? 0 : std::max(0, sHandOver - 1);
    if (toggle || nextType) {
        sIdleClip = nullptr;
        sIdleTicks = 0;
    }
    if (sActive && toggle) {
        if (sItem) {
            sMenuSaber = sType;
        } else {
            sLit = !sLit;
            StopSwing(p);
        }
    }
    // The equipment page runs while gameplay is paused. Let the native item action finish putting it away.
    if (sMenuSaber >= 0 && gPlayState->pauseCtx.state == 0 && !Busy(p) && gPlayState->csCtx.state == CS_STATE_IDLE &&
        gPlayState->msgCtx.msgMode == MSGMODE_NONE && !(p->stateFlags1 & PLAYER_STATE1_START_CHANGING_HELD_ITEM)) {
        if (sItem) {
            if (p->heldItemId != ITEM_NONE) {
                Player_UseItem(gPlayState, p, ITEM_NONE);
            }
        } else if (sAct == NO_ACT && !sCast) {
            SetType(sMenuSaber, p);
            sMenuSaber = -1;
            sHandOver = 0;
            sLit = true;
        }
    } else if (sActive && nextType) {
        SetType((sType + 1) % BLADE_TYPE_MAX, p);
    }
    if (sActive && nextColor) {
        sColor = (sColor + 1) % 6;
    }
    sPowerShow = std::max(0, sPowerShow - 1);
    sGuardWait = std::max(0, sGuardWait - 1);
    if (!KnowsStyle(sStyle) && sPhase == READY && sAct == NO_ACT) {
        sStyle = 2;
    }
    // Track both keys even during dialogue or item use. Holding one through the transition isn't a new press.
    const bool canPickPower = sActive && !sItem && gPlayState->msgCtx.msgMode == MSGMODE_NONE &&
                              !(p->stateFlags1 & PLAYER_STATE1_TALKING);
    if (KeyPressed(29, Down(ImGuiKey_R)) && canPickPower) {
        PickPower(1);
    }
    if (KeyPressed(30, Down(ImGuiKey_Q)) && canPickPower) {
        PickPower(-1);
    }
    if (sActive) {
        PutAwayOldGear(p);
    }
    if (!sControl && (p->stateFlags1 & PLAYER_STATE1_GETTING_ITEM)) {
        sShowedOff = true;
    }
    const bool scene = gPlayState->csCtx.state != CS_STATE_IDLE;
    // The climb flag clears before the pull-up finishes. Only follow it from a climbable wall.
    sWallClimb = sActive && ((p->actionFunc == Player_Action_8084BF1C && p->av1.actionVar1 != 0) ||
                             (sWallClimb && p->actionFunc == Player_Action_8084BDFC));
    const bool hidden = !sActive || sItem || Busy(p) || scene;
    UpdateSaberChange(p, hidden);
    const bool ignite = sLit && !hidden && !OnBelt();
    if (hidden || OnBelt()) {
        sExtend = 0.0f;
    }
    UpdateSound(p, ignite, scene, toggle);
    Math_StepToF(&sExtend, ignite ? 1.0f : 0.0f, 1.0f / kBladeTicks);
    if (hidden || (!sControl && !CanPose(p))) {
        sPoseValid = sLegs.valid = sTorso.valid = false;
        return;
    }
    const Clip *legs = sLegs.clip, *torso = sTorso.clip;
    const float legsAt = sLegs.frame, torsoAt = sTorso.frame;
    PickLegs(p);
    PickTorso(p);
    PlayEvents(p, sLegs, legs, legsAt, true);
    PlayEvents(p, sTorso, torso, torsoAt, false);
    if (!sLegs.valid || !sTorso.valid) {
        return;
    }
    sPose = sLegs.out;
    std::copy(sTorso.out.rot + kUpper, sTorso.out.rot + kLimbs, sPose.rot + kUpper);
    std::copy(sTorso.out.blade, sTorso.out.blade + 2, sPose.blade);
    if (sControl) {
        // Academy takes the hips' own motion back out of the spine, so a swing is the same whatever his legs are doing. Only in
        // a flip or a spin does the rest of him go along with his hips.
        static float carry = 0.0f;
        const bool goes = sAct == FLIP || sAct == WALL_RUN || Spins(sLegs.clip) || Spins(sTorso.clip);
        Math_StepToF(&carry, goes ? 1.0f : 0.0f, 0.34f);
        const Quat over = Blend({ 1.0f, 0.0f, 0.0f, 0.0f }, Mul(sLegs.out.rot[2], Back(sTorso.out.rot[2])), carry, false);
        const Quat chest = sPose.rot[kUpper], now = Mul(over, chest);
        // His head keeps looking where the swing has it looking, as far as his neck lets it.
        const Quat ahead = { sqrtf(0.5f), 0.0f, 0.0f, sqrtf(0.5f) };
        Quat h = Mul(Mul(Mul({ now.w, -now.x, -now.y, -now.z }, chest), sPose.rot[kHead]), { ahead.w, 0.0f, 0.0f, -ahead.z });
        if (h.w < 0.0f) {
            h = { -h.w, -h.x, -h.y, -h.z };
        }
        const float pi = 3.14159265f, most = 0.9f, off = 2.0f * acosf(std::min(h.w, 1.0f));
        if (off > most) {
            const float to = most * (pi - off) / (pi - most) * 0.5f, k = sinf(to) / sinf(off * 0.5f);
            h = { cosf(to), h.x * k, h.y * k, h.z * k };
        }
        sPose.rot[kUpper] = now;
        sPose.rot[kHead] = Mul(h, ahead);
    }
    if (sControl && sIdleClip != nullptr && sLit && strcmp(Stance(), "BOTH_STAND2") != 0) {
        const Pose rest = Sample(*sIdleClip, 0.0f), now = Sample(*sIdleClip, sIdleFrame);
        for (int l = kUpper; l < kLimbs; l++) {
            const Quat& r = rest.rot[l];
            sPose.rot[l] = Mul(Mul(now.rot[l], { r.w, -r.x, -r.y, -r.z }), sPose.rot[l]);
        }
    }
    FitBoots(p);
    if (sControl && !sFixed && !sAir && !sSwim && sAct == NO_ACT && sMoveR != 0 &&
        !(sPhase != READY && sSwing != nullptr && Spins(sSwing))) {
        // Strafing turns the hips toward the way he is going while his chest stays facing forward.
        const float turn = (sMoveF == 0 ? 45.0f : 22.0f) * (sMoveR < 0 ? 1.0f : -1.0f) * (sMoveF < 0 ? -1.0f : 1.0f);
        const float half = turn * (3.14159265f / 360.0f);
        sPose.rot[2] = Mul({ cosf(half), 0.0f, sinf(half), 0.0f }, sPose.rot[2]);
    }
    if (sExtend > 0.0f || sChange.clip) {
        ClearHands(p);
    }
    sPoseValid = true;
    KeepGhost(p);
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
    const Vec3f head = { p->actor.world.pos.x, p->actor.world.pos.y + (sCrouch || sAct == ROLL ? 36.0f : 60.0f) * k, p->actor.world.pos.z };
    const Vec3f target = { head.x, head.y + 16.0f * k, head.z };
    if (!sCamValid) {
        sCamTarget = target;
    } else {
        sCamTarget = Lerp(sCamTarget, target, 0.5f);
    }
    CameraLine(head, sCamTarget, &sCamTarget);
    const float range = std::max(20.0f, 80.0f * CVarGetFloat(CVAR_ENHANCEMENT("JediMode.CameraDistance"), 1.25f) - 60.0f * SpeedView()) * k;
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
    // Eighty degrees across, or up to a hundred and twenty during Force Speed, on a 4:3 picture.
    gPlayState->view.fovy = atanf(0.75f * tanf((40.0f + 20.0f * SpeedView()) * (3.14159265f / 180.0f))) * (360.0f / 3.14159265f);
    // The rest of the game (sound, distance checks) asks the camera where it is.
    Camera* cam = gPlayState->cameraPtrs[CAM_ID_MAIN];
    cam->eye = cam->eyeNext = eye;
    cam->at = at;
}

// The pose is only swapped in while drawing, so the game's own animation logic never sees it.
void DrawBegin() {
    SetCamera();
    if (gPlayState == nullptr || !sActive || sItem || (sExtend <= 0.0f && Busy(GET_PLAYER(gPlayState)))) {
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
    if (!OnBelt()) {
        p->leftHandType = PLAYER_MODELTYPE_LH_CLOSED;
        p->rightHandType = PLAYER_MODELTYPE_RH_CLOSED;
        p->leftHandDLists = &gPlayerLeftHandClosedDLs[gSaveContext.linkAge];
        p->rightHandDLists = &sPlayerRightHandClosedDLs[gSaveContext.linkAge];
    }

    if (sPoseValid) {
        Vec3s* j = p->skelAnime.jointTable;
        // The game shrinks the child's root by 0.64 except during some scripted motion.
        const auto flags = p->skelAnime.movementFlags;
        const float xz = !LINK_IS_ADULT && (flags & 4) && !(flags & 1) ? 0.64f : 1.0f;
        const float y = !LINK_IS_ADULT && (flags & 4) && !(flags & 2) ? 0.64f : 1.0f;
        j[0] = { (s16)(sPose.root.x * xz), (s16)(sPose.root.y * y), (s16)(sPose.root.z * xz) };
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

// For pictures too big to load in one block.
void LoadTexTile(Gfx*& g, const Tex& t) {
    gDPPipeSync(g++);
    gSPTexture(g++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureTile(g++, (uintptr_t)t.data, G_IM_FMT_RGBA, G_IM_SIZ_32b, t.w, t.h, 0, 0, t.w - 1, t.h - 1, 0, G_TX_CLAMP,
                       G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
}

constexpr float kBladeUnit = 86.549f; // one of Academy's units, in the space the blade is drawn in

struct Row {
    Vec3f mid, side;
    float v;
};

// A ribbon through the given rows, each reaching the same way to both sides.
void DrawRibbon(GraphicsContext* gfxCtx, Gfx*& g, const Tex& t, const Row* rows, int count) {
    Vtx* vtx = (Vtx*)Graph_Alloc(gfxCtx, count * 2 * sizeof(Vtx));
    for (int i = 0; i < count * 2; i++) {
        const Row& r = rows[i / 2];
        const float side = (i & 1) ? 1.0f : -1.0f;
        vtx[i] = {};
        vtx[i].v.ob[0] = (s16)(r.mid.x + r.side.x * side);
        vtx[i].v.ob[1] = (s16)(r.mid.y + r.side.y * side);
        vtx[i].v.ob[2] = (s16)(r.mid.z + r.side.z * side);
        vtx[i].v.tc[0] = (s16)((i & 1) ? (t.w - 1) * 32 : 0);
        vtx[i].v.tc[1] = (s16)(r.v * (float)((t.h - 1) * 32));
        vtx[i].v.cn[0] = vtx[i].v.cn[1] = vtx[i].v.cn[2] = vtx[i].v.cn[3] = 255;
    }
    gSPVertex(g++, (uintptr_t)vtx, count * 2, 0);
    for (int i = 0; i < count - 1; i++) {
        gSP2Triangles(g++, i * 2, i * 2 + 1, i * 2 + 2, 0, i * 2 + 1, i * 2 + 3, i * 2 + 2, 0);
    }
}

// Academy strings some twenty soft glows along the blade, adding their light together, and lays a white-hot core over them.
// Added light cannot be drawn here, so the glows were summed up beforehand into one picture: a rounded end that runs into
// the blade's even middle.
void DrawLight(GraphicsContext* gfxCtx, Gfx*& g, const std::string& color, float start, float end, const Vec3f& eye) {
    const float dir = end > start ? 1.0f : -1.0f;
    const Vec3f a = { start, 0, 0 }, b = { end, 0, 0 };
    auto across = [&](const Vec3f& p, float size) {
        return Scaled(Cross({ dir, 0, 0 }, { eye.x - p.x, eye.y - p.y, eye.z - p.z }), size * kBladeUnit);
    };
    auto outward = [&](const Vec3f& p, const Vec3f& side) { // away from the blade, flat to the camera
        return Scaled(Cross(side, { eye.x - p.x, eye.y - p.y, eye.z - p.z }), 1.0f);
    };
    auto shift = [](const Vec3f& p, const Vec3f& d, float by) { return Vec3f{ p.x + d.x * by, p.y + d.y * by, p.z + d.z * by }; };

    const float size = sGlowSize * kBladeUnit, wide = size * 1.12f; // a touch wider at the hilt
    const Vec3f sa = across(a, sGlowSize * 1.12f), sb = across(b, sGlowSize);
    Vec3f oa = outward(a, sa), ob = outward(b, sb);
    if (oa.x * dir > 0.0f) {
        oa = { -oa.x, -oa.y, -oa.z };
    }
    if (ob.x * dir < 0.0f) {
        ob = { -ob.x, -ob.y, -ob.z };
    }

    // Academy's Dynamic Glow blurs the light across the screen itself, about eight and a half dots of 320 any way, so the
    // haze reaches further around a blade that is further off. The picture was blurred beforehand the same way,
    // and goes underneath because the blade stays white-hot through it.
    if (auto it = sTex.find("haze_" + color); it != sTex.end()) {
        const Vec3f to = { eye.x - (start + end) * 0.5f, eye.y, eye.z };
        const float far_ = sqrtf(to.x * to.x + to.y * to.y + to.z * to.z) / kBladeUnit;
        const float reach = 3.0f + 0.0446f * std::clamp(far_, 40.0f, 400.0f), big = reach * kBladeUnit;
        const Vec3f ha = across(a, reach), hb = across(b, reach);
        const float in = std::min(big, fabsf(end - start) * 0.5f);
        LoadTexTile(g, it->second);
        const Row haze[] = { { shift(a, oa, big), ha, 0.0f },
                             { { start + dir * in, 0, 0 }, ha, 1.0f },
                             { { end - dir * in, 0, 0 }, hb, 1.0f },
                             { shift(b, ob, big), hb, 0.0f } };
        DrawRibbon(gfxCtx, g, it->second, haze, 4);
    }

    LoadTexTile(g, sTex["blob_" + color]);
    const float h = sHiltGlow * kBladeUnit;
    const Vec3f sh = Scaled(sa, h);
    const Row hilt[] = { { shift(a, oa, h), sh, 0.0f }, { shift(a, oa, -h), sh, 1.0f } };
    DrawRibbon(gfxCtx, g, sTex["blob_" + color], hilt, 2);

    LoadTexTile(g, sTex["halo_" + color]);
    const float inner = std::min(size, fabsf(end - start) * 0.5f);
    const Row halo[] = { { shift(a, oa, wide), sa, 0.0f },
                         { { start + dir * inner, 0, 0 }, sa, 1.0f },
                         { { end - dir * inner, 0, 0 }, sb, 1.0f },
                         { shift(b, ob, size), sb, 0.0f } };
    DrawRibbon(gfxCtx, g, sTex["halo_" + color], halo, 4);

    // The core's picture is thick at the hilt and narrows toward the tip.
    LoadTexTile(g, sTex["core_" + color]);
    const Row core[] = { { { start - dir * kBladeUnit, 0, 0 }, across(a, sCoreSize), 1.0f }, { b, across(b, sCoreSize), 0.0f } };
    DrawRibbon(gfxCtx, g, sTex["core_" + color], core, 2);
}

// While a swing is under way the drawn blade is also what does the hitting.
void HitWithBlade(PlayState* play, Player* p, int slot, Vec3f base, Vec3f tip) {
    static constexpr u32 kDamage[] = { DMG_SLASH_MASTER, DMG_SLASH_KOKIRI, DMG_SLASH_MASTER, DMG_SLASH_GIANT };
    ColliderQuad* quad = &p->meleeWeaponQuads[slot];
    const bool thrown = slot == 0 && sThrow != HELD;
    const bool special = !thrown && sAct == ATTACK && !ArmsOnlyName(sActName);
    quad->info.toucher.dmgFlags = special ? DMG_SLASH_GIANT : kDamage[sType == SINGLE ? sStyle : 0];
    quad->info.toucherFlags = TOUCH_ON | TOUCH_NEAREST;
    func_80090480(play, quad, &p->meleeWeaponInfo[1 + slot], &tip, &base);
}

// Where each blade is and was a tick ago, for what it sets alight.
struct Edge {
    Vec3f base, tip, wasBase, wasTip;
    u32 frame;
    bool thrown;
};
Edge sEdges[2];

// Ganon stops accepting collisions during the final blow. Test the same swept blade against his head.
static bool ThrowHitGanonHead(const BossGanon2* ganon) {
    Edge& edge = sEdges[0];
    if (!edge.thrown || edge.frame + 1 != gPlayState->gameplayFrames) {
        return false;
    }
    const Vec3f& at = ganon->unk_1B8;
    Sphere16 head = { { (s16)at.x, (s16)at.y, (s16)at.z }, ganon->unk_464[0].dim.worldSphere.radius };
    TriNorm tri;
    Vec3f hit;
    Math3D_TriNorm(&tri, &edge.wasBase, &edge.wasTip, &edge.tip);
    if (Math3D_TriVsSphIntersect(&head, &tri, &hit)) {
        return true;
    }
    Math3D_TriNorm(&tri, &edge.wasBase, &edge.tip, &edge.base);
    return Math3D_TriVsSphIntersect(&head, &tri, &hit);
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
    Contact& c = sContact[slot];
    c.reach = std::min(1.0f, c.reach + 0.2f); // grows back once it is clear
    if (sControl) {
        // It sparks and sizzles against anything solid, and gets no further than that. The floor only counts when he means it.
        const float full = length;
        length *= c.reach;
        CollisionPoly* poly = nullptr;
        s32 bgId = 0;
        Vec3f tip, hit;
        b = { start + dir * length * (Swinging() || sThrow != HELD ? 1.0f : 0.95f), 0, 0 };
        Matrix_MultVec3f(&b, &tip);
        if (BgCheck_EntityLineTest1(&play->colCtx, &wa, &tip, &hit, &poly, true, true, true, true, &bgId) && poly != nullptr) {
            const Vec3f n = { COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y), COLPOLY_GET_NORMAL(poly->normal.z) };
            const float whole = Math_Vec3f_DistXYZ(&wa, &tip);
            length *= whole > 0.0f ? std::clamp(Math_Vec3f_DistXYZ(&wa, &hit) / whole, 0.02f, 1.0f) : 1.0f;
            c.reach = length / full;
            if (sType != STAFF || Rand_ZeroOne() < 0.5f) {
                TouchFx(hit, n);
                if (sWallWait == 0) {
                    PlayOneOf("saber/saberhitwall", 1, 3);
                    sWallWait = 2;
                }
            }
            if (c.touching && bgId == BGCHECK_SCENE && Math_Vec3f_DistXYZ(&c.at, &hit) < 60.0f &&
                c.normal.x * n.x + c.normal.y * n.y + c.normal.z * n.z > 0.9f) {
                AddMark(c.at, hit, n, BodyUnit());
            }
            if (sThrow != HELD || sPhase == SWING || sAct == ATTACK) {
                if (DynaPolyActor* solid = DynaPoly_GetActor(&play->colCtx, bgId); solid != nullptr && Breaks(&solid->actor)) {
                    Smash(&solid->actor, p);
                }
            }
            c.touching = true;
            c.at = hit;
            c.normal = n;
        } else {
            c.touching = false;
        }
        b = { start + dir * length, 0, 0 };
        Matrix_MultVec3f(&b, &wb);
        if (slot == 0) {
            sBladeMiddle = Lerp(wa, wb, 0.5f);
        }
    }
    const bool thrown = slot == 0 && sThrow != HELD;
    Edge& e = sEdges[slot];
    if (e.frame != play->gameplayFrames) {
        const bool fresh = e.frame + 1 != play->gameplayFrames;
        e = { wa, wb, fresh ? wa : e.base, fresh ? wb : e.tip, play->gameplayFrames, thrown };
    }
    if (sControl && (thrown || sPhase == SWING || sAct == ATTACK)) {
        if (thrown) {
            // Sweep from the last visible blade even on launch or when the other hand starts a swing.
            p->meleeWeaponInfo[1] = { 1, e.wasTip, e.wasBase };
        }
        HitWithBlade(play, p, slot, wa, wb);
    }
    // Camera position in the blade's own space (rotation and one even scale, so the transpose is most of the inverse).
    MtxF m;
    Matrix_Get(&m);
    const float scale = std::max(1e-9f, m.xx * m.xx + m.yx * m.yx + m.zx * m.zx);
    const Vec3f d = { play->view.eye.x - m.xw, play->view.eye.y - m.yw, play->view.eye.z - m.zw };
    const Vec3f eye = { (m.xx * d.x + m.yx * d.y + m.zx * d.z) / scale, (m.xy * d.x + m.yy * d.y + m.zy * d.z) / scale,
                        (m.xz * d.x + m.yz * d.y + m.zz * d.z) / scale };
    DrawLight(play->state.gfxCtx, g, kColors[sColor], start, start + dir * length, eye);
    sBladeEnds[slot][0] = start;
    sBladeEnds[slot][1] = start + dir * (length + 3.0f * kBladeUnit);
}

Quat FromMatrix(const MtxF& m, float scale) {
    const float xx = m.xx / scale, yy = m.yy / scale, zz = m.zz / scale, t = xx + yy + zz;
    const float xy = m.xy / scale, yx = m.yx / scale, xz = m.xz / scale, zx = m.zx / scale, yz = m.yz / scale, zy = m.zy / scale;
    Quat q;
    if (t > 0.0f) {
        const float s = sqrtf(t + 1.0f) * 2.0f;
        q = { 0.25f * s, (zy - yz) / s, (xz - zx) / s, (yx - xy) / s };
    } else if (xx > yy && xx > zz) {
        const float s = sqrtf(1.0f + xx - yy - zz) * 2.0f;
        q = { (zy - yz) / s, 0.25f * s, (xy + yx) / s, (xz + zx) / s };
    } else if (yy > zz) {
        const float s = sqrtf(1.0f + yy - xx - zz) * 2.0f;
        q = { (xz - zx) / s, (xy + yx) / s, 0.25f * s, (yz + zy) / s };
    } else {
        const float s = sqrtf(1.0f + zz - xx - yy) * 2.0f;
        q = { (yx - xy) / s, (xz + zx) / s, (yz + zy) / s, 0.25f * s };
    }
    return q;
}

// A turn and a move together make a swing around some point: for a hand, his shoulder. Going around that point keeps
// everything at its full length on the way, which a straight line between the two would not.
Vec3f Around(const Vec3f& from, const Vec3f& to, const Quat& turn, float t) {
    const float sine = sqrtf(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z);
    if (sine < 0.03f) {
        return Lerp(from, to, t);
    }
    const Vec3f u = { turn.x / sine, turn.y / sine, turn.z / sine }, d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const float along = u.x * d.x + u.y * d.y + u.z * d.z, half = atan2f(sine, turn.w), cot = turn.w / sine * 0.5f;
    const Vec3f flat = { d.x - u.x * along, d.y - u.y * along, d.z - u.z * along };
    const Vec3f side = { u.y * flat.z - u.z * flat.y, u.z * flat.x - u.x * flat.z, u.x * flat.y - u.y * flat.x };
    const Vec3f arm = { -flat.x * 0.5f - side.x * cot, -flat.y * 0.5f - side.y * cot, -flat.z * 0.5f - side.z * cot };
    const float c = cosf(2.0f * half * t), n = sinf(2.0f * half * t);
    const Vec3f over = { u.y * arm.z - u.z * arm.y, u.z * arm.x - u.x * arm.z, u.x * arm.y - u.y * arm.x };
    auto at = [&](float from_, float arm_, float over_, float u_) { return from_ - arm_ + arm_ * c + over_ * n + u_ * along * t; };
    return { at(from.x, arm.x, over.x, u.x), at(from.y, arm.y, over.y, u.y), at(from.z, arm.z, over.z, u.z) };
}

Quat Turn(const Quat& a, Quat b, float t) { // evenly, unlike a plain blend
    float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (d < 0.0f) {
        b = { -b.w, -b.x, -b.y, -b.z };
        d = -d;
    }
    if (d > 0.9995f) {
        return Blend(a, b, t, false);
    }
    const float w = acosf(std::min(1.0f, d)), n = sinf(w), p = sinf((1.0f - t) * w) / n, q = sinf(t * w) / n;
    return { a.w * p + b.w * q, a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q };
}

// Where the blade was, part way back to the last tick.
MtxF Back(const MtxF& now, const MtxF& was, float t, bool swing = true) {
    const float a = sqrtf(now.xx * now.xx + now.yx * now.yx + now.zx * now.zx);
    const float b = sqrtf(was.xx * was.xx + was.yx * was.yx + was.zx * was.zx);
    const float size = a + (b - a) * t;
    const Quat from = FromMatrix(now, a), to = FromMatrix(was, b), q = Turn(from, to, t);
    Quat turn = Mul(to, { from.w, -from.x, -from.y, -from.z });
    if (turn.w < 0.0f) {
        turn = { -turn.w, -turn.x, -turn.y, -turn.z };
    }
    const Vec3f start = { now.xw, now.yw, now.zw }, end = { was.xw, was.yw, was.zw };
    const Vec3f at = swing ? Around(start, end, turn, t) : Lerp(start, end, t);
    MtxF m = {};
    m.xx = (1 - 2 * (q.y * q.y + q.z * q.z)) * size, m.xy = 2 * (q.x * q.y - q.w * q.z) * size, m.xz = 2 * (q.x * q.z + q.w * q.y) * size;
    m.yx = 2 * (q.x * q.y + q.w * q.z) * size, m.yy = (1 - 2 * (q.x * q.x + q.z * q.z)) * size, m.yz = 2 * (q.y * q.z - q.w * q.x) * size;
    m.zx = 2 * (q.x * q.z - q.w * q.y) * size, m.zy = 2 * (q.y * q.z + q.w * q.x) * size, m.zz = (1 - 2 * (q.x * q.x + q.y * q.y)) * size;
    m.xw = at.x, m.yw = at.y, m.zw = at.z;
    m.ww = 1.0f;
    return m;
}

// Only turned, moved and evenly sized, so it can be taken apart into those.
bool Plain(const MtxF& m) {
    const float a = m.xx * m.xx + m.yx * m.yx + m.zx * m.zx, b = m.xy * m.xy + m.yy * m.yy + m.zy * m.zy,
                c = m.xz * m.xz + m.yz * m.yz + m.zz * m.zz, slack = a * 0.02f;
    return a > 1e-12f && fabsf(a - b) < slack && fabsf(a - c) < slack && fabsf(m.xx * m.xy + m.yx * m.yy + m.zx * m.zy) < slack &&
           fabsf(m.xx * m.xz + m.yx * m.yz + m.zx * m.zz) < slack && fabsf(m.xy * m.xz + m.yy * m.yz + m.zy * m.zz) < slack;
}

} // namespace

// Outside the namespace because OPEN_DISPS declares game functions where it is used.
static void DrawFx(PlayState* play) {
    const u32 frame = play->gameplayFrames;
    if (sGrip.target && sGrip.age > 0) {
        const float neckUnit = kUnit * (sGrip.kind == GripKind::Paw      ? 1.55f
                                        : sGrip.kind == GripKind::Rattle ? 1.0f
                                                                         : 1.25f);
        sGripTrail[frame % 4] = { sLeftHand, sGrip.neck, neckUnit, frame, true };
    }
    auto gripSource = [frame](u32 ticks) -> const GripSource* {
        const auto& source = sGripTrail[(frame - ticks) % 4];
        return source.valid && source.frame == frame - ticks ? &source : nullptr;
    };
    const bool gripping = gripSource(0) || gripSource(1) || gripSource(2);
    if (sFx.empty() && sMarks.empty() && !sRage.level && sMinds.empty() && !gripping) {
        return;
    }
    static Vtx quad[4]; // two units across; the matrix does the rest
    for (int i = 0; i < 4; i++) {
        quad[i] = {};
        quad[i].v.ob[0] = (i & 1) ? 100 : -100;
        quad[i].v.ob[1] = (i & 2) ? 100 : -100;
        quad[i].v.tc[0] = (i & 1) ? 63 * 32 : 0;
        quad[i].v.tc[1] = (i & 2) ? 63 * 32 : 0;
        quad[i].v.cn[0] = quad[i].v.cn[1] = quad[i].v.cn[2] = quad[i].v.cn[3] = 255;
    }
    static Vtx strip[4]; // a scorch only uses the middle band of its picture
    for (int i = 0; i < 4; i++) {
        strip[i] = quad[i];
        strip[i].v.tc[0] = (i & 1) ? 44 * 32 : 20 * 32;
        strip[i].v.tc[1] = (i & 2) ? 39 * 32 : 25 * 32;
    }
    const float k = BodyUnit();
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH);
    gDPSetCombineMode(g++, G_CC_MODULATEIA_PRIM, G_CC_PASS2);
    const Tex* loaded = nullptr;
    auto draw = [&](const Tex* t, Vtx* v, const Vec3f& at, const Vec3f& x, const Vec3f& y, const Color_RGBA8& c, u32 id, const void* key) {
        if (t != loaded) {
            LoadTex(g, *t);
            loaded = t;
        }
        FrameInterpolation_RecordOpenChild(key, (int)id);
        MtxF m = {};
        m.xx = x.x * 0.01f, m.yx = x.y * 0.01f, m.zx = x.z * 0.01f;
        m.xy = y.x * 0.01f, m.yy = y.y * 0.01f, m.zy = y.z * 0.01f;
        m.zz = 0.01f;
        m.xw = at.x, m.yw = at.y, m.zw = at.z, m.ww = 1.0f;
        Matrix_Push();
        Matrix_Put(&m);
        gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        Matrix_Pop();
        FrameInterpolation_RecordCloseChild();
        gDPPipeSync(g++);
        gDPSetPrimColor(g++, 0, 0, c.r, c.g, c.b, c.a);
        gSPVertex(g++, (uintptr_t)v, 4, 0);
        gSP2Triangles(g++, 0, 1, 2, 0, 1, 3, 2, 0);
    };
    if (sTex.count("fx_scorch") && sTex.count("fx_glow")) {
        gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_XLU_DECAL2);
        const Tex *scorch = &sTex["fx_scorch"], *glow = &sTex["fx_glow"];
        auto fade = [](int left) { return (u8)(255 * std::clamp(left, 0, 20) / 20); };
        for (const Mark& m : sMarks) {
            draw(scorch, strip, m.at, m.along, m.side, { 255, 255, 255, fade(200 - m.age) }, m.id, &sMarks);
        }
        for (const Mark& m : sMarks) {
            if (m.age < 30) { // still hot
                draw(glow, strip, m.at, m.along, m.side, { 235, m.heat, m.tint, fade(30 - m.age) }, m.id, &sFxId);
            }
        }
    }
    gDPPipeSync(g++);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    const View& v = play->view;
    const Axes eye = Around({ v.lookAt.x - v.eye.x, v.lookAt.y - v.eye.y, v.lookAt.z - v.eye.z });
    if (!sMinds.empty() && sTex.count("mind_glow") && sTex.count("rage_snowpuff2")) {
        // force_touch.efx flashes blue once. confusion.efx keeps shedding violet sparks around the head.
        for (const auto& entry : sMinds) {
            const Actor* a = entry.first;
            if (!a->draw || !a->update) {
                continue;
            }
            Vec3f head = Middle(a);
            head.y += a->id == ACTOR_EN_TEST ? 24.0f : 16.0f;
            const int age = entry.second.age;
            const auto& glow = sTex.at("mind_glow");
            const auto& puff = sTex.at("rage_snowpuff2");
            for (int i = 0; i < 12; i++) {
                float t = (age - i % 8) / 9.0f;
                if (t >= 0 && t < 1) {
                    float r = (1.3f + t) * kUnit;
                    Vec3f pos = Add(head, eye.f, -12.0f - 12.0f * t);
                    pos = Add(pos, eye.r, cosf(i * 2.4f) * (5.0f + 9.0f * t));
                    pos.y += sinf(i * 2.4f) * (4.0f + 10.0f * t) - 8.0f * t * t;
                    draw(&glow, quad, pos, eye(0, r, 0), eye(0, 0, r), { 45, 185, 255, (u8)(255 * (1 - t)) }, i, &entry.second);
                }
            }
            for (int i = 0; i < 13; i++) {
                const bool spark = i >= 8;
                const int tick = age - i * 2;
                if (tick < 0) {
                    continue;
                }
                const int life = spark ? 20 : 30;
                const float t = (tick % life) / (float)life;
                const float angle = i * 2.4f + tick / life * 1.75f;
                const float r = spark ? 2.7f - t * 2.5f : 5.0f + 3.0f * t;
                Vec3f pos = Add(head, eye.f, -9.0f);
                pos = Add(pos, eye.r, cosf(angle) * (spark ? 6 + 13 * t : 5 + 4 * t));
                pos.y += sinf(angle) * (spark ? 7 + 11 * t : 6 + 5 * t) + t * 4;
                const Color_RGBA8 color = spark ? Color_RGBA8{ 184, 76, 255, (u8)(255 * (1 - t)) }
                                               : Color_RGBA8{ (u8)(191 + 60 * t), (u8)(202 - 96 * t), 255,
                                                              (u8)(88 * sinf(t * 3.14159265f)) };
                draw(spark ? &glow : &puff, quad, pos, eye(0, r, 0), eye(0, 0, r), color, 20 + i, &entry.second);
            }
        }
    }

    if (sRage.level && sSwapped && sTex.count("rage_snowpuff2") && sTex.count("rage_caustic2") && sTex.count("rage_darkpuff")) {
        // rage2.efx emits a group every 300 ms. Each particle keeps its own rotation, lifespan and delay.
        auto noise = [](u32 seed) {
            seed = (seed ^ (seed >> 16)) * 0x7FEB352Du;
            seed = (seed ^ (seed >> 15)) * 0x846CA68Bu;
            return (float)(seed >> 8) / 16777216.0f;
        };
        const int group = (int)(sRage.age / 300.0f);
        for (int pass = 0; pass < 3; pass++) {
            const bool smoke = pass == 0, caustic = pass == 2;
            const Tex& tex = sTex[smoke ? "rage_darkpuff" : caustic ? "rage_caustic2" : "rage_snowpuff2"];
            for (int n = std::max(0, group - 2); n <= group; n++) {
                const u32 seed = (n + 1) * 97 + pass * 31;
                const int count = (pass == 1 ? 3 : 2) + (noise(seed) > 0.5f);
                for (int i = 0; i < count; i++) {
                    const u32 id = seed + i * 7 + 1;
                    const float delay = caustic ? i * 300.0f / count : noise(id) * 400.0f;
                    const float life = (caustic ? 300.0f : 400.0f) + noise(id + 1) * (caustic ? 200.0f : 100.0f);
                    const float t = (sRage.age - n * 300.0f - delay) / life;
                    if (t <= 0.0f || t >= 1.0f) {
                        continue;
                    }
                    const float width = caustic ? (36.0f + 12.0f * noise(id + 2)) * (1.0f - t)
                                                : ((smoke ? 56.0f : 64.0f) + 8.0f * noise(id + 2)) * t;
                    const float radius = width * k * 0.75f, angle = noise(id + 3) * 6.2831853f;
                    const float x = cosf(angle) * radius, y = sinf(angle) * radius;
                    const float alpha = caustic ? 0.36f * t : (smoke ? 0.38f : 1.0f) * (1.0f - t);
                    const Vec3f at = Add(sBody[0], eye.f, (i == 0 ? -9.0f : 0.0f) * k);
                    const Color_RGBA8 color = { (u8)(180 + 75 * noise(id + 4)), (u8)(caustic ? 130 * t : 0),
                                                (u8)(caustic ? 160 * t : 0), (u8)(255.0f * alpha) };
                    draw(&tex, quad, at, eye(0, x, y), eye(0, -y, x), color, id, &sRage);
                }
            }
        }
    }

    for (const Fx& f : sFx) {
        if (f.age < 0) {
            continue;
        }
        const float t = std::min(1.0f, (float)f.age / (float)f.life);
        const float size = (f.size + (f.sizeEnd - f.size) * t) * k;
        const Color_RGBA8 c = { 255, 255, 255, (u8)(255.0f * std::clamp(f.alpha + (f.alphaEnd - f.alpha) * t, 0.0f, 1.0f)) };
        if (f.kind == PUFF) {
            draw(f.tex, quad, f.pos, { eye.r.x * size, eye.r.y * size, eye.r.z * size },
                 { eye.u.x * size, eye.u.y * size, eye.u.z * size }, c, f.id, &sFx);
            continue;
        }
        Vec3f d = f.vel;
        float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        if (len < 0.01f) {
            continue;
        }
        d = { d.x / len, d.y / len, d.z / len };
        // A line reaches out from the start; a tail trails behind as it flies.
        const float half = 0.5f * k * (f.kind == LINE ? len : -(f.length + (f.lengthEnd - f.length) * t));
        const Vec3f at = { f.pos.x + d.x * half, f.pos.y + d.y * half, f.pos.z + d.z * half };
        Vec3f s = { d.y * eye.f.z - d.z * eye.f.y, d.z * eye.f.x - d.x * eye.f.z, d.x * eye.f.y - d.y * eye.f.x };
        const float n = std::max(0.05f, sqrtf(s.x * s.x + s.y * s.y + s.z * s.z));
        draw(f.tex, quad, at, { d.x * half, d.y * half, d.z * half }, { s.x / n * size, s.y / n * size, s.z / n * size }, c, f.id,
             &sFx);
    }
    if (gripping && sTex.count("fx_push")) {
        const Tex* smoke = &sTex.at("fx_push");
        // Use just the alpha of the blue Push texture and tint it with Academy's 60:8:8 Grip color.
        gDPPipeSync(g++);
        gDPSetCombineLERP(g++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        for (int tick = 0; tick < 3; ++tick) {
            const auto* now = gripSource(tick);
            if (!now) {
                continue;
            }
            const auto* prev = gripSource(tick + 1);
            // Sample CG_ForcePushBlur at 60 Hz without advancing the simulation on display frames.
            for (int step = 0; step < (prev ? 3 : 1); ++step) {
                const float age = (tick * 3 + step) / 60.0f;
                const float t = age / 0.12f;
                if (t >= 1.0f) {
                    break;
                }
                const Color_RGBA8 red = { 255, 34, 34, (u8)roundf(60.0f * (1.0f - t)) };
                for (int hand = 0; hand < 2; ++hand) {
                    Vec3f at = hand ? now->hand : now->neck;
                    if (prev) {
                        at = Add(at, Add(hand ? prev->hand : prev->neck, at, -1.0f), step / 3.0f);
                    }
                    const float unit = hand ? k : now->neckUnit;
                    // Move out of the mesh along the sightline without shifting the projected anchor.
                    at = Add(at, Scaled(Add(v.eye, at, -1.0f), (hand ? 3.0f : 13.0f) * unit));
                    for (int side : { -1, 1 }) {
                        const float radius = (8.0f + 2.0f * t) * unit * side;
                        const Vec3f pos = Add(at, eye.r, side * 55.0f * age * unit);
                        const int id = 4 * step + 2 * hand + (side > 0);
                        draw(smoke, quad, pos, eye(0, radius, 0), eye(0, 0, radius), red, id, now);
                    }
                }
            }
        }
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
}

static s32 GhostLimb(PlayState* play, s32 limb, Gfx** dList, Vec3f* pos, Vec3s* rot, void* arg, Gfx** gfx) {
    if (limb == PLAYER_LIMB_L_HAND) {
        *dList = gPlayerLeftHandClosedDLs[gSaveContext.linkAge];
    } else if (limb == PLAYER_LIMB_R_HAND) {
        *dList = sPlayerRightHandClosedDLs[gSaveContext.linkAge];
    } else if (limb == PLAYER_LIMB_SHEATH) {
        *dList = nullptr;
    }
    return false;
}

static void DrawGhosts(PlayState* play) {
    if (sGhosts.empty()) {
        return;
    }
    Player* p = GET_PLAYER(play);
    static const Color_RGB8 kTunic[] = { { 30, 105, 27 }, { 100, 20, 0 }, { 0, 60, 100 } };
    const Color_RGB8 c = kTunic[std::clamp<int>(p->currentTunic, 0, 2)];
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPSegment(POLY_XLU_DISP++, 0x0C, (uintptr_t)D_80116280);
    for (size_t i = 0; i + 1 < sGhosts.size(); i++) { // the newest is where he stands
        Ghost& g = sGhosts[i];
        // Academy leaves one with every picture it draws, each a fifth solid; that is about three to a tick.
        const float one = 0.196f * g.left / g.life, solid = 1.0f - (1.0f - one) * (1.0f - one) * (1.0f - one);
        FrameInterpolation_RecordOpenChild(&sGhosts, (int)g.id);
        gDPPipeSync(POLY_XLU_DISP++);
        gDPSetEnvColor(POLY_XLU_DISP++, c.r, c.g, c.b, (u8)(255.0f * solid));
        Matrix_Push();
        Matrix_SetTranslateRotateYXZ(g.pos.x, g.pos.y, g.pos.z, &g.rot);
        Matrix_Scale(p->actor.scale.x, p->actor.scale.y, p->actor.scale.z, MTXMODE_APPLY);
        POLY_XLU_DISP = SkelAnime_DrawFlex(play, p->skelAnime.skeleton, g.joints, p->skelAnime.dListCount, GhostLimb, nullptr,
                                           nullptr, POLY_XLU_DISP);
        Matrix_Pop();
        FrameInterpolation_RecordCloseChild();
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

// A bubble of bent light: the piece of the picture behind it, squeezed into Academy's own half sphere and slowly turning.
// What Force Sense makes of something: red for enemies, green for friends, blue for what is hidden or false, yellow for the
// rest. Beginners only sense what lives or hides.
static bool Sensed(PlayState* play, const Actor* a, Color_RGB8* color) {
    // Don't paint false walls back over the revealed passage.
    if ((a->flags & ACTOR_FLAG_REACT_TO_LENS) && play->roomCtx.curRoom.lensMode != LENS_MODE_HIDE_ACTORS) {
        return false;
    }
    const int level = PowerLevel(POWER_SENSE);
    const Grasp kind = GraspOf(a);
    if (a->category == ACTORCAT_ENEMY || a->category == ACTORCAT_BOSS || a->id == ACTOR_EN_SW) {
        *color = { 255, 0, 0 };
    } else if (a->category == ACTORCAT_NPC) {
        *color = { 0, 255, 0 };
    } else if (a->flags & ACTOR_FLAG_REACT_TO_LENS) {
        *color = { 0, 0, 255 };
        return true;
    } else if (level >= 2 && (kind == PICKUP || kind == BOMB || a->id == ACTOR_EN_BOX)) {
        *color = { 255, 255, 0 };
    } else {
        return false;
    }
    static const float kRange[] = { 512.0f, 1024.0f, 2048.0f, 4096.0f };
    const View& v = play->view;
    const Vec3f d = { a->world.pos.x - v.eye.x, a->world.pos.y - v.eye.y, a->world.pos.z - v.eye.z };
    const float far_ = std::max(1.0f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z)), range = kRange[level] * kUnit;
    if (far_ < 128.0f * kUnit) {
        return true;
    }
    const Vec3f l = { v.lookAt.x - v.eye.x, v.lookAt.y - v.eye.y, v.lookAt.z - v.eye.z };
    const float n = std::max(0.01f, sqrtf(l.x * l.x + l.y * l.y + l.z * l.z));
    // The farther off it is, the straighter he has to look.
    return far_ <= range && (d.x * l.x + d.y * l.y + d.z * l.z) / (far_ * n) >= 0.25f + 0.74f * far_ / range;
}

// Everything he senses is drawn a second time, colored, over a copy of the screen that knows nothing of the walls. That copy
// is then laid half see-through over the real screen, so only those things stand out.
static void DrawSensed(PlayState* play) {
    constexpr size_t kRoom = 24576, kEach = 6144;
    static std::vector<Gfx> room[3][2];
    static int turn = 0;
    GraphicsContext* gfxCtx = play->state.gfxCtx;
    std::vector<Gfx>* mine = room[turn = (turn + 1) % 3];
    mine[0].resize(kRoom), mine[1].resize(kRoom);
    Gfx *const opa = gfxCtx->polyOpa.p, *const xlu = gfxCtx->polyXlu.p;
    const CollisionCheckContext hits = play->colChkCtx;
    gfxCtx->polyOpa.p = mine[0].data(), gfxCtx->polyXlu.p = mine[1].data();
    int count = 0;
    FrameInterpolation_RecordOpenChild(&sSense, 0);
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* a = play->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            Color_RGB8 c;
            if (a->update == nullptr || a->init != nullptr || a->draw == nullptr || cat == ACTORCAT_PLAYER || !Sensed(play, a, &c) ||
                !Object_IsLoaded(&play->objectCtx, a->objBankIndex) || (size_t)(gfxCtx->polyOpa.p - mine[0].data()) + kEach > kRoom ||
                (size_t)(gfxCtx->polyXlu.p - mine[1].data()) + kEach > kRoom) {
                continue;
            }
            gDPPipeSync(gfxCtx->polyOpa.p++);
            gDPSetFogColor(gfxCtx->polyOpa.p++, c.r, c.g, c.b, 0); // the same thick mist at any distance, so dark things glow too
            gSPFogFactor(gfxCtx->polyOpa.p++, 0, 165);
            gDPPipeSync(gfxCtx->polyXlu.p++);
            gDPSetFogColor(gfxCtx->polyXlu.p++, c.r, c.g, c.b, 0);
            gSPFogFactor(gfxCtx->polyXlu.p++, 0, 165);
            const auto shadow = a->shape.shadowDraw;
            a->shape.shadowDraw = nullptr;
            Actor_Draw(play, a);
            a->shape.shadowDraw = shadow;
            count++;
        }
    }
    FrameInterpolation_RecordCloseChild();
    gSPEndDisplayList(gfxCtx->polyOpa.p++);
    gSPEndDisplayList(gfxCtx->polyXlu.p++);
    gfxCtx->polyOpa.p = opa, gfxCtx->polyXlu.p = xlu;
    play->colChkCtx = hits; // drawing some of them twice should not make them hit twice
    if (count == 0) {
        return;
    }
    OPEN_DISPS(gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    FB_CopyToFramebuffer(&g, 0, gReusableFrameBuffer, false, nullptr);
    gsSPSetFB(g++, gReusableFrameBuffer);
    gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, mine[0].data());
    Gfx_SetupDL_25Xlu(gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, mine[1].data());
    g = POLY_XLU_DISP;
    gDPPipeSync(g++);
    const LightContext& air = play->lightCtx;
    g = Gfx_SetFog2(g, air.fogColor[0], air.fogColor[1], air.fogColor[2], 0, air.fogNear, air.fogFar);
    gsSPResetFB(g++);
    gDPSetScissor(g++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    FB_DrawFromFramebuffer(&g, gReusableFrameBuffer, 150);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(gfxCtx);
    CLOSE_DISPS(gfxCtx);
}

// Rays all around the edge of his sight, two pictures of them slowly turning and breathing.
static void DrawSense(PlayState* play) {
    if (!sSense || gReusableFrameBuffer < 0) {
        return;
    }
    DrawSensed(play);
    const View& v = play->view;
    const Axes a = Around({ v.lookAt.x - v.eye.x, v.lookAt.y - v.eye.y, v.lookAt.z - v.eye.z });
    const float high = 20.0f * tanf(v.fovy * (3.14159265f / 360.0f)) * 1.01f, wide = high * std::max(4.0f / 3.0f, OTRGetAspectRatio());
    MtxF m = {};
    m.xx = a.r.x * wide * 0.01f, m.yx = a.r.y * wide * 0.01f, m.zx = a.r.z * wide * 0.01f;
    m.xy = a.u.x * high * 0.01f, m.yy = a.u.y * high * 0.01f, m.zy = a.u.z * high * 0.01f;
    m.xz = a.f.x, m.yz = a.f.y, m.zz = a.f.z;
    m.xw = v.eye.x + a.f.x * 20.0f, m.yw = v.eye.y + a.f.y * 20.0f, m.zw = v.eye.z + a.f.z * 20.0f, m.ww = 1.0f;
    OPEN_DISPS(play->state.gfxCtx);
    FrameInterpolation_RecordOpenChild(&sSense, 1);
    Matrix_Push();
    Matrix_Put(&m);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH | G_ZBUFFER);
    gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_PASS2);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_CLD_SURF2);
    const float t = sSenseAge * 0.001f;
    for (int i = 0; i < 2; i++) {
        auto it = sTex.find(i == 0 ? "sense_1" : "sense_2");
        if (it == sTex.end()) {
            continue;
        }
        const Tex& tex = it->second;
        LoadTexTile(g, tex);
        Vtx* vtx = (Vtx*)Graph_Alloc(play->state.gfxCtx, 4 * sizeof(Vtx));
        const float turn = t * (i == 0 ? 5.0f : 2.0f) * (3.14159265f / 180.0f);
        const float size = 0.5f / (1.4f + (i == 0 ? 0.05f : 0.07f) * sinf((1.0f + t * 0.1f) * 2.0f * 3.14159265f));
        for (int k = 0; k < 4; k++) {
            const float x = k & 1 ? 1.0f : -1.0f, y = k & 2 ? 1.0f : -1.0f;
            vtx[k] = {};
            vtx[k].v.ob[0] = (s16)(x * 100.0f), vtx[k].v.ob[1] = (s16)(y * 100.0f);
            vtx[k].v.tc[0] = (s16)((0.5f + (x * cosf(turn) - y * sinf(turn)) * size) * (float)(tex.w * 32));
            vtx[k].v.tc[1] = (s16)((0.5f + (x * sinf(turn) + y * cosf(turn)) * size) * (float)(tex.h * 32));
            vtx[k].v.cn[0] = vtx[k].v.cn[1] = vtx[k].v.cn[2] = vtx[k].v.cn[3] = 255;
        }
        gSPVertex(g++, (uintptr_t)vtx, 4, 0);
        gSP2Triangles(g++, 0, 1, 2, 0, 1, 3, 2, 0);
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Pop();
    FrameInterpolation_RecordCloseChild();
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawBolts(PlayState* play) {
    if (!sZap && sShocked.empty()) {
        return;
    }
    auto line = sTex.find("fx_bolt");
    if (line == sTex.end()) {
        return;
    }
    static std::vector<Bolt> crawl; // sparks running over whatever was hit
    static u32 made = 0;
    if (made != play->gameplayFrames) {
        made = play->gameplayFrames;
        crawl.clear();
        for (auto& [a, left] : sShocked) {
            const float wide = std::clamp((float)a->colChkInfo.cylRadius, 12.0f, 45.0f), high = std::clamp((float)a->colChkInfo.cylHeight, 25.0f, 110.0f);
            for (int i = 0; i < 4; i++) {
                auto spot = [&]() {
                    const Vec3f o = Anywhere();
                    return Vec3f{ a->world.pos.x + o.x * wide, a->world.pos.y + high * (0.5f + 0.5f * o.y), a->world.pos.z + o.z * wide };
                };
                AddBolt(crawl, spot(), spot(), Between(1.2f, 2.4f), 0);
            }
        }
    }
    const View& v = play->view;
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH);
    gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_PASS2);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    LoadTexTile(g, line->second);
    const float down = (float)(line->second.h * 32), across = (float)(line->second.w * 32);
    FrameInterpolation_RecordOpenChild(&sBolts, (int)(play->gameplayFrames & 0x7FFF)); // each picture of it is new
    for (const std::vector<Bolt>* set : { &sBolts[0], &sBolts[1], &crawl }) {
        for (const Bolt& b : *set) {
            const int n = (int)b.line.size();
            Vec3f from = b.line[0], last = b.line[n - 1];
            const float far_ = std::max(1.0f, Math_Vec3f_DistXYZ(&from, &last)), unit = std::min(50.0f, 14000.0f / (far_ + 200.0f));
            Matrix_Push();
            Matrix_Translate(from.x, from.y, from.z, MTXMODE_NEW);
            Matrix_Scale(1.0f / unit, 1.0f / unit, 1.0f / unit, MTXMODE_APPLY);
            gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            Matrix_Pop();
            Vtx* vtx = (Vtx*)Graph_Alloc(play->state.gfxCtx, n * 2 * sizeof(Vtx));
            for (int i = 0; i < n; i++) {
                const Vec3f& c = b.line[i];
                const Vec3f& one = b.line[std::max(0, i - 1)];
                const Vec3f& two = b.line[std::min(n - 1, i + 1)];
                const Vec3f d = { two.x - one.x, two.y - one.y, two.z - one.z }, e = { c.x - v.eye.x, c.y - v.eye.y, c.z - v.eye.z };
                Vec3f side = { d.y * e.z - d.z * e.y, d.z * e.x - d.x * e.z, d.x * e.y - d.y * e.x };
                const float t = (float)i / (float)(n - 1);
                const float w = b.wide * (1.0f - t * t * 0.85f) * kUnit / std::max(0.001f, sqrtf(side.x * side.x + side.y * side.y + side.z * side.z));
                for (int k = 0; k < 2; k++) {
                    const float s = k ? w : -w;
                    Vtx& out = vtx[i * 2 + k];
                    out = {};
                    out.v.ob[0] = (s16)((c.x - from.x + side.x * s) * unit);
                    out.v.ob[1] = (s16)((c.y - from.y + side.y * s) * unit);
                    out.v.ob[2] = (s16)((c.z - from.z + side.z * s) * unit);
                    out.v.tc[0] = (s16)(k ? across - 32.0f : 0.0f);
                    out.v.tc[1] = (s16)(i & 1 ? down - 32.0f : 0.0f);
                    out.v.cn[0] = out.v.cn[1] = out.v.cn[2] = out.v.cn[3] = 255;
                }
            }
            for (int i = 0; i < n - 1; i += 15) {
                const int some = std::min(16, n - i);
                gSPVertex(g++, (uintptr_t)&vtx[i * 2], some * 2, 0);
                for (int k = 0; k < some - 1; k++) {
                    gSP2Triangles(g++, k * 2, k * 2 + 1, k * 2 + 2, 0, k * 2 + 1, k * 2 + 3, k * 2 + 2, 0);
                }
            }
        }
    }
    FrameInterpolation_RecordCloseChild();
    auto flash = sTex.find("fx_flash");
    if (sZap && flash != sTex.end()) {
        static Vtx quad[4];
        for (int i = 0; i < 4; i++) {
            quad[i] = {};
            quad[i].v.ob[0] = (i & 1) ? 100 : -100, quad[i].v.ob[1] = (i & 2) ? 100 : -100;
            quad[i].v.tc[0] = (i & 1) ? 127 * 32 : 0, quad[i].v.tc[1] = (i & 2) ? 127 * 32 : 0;
            quad[i].v.cn[0] = quad[i].v.cn[1] = quad[i].v.cn[2] = quad[i].v.cn[3] = 255;
        }
        LoadTexTile(g, flash->second);
        for (int hand = 0; hand < (sZapBoth ? 2 : 1); hand++) {
            const Vec3f at = hand == 0 ? sLeftHand : sHandPos;
            const float size = Between(14.0f, 26.0f) * kUnit * 0.01f;
            FrameInterpolation_RecordOpenChild(&sZap, hand);
            Matrix_Push();
            Matrix_Translate(at.x, at.y, at.z, MTXMODE_NEW);
            Matrix_ReplaceRotation(&play->billboardMtxF);
            Matrix_RotateZ(Between(0.0f, 6.28f), MTXMODE_APPLY);
            Matrix_Scale(size, size, size, MTXMODE_APPLY);
            gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            Matrix_Pop();
            FrameInterpolation_RecordCloseChild();
            gSPVertex(g++, (uintptr_t)quad, 4, 0);
            gSP2Triangles(g++, 0, 1, 2, 0, 1, 3, 2, 0);
        }
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawRipple(PlayState* play) {
    auto it = sHilts.find("ripple");
    if (sRipple.age >= 500.0f || it == sHilts.end() || gReusableFrameBuffer < 0) {
        return;
    }
    const View& v = play->view;
    const float k = BodyUnit(), left = 500.0f - sRipple.age;
    Vec3f middle;
    f32 w;
    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, &sRipple.at, &middle, &w);
    const Vec3f away = { sRipple.at.x - v.eye.x, sRipple.at.y - v.eye.y, sRipple.at.z - v.eye.z };
    const float dist = sqrtf(away.x * away.x + away.y * away.y + away.z * away.z) / kUnit;
    if (w <= 1.0f || dist < 1.0f) {
        return;
    }
    const float size = std::clamp((sRipple.pull ? sRipple.age : left) * 0.003f, 0.2f, 1.0f) * k;
    const float solid = std::clamp(left * 0.488f, 10.0f, 244.0f) / 255.0f;
    // Out of a screen 480 high, and wide to match.
    const float take = (dist < 128.0f ? 256.0f : dist < 256.0f ? 128.0f : dist < 512.0f ? 64.0f : 32.0f) / 480.0f;
    const float wide = take / std::max(1.0f, OTRGetAspectRatio());
    const float cx = std::clamp(0.5f + 0.5f * middle.x / w * (4.0f / 3.0f) / std::max(1.0f, OTRGetAspectRatio()), wide * 0.5f, 1.0f - wide * 0.5f);
    const float cy = std::clamp(0.5f - 0.5f * middle.y / w, take * 0.5f, 1.0f - take * 0.5f);
    const float turn = sRipple.age * 0.001f * 15.0f * (3.14159265f / 180.0f), c = cosf(turn), n = sinf(turn);

    OPEN_DISPS(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    FB_CopyToFramebuffer(&g, 0, gReusableFrameBuffer, false, nullptr);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    g = POLY_XLU_DISP;
    gDPPipeSync(g++);
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    // Bright while it is strong, a darker lens as it dies away.
    const u8 dim = (u8)(255.0f * std::min(1.0f, 0.45f + solid)), add = (u8)(255.0f * std::max(0.0f, solid - 0.6f) * 0.3f);
    gDPSetCombineLERP(g++, TEXEL0, 0, PRIMITIVE, ENVIRONMENT, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    gDPSetPrimColor(g++, 0, 0, dim, dim, dim, 255);
    gDPSetEnvColor(g++, add, add, add, 255);
    gSPTexture(g++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTextureFilter(g++, G_TF_POINT); // the softer ones need a picture's size, which this one does not have
    // An empty rectangle tells the renderer how the picture is measured: 512 each way.
    gDPSetTextureImageFB(g++, 0, 0, 0, gReusableFrameBuffer);
    gDPImageRectangle(g++, 0, 0, 0, 0, 0, 0, 0, 0, G_TX_RENDERTILE, 512, 512);
    gDPSetTextureImageFB(g++, 0, 0, 0, gReusableFrameBuffer);

    const Axes a = Around(away);
    MtxF m = {};
    const float s = size * 0.02f; // the model is kept at fifty to a unit
    m.xx = a.f.x * s, m.yx = a.f.y * s, m.zx = a.f.z * s;
    m.xy = a.r.x * s, m.yy = a.r.y * s, m.zy = a.r.z * s;
    m.xz = a.u.x * s, m.yz = a.u.y * s, m.zz = a.u.z * s;
    m.xw = sRipple.at.x, m.yw = sRipple.at.y, m.zw = sRipple.at.z, m.ww = 1.0f;
    FrameInterpolation_RecordOpenChild(&sRipple, 0);
    Matrix_Push();
    Matrix_Put(&m);
    gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    FrameInterpolation_RecordCloseChild();
    const std::vector<Vtx>& from = it->second.vtx;
    Vtx* vtx = (Vtx*)Graph_Alloc(play->state.gfxCtx, from.size() * sizeof(Vtx));
    const float time = sRipple.age * 0.001f;
    // Which way the model's sides lie on the screen.
    const float rx = a.r.x * v.up.x + a.r.y * v.up.y + a.r.z * v.up.z, ux = a.u.x * v.up.x + a.u.y * v.up.y + a.u.z * v.up.z;
    const Vec3f across = Cross(a.f, v.up);
    const float rs = a.r.x * across.x + a.r.y * across.y + a.r.z * across.z, us = a.u.x * across.x + a.u.y * across.y + a.u.z * across.z;
    for (size_t i = 0; i < from.size(); i++) {
        vtx[i] = from[i];
        const float y = (float)from[i].v.ob[1] / (35.2f * 50.0f), z = (float)from[i].v.ob[2] / (35.2f * 50.0f);
        float x0 = (y * rs + z * us) * 0.5f, y0 = (y * rx + z * ux) * 0.5f;
        x0 += 0.03f * sinf(((float)(from[i].v.ob[0] + from[i].v.ob[2]) / 50.0f / 1024.0f + time * 2.0f) * 6.2832f);
        y0 += 0.03f * sinf(((float)from[i].v.ob[1] / 50.0f / 1024.0f + time * 2.0f) * 6.2832f);
        const float su = std::clamp(cx + (x0 * c - y0 * n) * wide, 0.0f, 1.0f), sv = std::clamp(cy - (x0 * n + y0 * c) * take, 0.0f, 1.0f);
        vtx[i].v.tc[0] = (s16)(su * 512.0f * 32.0f);
        vtx[i].v.tc[1] = (s16)(sv * 512.0f * 32.0f);
        vtx[i].v.cn[0] = vtx[i].v.cn[1] = vtx[i].v.cn[2] = vtx[i].v.cn[3] = 255;
    }
    for (size_t i = 0; i < from.size(); i += 30) {
        const int count = (int)std::min<size_t>(30, from.size() - i);
        gSPVertex(g++, (uintptr_t)&vtx[i], count, 0);
        for (int t = 0; t < count; t += 3) {
            gSP1Triangle(g++, t, t + 1, t + 2, 0);
        }
    }
    gDPPipeSync(g++);
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
}

// True when this is a blade rather than a boot, a bomb or an arrow.
extern "C" s32 JediMode_IsSaber(const ColliderInfo* weapon) {
    if (!sControl || gPlayState == nullptr || sAct == KICK) {
        return false;
    }
    const Player* p = GET_PLAYER(gPlayState);
    return weapon == &p->meleeWeaponQuads[0].info || weapon == &p->meleeWeaponQuads[1].info;
}

extern "C" s32 JediMode_Cuts(const ColliderInfo* weapon, const ColliderInfo* struck) {
    if (!(struck->bumper.dmgFlags & 8) || !JediMode_IsSaber(weapon)) {
        return false;
    }
    const CollisionCheckContext& c = gPlayState->colChkCtx;
    for (int i = 0; i < c.colACCount; i++) {
        const Collider* o = c.colAC[i];
        if (o == nullptr || o->actor == nullptr || !Breaks(o->actor)) {
            continue;
        }
        if (o->shape == COLSHAPE_CYLINDER ? struck == &((const ColliderCylinder*)o)->info
            : o->shape == COLSHAPE_QUAD   ? struck == &((const ColliderQuad*)o)->info
            : o->shape == COLSHAPE_TRIS
                ? struck >= &((const ColliderTris*)o)->elements[0].info && struck < &((const ColliderTris*)o)->elements[((const ColliderTris*)o)->count].info
                : struck >= &((const ColliderJntSph*)o)->elements[0].info && struck < &((const ColliderJntSph*)o)->elements[((const ColliderJntSph*)o)->count].info) {
            return true;
        }
    }
    return false;
}

// How much of a hurt gets through.
extern "C" s32 JediMode_Hurt(s32 damage) {
    static const float kThrough[] = { 1.0f, 0.75f, 0.5f, 0.25f };
    if (sRage.level && sActive && damage > 0) {
        return std::min(damage / (2 * sRage.level), std::max(0, gSaveContext.health - 1));
    }
    if (!sProtect || !sActive || damage <= 0) {
        return damage;
    }
    PlaySound("force/protecthit");
    return (s32)ceilf((float)damage * kThrough[PowerLevel(POWER_PROTECT)]);
}

// The game has worked out that something hurt him, and taken his health for it. Kind is its own: 1 and 2 throw him on his back
// or knock him off his feet a little. As Academy has it, he flinches and moves on, and only a mighty blow lays him out.
extern "C" s32 JediMode_Struck(Player* p, s32 kind, f32 speed, f32 up, s16 yaw) {
    if (!sControl || gPlayState == nullptr || p != GET_PLAYER(gPlayState) || sSwim) {
        return false;
    }
    const int damage = p->actor.colChkInfo.damage;
    if (sProtect && PowerLevel(POWER_PROTECT) == 3) { // it hurts a little, but he does not budge
        return true;
    }
    const float away = (float)yaw * (3.14159265f / 32768.0f);
    auto shove = [&](float by) {
        sVelX += sinf(away) * by;
        sVelZ += cosf(away) * by;
    };
    const bool spinning = sAct == ATTACK || sAct == FLIP || sAct == ROLL || (sPhase == SWING && sSwing != nullptr && (Spins(sSwing) || (sType == SINGLE && sStyle == 3)));
    if (sAct == DOWN) {
        return true;
    }
    if (kind == PLAYER_HIT_RESPONSE_KNOCKBACK_LARGE && sAct != FLIP && sAct != ROLL) {
        StopGrip(false);
        StopZap();
        StopHeal();
        if (CastingRage()) {
            sRooted = sCastHold = 0;
        }
        sCast = nullptr;
        EndAct();
        const s16 off = yaw - ToBinang(sYaw);
        StartAct(p, DOWN, sCrouch ? "BOTH_KNOCKDOWN4" : std::abs((int)off) < 0x4000 ? "BOTH_KNOCKDOWN3" : "BOTH_KNOCKDOWN1");
        sVelX = sVelZ = 0.0f;
        shove(std::max(speed, 4.0f) * 30.0f / BodyScale());
        Launch(p, 0.0f, NA_SE_VO_LI_FALL_L);
        sAirClip = "BOTH_INAIR1";
        p->actor.velocity.y = up;
        p->actor.bgCheckFlags &= ~1;
        p->invincibilityTimer = std::max<s8>(p->invincibilityTimer, 60);
        return true;
    }
    Player_PlayVoiceSfx(p, NA_SE_VO_LI_DAMAGE_S);
    shove(damage < 5 && kind != PLAYER_HIT_RESPONSE_KNOCKBACK_SMALL ? 60.0f : 200.0f);
    if (!spinning && !sZap && !sGrip.target && sThrow == HELD && sAct == NO_ACT) {
        StopSwing(p);
        sCast = Find(Rand_ZeroOne() < 0.5f ? "BOTH_PAIN2" : "BOTH_PAIN3");
        sCastFrame = 0.0f;
        sCastHold = sCast != nullptr ? sCast->frames * 20 / (int)sCast->fps : 0;
        sCastLegs = !sAir && !sCrouch && !sRunning;
    }
    return true;
}

// Points along his blades and everywhere they have been since the last tick. A blade is as hot as any flame.
extern "C" s32 JediMode_BladePoint(s32 i, Vec3f* out) {
    constexpr int kAlong = 8, kPast = 4;
    if (!sControl || sExtend < 1.0f || i >= kAlong * kPast * 2) {
        return false;
    }
    const Edge& e = sEdges[i / (kAlong * kPast)];
    if (gPlayState->gameplayFrames - e.frame > 1) {
        *out = { 0.0f, -32000.0f, 0.0f };
        return true;
    }
    const float t = (float)(i % kAlong) / (float)(kAlong - 1), was = (float)(i / kAlong % kPast) / (float)kPast;
    *out = Lerp(Lerp(e.tip, e.base, t), Lerp(e.wasTip, e.wasBase, t), was);
    return true;
}

extern "C" s32 JediMode_Smashed(const Actor* actor) {
    return sControl && sSmashed == actor;
}

extern "C" s32 JediMode_CutOpen(const Collider* struck) {
    return sControl && gPlayState != nullptr && struck->ac == &GET_PLAYER(gPlayState)->actor && struck->actor != nullptr && Breaks(struck->actor);
}

// Where a blow landed, from the game's own hit handling. True when a blade did it, so the usual flash and clang are left out.
extern "C" s32 JediMode_HitSparks(const ColliderInfo* weapon, const Vec3f* at, s32 alive) {
    if (!JediMode_IsSaber(weapon)) {
        return false;
    }
    const Player* p = GET_PLAYER(gPlayState);
    if (alive) {
        FleshFx(*at);
    } else {
        CutFx(*at, { p->actor.world.pos.x - at->x, 10.0f, p->actor.world.pos.z - at->z });
        PlaySound("cargoexplode");
    }
    return true;
}

// The blur a moving blade leaves for a twenty-fifth of a second, spread over where it has just been. Its front edge is tied
// to the blade itself, so it stays attached at any frame rate.
static void DrawTrail(PlayState* play, Gfx*& g, int hand, int slot) {
    static const Color_RGBA8 kTint[] = { { 0, 64, 255, 255 },  { 0, 255, 0, 255 },  { 255, 0, 0, 255 },
                                         { 255, 255, 0, 255 }, { 255, 64, 0, 255 }, { 220, 0, 255, 255 } };
    constexpr int kEdges = 5;
    MtxF now;
    Matrix_Get(&now);
    Vtx* vtx = (Vtx*)Graph_Alloc(play->state.gfxCtx, kEdges * 2 * sizeof(Vtx));
    for (int i = 0; i < kEdges * 2; i++) {
        vtx[i] = {};
        vtx[i].v.ob[0] = (s16)sBladeEnds[slot][i & 1];
        vtx[i].v.tc[0] = (s16)(63 * 32 * (i / 2) / (kEdges - 1));
        vtx[i].v.tc[1] = (i & 1) ? 0 : 127 * 32;
        vtx[i].v.cn[0] = vtx[i].v.cn[1] = vtx[i].v.cn[2] = vtx[i].v.cn[3] = 255;
    }
    gSPVertex(g++, (uintptr_t)vtx, 2, 0);
    for (int i = 1; i < kEdges; i++) {
        MtxF m = Back(now, sPast[hand].at, 0.8f * (float)i / (float)(kEdges - 1));
        FrameInterpolation_RecordOpenChild(&sPast[hand], slot * 16 + i);
        Matrix_Push();
        Matrix_Put(&m);
        gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        Matrix_Pop();
        FrameInterpolation_RecordCloseChild();
        gSPVertex(g++, (uintptr_t)&vtx[i * 2], 2, i * 2);
    }
    gDPPipeSync(g++);
    gDPSetCombineMode(g++, G_CC_MODULATEIA_PRIM, G_CC_PASS2);
    for (int pass = 0; pass < 2; pass++) {
        const Color_RGBA8 c = pass == 0 ? kTint[sColor] : Color_RGBA8{ 255, 255, 255, 255 };
        LoadTexTile(g, sTex[pass == 0 ? "trail_glow" : "trail_core"]);
        gDPSetPrimColor(g++, 0, 0, c.r, c.g, c.b, c.a);
        for (int i = 0; i < kEdges - 1; i++) {
            gSP2Triangles(g++, i * 2, i * 2 + 1, i * 2 + 2, 0, i * 2 + 1, i * 2 + 3, i * 2 + 2, 0);
        }
    }
    gDPPipeSync(g++);
}

// Outside the namespace because OPEN_DISPS declares game functions where it is used.
constexpr int kLateSize = 512;
static std::vector<Gfx*> sLate;

extern "C" void JediMode_DrawBlades(PlayState* play) {
    if (sLate.empty()) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    for (Gfx* late : sLate) {
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gSPDisplayList(POLY_XLU_DISP++, late);
    }
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
    sLate.clear();
}

static void DrawHilt(PlayState* play, const char* hiltName) {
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
    POLY_XLU_DISP = g;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawBeltHilts(PlayState* play) {
    const float k = LINK_IS_ADULT ? 1.0f : kChildScale;
    const Vec3s angles = ToEuler(BeltRotation());
    for (int hand = 0; hand < (sType == DUAL ? 2 : 1); ++hand) {
        const Vec3f at = BeltPosition(hand);
        Matrix_Push();
        Matrix_Translate(at.x, at.y, at.z, MTXMODE_APPLY);
        Matrix_RotateZYX(angles.x, angles.y, angles.z, MTXMODE_APPLY);
        Matrix_Scale(k, k, k, MTXMODE_APPLY);
        DrawHilt(play, sType == STAFF ? "saber_dual_1" : "saber_1");
        Matrix_Pop();
    }
}

static void DrawHiltAndBlades(PlayState* play, Player* p, const char* hiltName, int hand) {
    DrawHilt(play, hiltName);
    const Hilt& h = sHilts[hiltName];
    OPEN_DISPS(play->state.gfxCtx);
    // The blades wait until everything else see-through is drawn, or distant trees would paint over them.
    Gfx* g;
    Gfx* const late = g = (Gfx*)Graph_Alloc(play->state.gfxCtx, kLateSize * sizeof(Gfx));
    gSPMatrix(g++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH);
    gDPSetCombineMode(g++, G_CC_DECALRGBA, G_CC_PASS2);
    gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    DrawBlade(play, p, g, h.blade1, 1.0f, h.length * sExtend, hand);
    if (h.blade2 != 0.0f) {
        DrawBlade(play, p, g, h.blade2, -1.0f, h.length * sExtend, 1);
    }
    const u32 frame = play->gameplayFrames;
    const bool moving = sControl && (sPhase != READY || sAct == ATTACK || (hand == 0 && sThrow != HELD));
    if (moving && sPast[hand].frame + 1 == frame && sExtend >= 1.0f && sTex.count("trail_glow") && sTex.count("trail_core")) {
        DrawTrail(play, g, hand, hand);
        if (h.blade2 != 0.0f) {
            DrawTrail(play, g, hand, 1);
        }
    }
    Matrix_Get(&sPast[hand].at);
    sPast[hand].frame = frame;
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    assert(g - late <= kLateSize);
    sLate.push_back(late);
    CLOSE_DISPS(play->state.gfxCtx);
}

// Link's head is far bigger than the one these moves were made for. When a blade would cut through it, the blade is
// tipped just far enough to slide past.
static void ClearBall(const char* hiltName, const Vec3f& ball, float radius) {
    const Hilt& h = sHilts[hiltName];
    Vec3f zero = { 0, 0, 0 }, ahead = { 1000.0f, 0, 0 }, o, a;
    Matrix_MultVec3f(&zero, &o);
    Matrix_MultVec3f(&ahead, &a);
    Vec3f d = { a.x - o.x, a.y - o.y, a.z - o.z };
    const float scale = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (scale < 0.001f) {
        return;
    }
    d = { d.x / scale, d.y / scale, d.z / scale };
    const Vec3f c = { ball.x - o.x, ball.y - o.y, ball.z - o.z };
    const float along = c.x * d.x + c.y * d.y + c.z * d.z, dist = sqrtf(c.x * c.x + c.y * c.y + c.z * c.z);
    radius = std::min(radius, dist * 0.95f); // his hand may be closer than that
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

// Jumps tuck his arms and legs in close. Then the blade takes the smallest tilt that clears his head, body and knees all
// at once, easing from one tick to the next.
static void ClearBody(const char* hiltName, int hand) {
    static Vec3f was[2];
    static u32 when[2];
    const Hilt& h = sHilts[hiltName];
    MtxF m;
    Matrix_Get(&m);
    const float scale = sqrtf(m.xx * m.xx + m.yx * m.yx + m.zx * m.zx);
    if (scale < 1e-6f) {
        return;
    }
    const float size = LINK_IS_ADULT ? 1.0f : 0.75f;
    struct Ball {
        Vec3f at;
        float radius;
    } balls[5] = { { sHeadCenter, sHeadKnown ? LINK_IS_ADULT ? 7.0f : 8.0f : 0.0f } };
    for (int i = 0; i < 4; i++) {
        balls[i + 1] = { sBody[i], (i < 2 ? 6.5f : 4.5f) * size * sBodyRoom };
    }
    for (Ball& b : balls) { // into the hand's own space
        const Vec3f d = { b.at.x - m.xw, b.at.y - m.yw, b.at.z - m.zw };
        const float n = 1.0f / (scale * scale);
        b.at = { (m.xx * d.x + m.yx * d.y + m.zx * d.z) * n, (m.xy * d.x + m.yy * d.y + m.zy * d.z) * n,
                 (m.xz * d.x + m.yz * d.y + m.zz * d.z) * n };
        b.radius /= scale;
    }
    const float grow = LINK_IS_ADULT ? 1.0f : kChildScale, near_ = h.blade1 * grow, long_ = h.length * grow;
    auto inside = [&](const Vec3f& d) { // how deep the blades reach into him this way
        float sum = 0.0f;
        for (const Ball& b : balls) {
            const float along = b.at.x * d.x + b.at.y * d.y + b.at.z * d.z;
            for (float way : { 1.0f, -1.0f }) {
                if (way < 0.0f && h.blade2 == 0.0f) {
                    continue;
                }
                const float t = std::clamp(along * way, near_, near_ + long_) * way;
                const float x = b.at.x - d.x * t, y = b.at.y - d.y * t, z = b.at.z - d.z * t;
                sum += std::max(0.0f, b.radius - sqrtf(x * x + y * y + z * z));
            }
        }
        return sum * scale;
    };
    Vec3f best = { 1.0f, 0.0f, 0.0f };
    float least = inside(best) * 20.0f;
    for (int ring = 1; ring <= 15 && least > (float)ring * 6.0f; ring++) {
        const float a = (float)ring * 6.0f * (3.14159265f / 180.0f);
        for (int k = 0; k < 16; k++) {
            const float w = (float)k * (3.14159265f / 8.0f);
            const Vec3f d = { cosf(a), sinf(a) * cosf(w), sinf(a) * sinf(w) };
            const float cost = inside(d) * 20.0f + (float)ring * 6.0f;
            if (cost < least) {
                least = cost;
                best = d;
            }
        }
    }
    const u32 frame = gPlayState->gameplayFrames;
    if (when[hand] + 1 == frame || when[hand] == frame) {
        best = Scaled(Lerp(was[hand], best, 0.5f), 1.0f);
    } else {
        best = Scaled(Lerp({ 1.0f, 0.0f, 0.0f }, best, 0.5f), 1.0f);
    }
    was[hand] = best;
    when[hand] = frame;
    Vec3f axis = { 0.0f, -best.z, best.y };
    const float n = sqrtf(axis.y * axis.y + axis.z * axis.z);
    if (n > 0.001f) {
        axis = { 0.0f, axis.y / n, axis.z / n };
        Matrix_RotateAxis(atan2f(n, best.x), &axis, MTXMODE_APPLY);
    }
}

static void ClearHead(const char* hiltName, int hand) {
    if (sBodyRoom > 0.0f) {
        ClearBody(hiltName, hand);
    } else if (sHeadKnown) {
        ClearBall(hiltName, sHeadCenter, (LINK_IS_ADULT ? 6.5f : 7.5f) + sHeadRoom);
    }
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
            if (hand == 0 && sStaffToss) {
                const Vec3f& offset = sPose.staffOffset;
                Matrix_Translate(offset.x, offset.y, offset.z, MTXMODE_APPLY);
            }
            const Vec3s a = ToEuler(sPose.blade[hand]);
            Matrix_RotateZYX(a.x, a.y, a.z, MTXMODE_APPLY);
        }
        // Keep the rear blade clear of his chest and waist through the uppercut and return.
        if (sType == STAFF && sFrom == BL && !sAir && !sCrouch && sSwing != nullptr && sTorso.clip == sSwing &&
            (sPhase == WINDUP || sPhase == SWING || sPhase == RECOVER || sSwing == Find("BOTH_T7_TR_BL"))) {
            const float room = LINK_IS_ADULT ? 6.9f : 5.2f;
            ClearBall(hiltName, Lerp(sBody[0], sBody[1], 0.5f), room);
            ClearBall(hiltName, sBody[1], room);
            ClearBall(hiltName, sBody[0], room);
        }
        ClearHead(hiltName, hand);
        Matrix_Scale(k, k, k, MTXMODE_APPLY);
    }
    const bool away = hand == 0 && sThrow != HELD;
    if (away) {
        FrameInterpolation_RecordOpenChild(&sThrowSpin, 0);
    }
    DrawHiltAndBlades(play, p, hiltName, hand);
    if (away) {
        FrameInterpolation_RecordCloseChild();
    }
    Matrix_Pop();
}

// Facing an attack without swinging is enough to turn it aside, as long as the blade is in hand.
static bool CanBlock(Player* p) {
    return sControl && !Swinging() && sThrow == HELD && sExtend >= 1.0f && p->invincibilityTimer == 0 && DefenseLevel() > 0 &&
           sGuardWait == 0;
}

// Not every shot is caught: half of them at first, three in four, then ten in eleven, and more during Force Speed.
static bool SlipsPast(Player* p) {
    static const int kChance[] = { 0, 1, 3, 10 };
    bool any = false, past = false;
    for (int cat = 0; cat < ACTORCAT_MAX; cat++) {
        for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            if (GraspOf(a) != SHOT) {
                continue;
            }
            any = true;
            const float far_ = Math_Vec3f_DistXYZ(&a->world.pos, &p->actor.world.pos);
            if (far_ < 160.0f && sShots.count(a) == 0) {
                const int chance = kChance[DefenseLevel()] + (sSpeed ? PowerLevel(POWER_SPEED) * 2 : 0);
                sShots[a] = Rand_ZeroOne() * (float)(chance + 1) < 1.0f;
            }
            past |= far_ < 100.0f && sShots.count(a) != 0 && sShots[a];
        }
    }
    if (!any) {
        sShots.clear();
    }
    return past;
}

// Where a shot goes when it is sent back: at an enemy, wildly at first and dead on for a master.
static float ReturnYaw(Player* p) {
    const Vec3f look = Looking();
    Actor* best = Target(p);
    float bestDist = 1024.0f * kUnit;
    for (int cat : { (int)ACTORCAT_ENEMY, (int)ACTORCAT_BOSS }) {
        for (Actor* a = gPlayState->actorCtx.actorLists[cat].head; a != nullptr && Target(p) == nullptr; a = a->next) {
            const float x = a->world.pos.x - p->actor.world.pos.x, z = a->world.pos.z - p->actor.world.pos.z;
            const float d = std::max(1.0f, sqrtf(x * x + z * z));
            if (a->update != nullptr && a->draw != nullptr && GraspOf(a) != SHOT && d < bestDist && (x * look.x + z * look.z) / d > 0.3f) {
                best = a;
                bestDist = d;
            }
        }
    }
    float x = look.x, z = look.z;
    if (best != nullptr) {
        x = best->world.pos.x - p->actor.world.pos.x, z = best->world.pos.z - p->actor.world.pos.z;
    }
    const float n = std::max(0.01f, sqrtf(x * x + z * z));
    const int level = DefenseLevel();
    const float wild = level >= 3 || (level == 2 && Rand_ZeroOne() < 0.25f) ? 0.0f : level == 2 ? 0.2f : 0.4f;
    return atan2f(x / n + Between(-wild, wild), z / n + Between(-wild, wild));
}

static void PlaceGuard(PlayState* play, Player* p) {
    if (!CanBlock(p) || SlipsPast(p)) {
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
        sGuardWait > 0 && from == sGuarded && GraspOf(from) != SHOT) { // still the blow he has just turned aside
        p->cylinder.base.acFlags &= ~AC_HIT;
        p->actor.colChkInfo.damage = 0;
        return;
    }
    if (!blocked && (p->cylinder.base.acFlags & AC_HIT) && from != nullptr && from->category != ACTORCAT_EXPLOSIVE &&
        CanBlock(p) && !(GraspOf(from) == SHOT && sShots.count(from) != 0 && sShots[from])) {
        const s16 off = Math_Vec3f_Yaw(&p->actor.world.pos, &from->world.pos) - ToBinang(sYaw);
        if (std::abs((int)off) < 0x3800) {
            blocked = true;
            if (p->cylinder.info.acHit != nullptr) {
                p->cylinder.info.acHit->atFlags |= AT_BOUNCED;
            }
        }
    }
    if (!blocked) {
        if (sProtect && PowerLevel(POWER_PROTECT) == 3 && (p->cylinder.base.acFlags & AC_HIT) && p->invincibilityTimer == 0) { // it hurts a little, but he does not budge
            p->cylinder.base.acFlags &= ~AC_HIT;
            Health_ChangeBy(gPlayState, -p->actor.colChkInfo.damage);
            p->actor.colChkInfo.damage = 0;
            p->invincibilityTimer = 28;
        }
        return;
    }
    static const int kWait[] = { 10, 6, 3, 1 };
    sGuardWait = kWait[DefenseLevel()];
    sGuarded = p->shieldQuad.base.acFlags & AC_BOUNCED ? p->shieldQuad.base.ac : from;
    p->shieldQuad.base.acFlags &= ~AC_BOUNCED;
    p->cylinder.base.acFlags &= ~AC_HIT;
    p->actor.colChkInfo.damage = 0;
    static const char* const kSides[] = { "T_", "TR", "TL", "BR", "BL" };
    const std::string g = std::to_string(StyleGroup() >= 6 ? StyleGroup() : 1);
    PlayOneOf("saber/saberblock", 1, 9);
    BlockFx(sBladeMiddle);
    SetPhase(PARRY, Find("BOTH_P" + g + "_S" + g + "_" + kSides[(int)(Rand_ZeroOne() * 4.99f)]));
}

// Rocks and nuts only bounce back off a wooden shield, so for the moment they check, a guarding blade counts as one.
static s8 sRealShield = -1;
static void BeforeActor(void* ref, bool* should) {
    Actor* actor = (Actor*)ref;
    if (gPlayState == nullptr || !*should) {
        return;
    }
    Player* p = GET_PLAYER(gPlayState);
    if (actor != &p->actor) {
        const bool slow = sSlowing && actor != p->naviActor && actor != p->heldActor && actor->parent != &p->actor;
        if (slow) {
            sSlowed.insert(actor);
        }
        Thrown* thrown = FindThrown(actor);
        if ((slow && !sWorldRuns) || (thrown != nullptr && RunThrown(*thrown))) {
            if (thrown == nullptr || thrown->kind == LIVING || thrown->kind == SPIDER) { // a flying pot would only hit itself
                HoldActor(actor, thrown != nullptr && thrown->kind == LIVING);
            }
            *should = false;
            return;
        }
        AnswerHits(actor);
        if (actor == sGrip.target && RunGrip(actor)) {
            *should = false;
            return;
        }
        if (actor == sAlly && CombatTarget(actor)) {
            ResumeCombat(actor);
        } else if (JediMode_MindAffected(actor) && MindReady(actor) && (actor->bgCheckFlags & BGCHECKFLAG_GROUND)) {
            if (actor->id == ACTOR_EN_TEST) {
                MindWalk((EnTest*)actor, gStalfosSlowAdvanceAnim);
            } else if (actor->id == ACTOR_EN_ZF) {
                MindWalk((EnZf*)actor, gZfWalkingAnim);
            } else if (actor->id == ACTOR_EN_WF) {
                MindWalk((EnWf*)actor, gWolfosRunningAnim);
            } else if (actor->id == ACTOR_EN_IK) {
                MindWalk((EnIk*)actor, gIronKnuckleWalkAnim);
            } else if (actor->id == ACTOR_EN_GOMA) {
                auto* g = (EnGoma*)actor;
                EnGoma_SetupChasePlayer(g);
                g->actionFunc = MindLarva;
            }
        }
        if (sStopRolling == actor && GraspOf(actor) == ROLLER) { // a push stops it just as a bomb does
            ((EnGo2*)actor)->collider.base.acFlags |= AC_HIT;
        }
        if (sStopRolling == actor) {
            sStopRolling = nullptr;
        }
    }
    if (!sControl) {
        return;
    }
    if (actor == &p->actor) {
        HitSounds(p);
        TakeGuardHits(p);
    } else if (actor->id == ACTOR_EN_NUTSBALL || actor->id == ACTOR_EN_OKUTA) {
        sRealShield = p->currentShield;
        p->currentShield = PLAYER_SHIELD_DEKU;
        // Its new heading is read from here. The shield drawn on his back writes to it too, so set it at the last moment.
        Matrix_Push();
        Matrix_RotateY(ReturnYaw(p) + 3.14159265f, MTXMODE_NEW);
        Matrix_Get(&p->shieldMf);
        Matrix_Pop();
    }
}

static void AfterActor(void* ref) {
    auto* a = (Actor*)ref;
    GripRecoveryCry(a);
    if (JediMode_MindAffected(a) && !CombatTarget(a)) { // wandering
        if (a->id == ACTOR_EN_TEST) {
            ((EnTest*)a)->headRot.y = 0;
        } else if (a->id == ACTOR_EN_ZF) {
            ((EnZf*)a)->headRot = 0;
        } else if (a->id == ACTOR_EN_WF) {
            ((EnWf*)a)->unk_4D4.y = 0;
        } else if (a->id == ACTOR_EN_GOMA) {
            auto* g = (EnGoma*)a;
            g->eyeYaw = g->eyePitch = 0;
        }
    }
    if (sRealShield >= 0 && gPlayState != nullptr) {
        GET_PLAYER(gPlayState)->currentShield = sRealShield;
        sRealShield = -1;
    }
    if (ref == sSmashed) {
        sSmashed = nullptr;
    }
}

static void RageHits(Player* p) {
    // Scale only confirmed saber hits, after the enemy's own damage table has handled armor and immunity.
    if (p != nullptr && sControl && sAct != KICK && (sRage.level || sRage.recovery > 0.0f)) {
        Actor* last = nullptr;
        for (const ColliderQuad& q : p->meleeWeaponQuads) {
            Actor* target = q.base.at;
            if ((q.base.atFlags & (AT_HIT | AT_BOUNCED)) != AT_HIT || target == nullptr || target == last ||
                (target->category != ACTORCAT_ENEMY && target->category != ACTORCAT_BOSS) || !target->colChkInfo.damage) {
                continue;
            }
            last = target;
            auto& damage = target->colChkInfo.damage;
            if (sRage.level) {
                const int bonus = sRage.level == 3 ? 2 : 1;
                damage = (u8)std::min(255, damage + bonus);
            } else {
                damage = (u8)std::max(1, damage / 2);
            }
        }
    }
}

// Decide whether the world should move between the last tick's hits and this tick's updates.
extern "C" void JediMode_BeginTick(PlayState* play) {
    PrepareForcePool(false);
    UpdateForceCapacity();
    const CollisionCheckContext& c = play->colChkCtx;
    sLastAC.assign(c.colAC, c.colAC + c.colACCount);
    sLastOC.assign(c.colOC, c.colOC + c.colOCCount);
    sSlowed.clear();
    Player* p = GET_PLAYER(play);
    RageHits(p);
    const float rageScale = sRage.level ? kSpeedScale[sRage.level - 1] : 1.0f;
    const float scale = std::min(sSpeed ? sSpeedScale : 1.0f, rageScale);
    const bool want = scale < 1.0f && sActive && p != nullptr && !Busy(p) && play->msgCtx.msgMode == MSGMODE_NONE &&
                      play->csCtx.state == CS_STATE_IDLE;
    if (want && (!sSlowing || sWorldAt > 0.999f)) {
        sScale = scale;
        sSlowing = true;
        sWorldAt = 1.0f;
    } else if (!want && sWorldAt > 0.999f) {
        sSlowing = false; // only ever between two of the world's steps, so nothing jumps
    }
    sWorldRuns = true;
    if (sSlowing) {
        sWorldRuns = sWorldAt + sScale > 1.001f;
        sWorldAt += sScale - (sWorldRuns ? 1.0f : 0.0f);
    }
    UpdateMinds();
}

// How the pictures between ticks should move something: 0 straight, 1 swinging as Link's limbs do, 2 spinning in place.
extern "C" s32 JediMode_ArcKind(const void* key) {
    if (key == &sThrowSpin || (sGrip.target && key == sGrip.target)) {
        return 2;
    }
    return sPoseValid && gPlayState != nullptr && key == GET_PLAYER(gPlayState) ? 1 : 0;
}

extern "C" s32 JediMode_Arc(s32 kind, const MtxF* was, const MtxF* now, f32 step, MtxF* out) {
    if (kind == 0 || !Plain(*was) || !Plain(*now)) {
        return false;
    }
    *out = Back(*was, *now, step, kind == 1);
    return true;
}

extern "C" s32 JediMode_WorldRuns(void) {
    return sWorldRuns;
}

extern "C" s32 JediMode_IsSlowing(void) {
    return sSlowing;
}

extern "C" f32 JediMode_WorldStep(f32 step) {
    return std::clamp(sWorldAt - sScale * (1.0f - step), 0.0f, 1.0f);
}

extern "C" s32 JediMode_IsSlowed(const void* key) {
    const u8 *at = (const u8*)key, *first = (const u8*)sEffectSsInfo.table;
    return sSlowing && (sSlowed.count(key) != 0 || (at >= first && at < first + sEffectSsInfo.tableSize * sizeof(EffectSs)));
}

extern "C" s32 JediMode_UsesForceEnergy(void) {
    return sLoaded && FairyProgression(gSaveContext.ship.quest.id);
}

extern "C" s32 JediMode_ArrowEnergy(void) {
    return JediMode_UsesForceEnergy() ? static_cast<s32>(sForce) : gSaveContext.magic;
}

extern "C" s32 JediMode_VisitFairy(PlayState* play, s32 fountain) {
    if (play->sceneNum != SCENE_GREAT_FAIRYS_FOUNTAIN_MAGIC || fountain < 0 ||
        fountain >= (s32)ARRAY_COUNT(kForceFountains)) {
        return false;
    }
    if (!CVarGetInteger(CVAR_ENHANCEMENT("TimeSavers.SkipMiscInteractions"), 0)) {
        return true;
    }

    // In the short path there is no actor reward frame. Claim once and skip the vanilla item queue.
    const bool first = !ClaimedFairy(fountain);
    GrantFairyEnergy(fountain);
    if (first) {
        static constexpr u16 messages[] = { 0x00E4, 0x00E8, 0x00E9 };
        Message_StartTextbox(play, messages[fountain], nullptr);
    }
    return false;
}

extern "C" s32 JediMode_SenseActive(void) {
    return sSense && sForce > 0.0f && JediMode_IsActive();
}

extern "C" s32 JediMode_IsActive(void) {
    return sActive && gPlayState != nullptr;
}

// Called on the audio thread for every block the game makes, 32 kHz stereo.
extern "C" void JediMode_MixAudio(s16* samples, u32 frames) {
    const float volume = 0.5f * AudioSettings_GetMasterVolume() * (float)CVarGetInteger(CVAR_SETTING("Volume.SFX"), 100) / 100.0f;
    std::lock_guard<std::mutex> lock(sSoundLock);
    auto add = [&](u32 i, float l, float r) {
        samples[i * 2] = (s16)std::clamp((float)samples[i * 2] + l * volume, -32768.0f, 32767.0f);
        samples[i * 2 + 1] = (s16)std::clamp((float)samples[i * 2 + 1] + r * volume, -32768.0f, 32767.0f);
    };
    for (Voice& v : sVoices) {
        for (u32 i = 0; i < frames && v.sound != nullptr; i++) {
            const float a = v.sound->data[v.at];
            add(i, a, a);
            if (++v.at >= v.sound->length) {
                v.sound = nullptr;
            }
        }
    }
    for (Loop& l : sLoops) {
        if (l.sound == nullptr) {
            continue;
        }
        const float left = l.fresh > 0 ? l.left : 0.0f, right = l.fresh > 0 ? l.right : 0.0f;
        l.fresh = std::max(0, l.fresh - 1);
        for (u32 i = 0; i < frames; i++) { // slides to the new loudness so it never clicks
            const float t = (float)(i + 1) / (float)frames, a = l.sound->data[l.at];
            add(i, a * (l.nowLeft + (left - l.nowLeft) * t), a * (l.nowRight + (right - l.nowRight) * t));
            l.at = (l.at + 1) % l.sound->length;
        }
        l.nowLeft = left;
        l.nowRight = right;
        if (l.fresh == 0 && left == 0.0f && right == 0.0f) {
            l.sound = nullptr;
        }
    }
}

extern "C" s32 JediMode_IsControlling(void) {
    return sControl && gPlayState != nullptr;
}

static bool HasGauge() {
    if (!sActive || gPlayState == nullptr) {
        return false;
    }
    for (int i = 0; i < 10; i++) {
        if (sTex.count("digit_" + std::to_string(i)) == 0) {
            return false;
        }
    }
    for (const char* n : { "style_fast", "style_med", "style_strong", "hud_frame", "hud_tic1", "hud_tic2", "hud_tic3", "hud_tic4" }) {
        if (sTex.count(n) == 0) {
            return false;
        }
    }
    return true;
}

// The minimap makes room for the corner gauge.
extern "C" s16 JediMode_MinimapLift(void) {
    return HasGauge() ? 44 : 0;
}

// The three sabers stand in for the three swords on the equipment page, and there are no shields.
extern "C" s32 JediMode_EquipValue(s32 row) {
    if (JediMode_IsActive()) {
        if (row == EQUIP_TYPE_SWORD) {
            return (sMenuSaber >= 0 ? sMenuSaber : sType) + 1;
        }
        if (row == EQUIP_TYPE_SHIELD) {
            return 0;
        }
    }
    return CUR_EQUIP_VALUE(row);
}

extern "C" void JediMode_SelectSaber(s32 type) {
    if (JediMode_IsActive() && type >= 0 && type < BLADE_TYPE_MAX) {
        sMenuSaber = type;
    }
}

extern "C" void* JediMode_SaberIcon(s32 type) {
    auto it = sTex.find("icon_" + std::to_string(type));
    return JediMode_IsActive() && it != sTex.end() && it->second.w == 32 && it->second.h == 32 ? it->second.data : nullptr;
}

// Fills in a name plate the way the menu wants it: 128x16, four bits a pixel, three of brightness and one solid or not.
extern "C" s32 JediMode_SaberName(s32 item, void* out) {
    auto it = sTex.find("name_" + std::to_string(item - ITEM_SWORD_KOKIRI));
    if (!JediMode_IsActive() || it == sTex.end() || it->second.w != 128 || it->second.h != 16) {
        return false;
    }
    u8* to = (u8*)out;
    for (int i = 0; i < 128 * 16; i += 2) {
        auto pixel = [&](int k) {
            const int v = it->second.data[k * 4] >> 5;
            return v << 1 | (v > 0);
        };
        to[i / 2] = (u8)(pixel(i) << 4 | pixel(i + 1));
    }
    return true;
}

// One picture on the screen. Positions and sizes are in Jedi Academy's 640x480; the game's own screen is half that.
static void DrawPic(Gfx*& g, const Tex& t, float x, float y, float w, float h, const Color_RGBA8& c) {
    const s32 left = (s32)lroundf(x * 2.0f), top = (s32)lroundf(y * 2.0f); // quarter pixels
    const s32 wide = (s32)lroundf(w * 2.0f), high = (s32)lroundf(h * 2.0f);
    gDPPipeSync(g++);
    gDPSetPrimColor(g++, 0, 0, c.r, c.g, c.b, c.a);
    gDPLoadTextureTile(g++, (uintptr_t)t.data, G_IM_FMT_RGBA, G_IM_SIZ_32b, t.w, t.h, 0, 0, t.w - 1, t.h - 1, 0, G_TX_CLAMP,
                       G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle(g++, left, top, left + wide, top + high, G_TX_RENDERTILE, 0, 0, (t.w << 12) / wide, (t.h << 12) / high);
}

// Marks what he is really facing: a line from his eyes along the view, and wherever that ends up on the screen.
static bool FindCrosshair(PlayState* play, Vec3f* at, Color_RGBA8* color) {
    Player* p = GET_PLAYER(play);
    float reach = 4096.0f * kUnit;
    const Vec3f from = Eyes(p), dir = Looking();
    if (const Actor* a = Ahead(p, reach); a != nullptr) {
        const Grasp kind = GraspOf(a);
        if (a->category == ACTORCAT_NPC && kind == NOTHING && a->id != ACTOR_EN_SW) { // the gold spiders are filed as people
            *color = { 0, 255, 0, color->a };
        } else if (a->category == ACTORCAT_ENEMY || a->category == ACTORCAT_BOSS || a->id == ACTOR_EN_SW) {
            *color = { 255, 26, 26, color->a };
        } else if (kind != NOTHING && reach < 512.0f * kUnit) { // the Force would take hold of it
            *color = { 51, 128, 255, color->a };
        }
    }
    *at = { from.x + dir.x * reach, from.y + dir.y * reach, from.z + dir.z * reach };
    return true;
}

// Packs made before Grip have the cast animations but no icon or caption.
static void PrepareGripIcon() {
    if (sTex.count("power_grip") && sTex.count("powername_grip")) {
        return;
    }
    static const char* hand[] = { "       ##       ", "    ## ## ##    ", "    ## ## ## ## ", " ## ## ## ## ## ",
                                  " ## ## ## ## ## ", " ## ## ## ## ## ", " ##          ## ", "  ## ####### ## ",
                                  "  ###     ## ## ", "  ##  ####   ## ", "   ##     # ##  ", "    ##     ##   ",
                                  "     #######    ", "     ##   ##    ", "     ##   ##    ", "                " };
    static const char* title[] = { " ###  ####  ##### #### ", "#   # #   #   #   #   #", "#     #   #   #   #   #",
                                   "# ### ####    #   #### ", "#   # # #     #   #    ", "#   # #  #    #   #    ",
                                   " ###  #   # ##### #    " };
    alignas(8) static Color_RGBA8 icon[16 * 16]{}, label[46 * 14]{};
    for (int i = 0; i < 256; ++i) {
        if (hand[i / 16][i % 16] == '#') {
            icon[i] = { 255, 85, 78, 255 };
        }
    }
    for (int i = 0; i < 46 * 14; ++i) {
        if (title[i / 92][i % 46 / 2] == '#') {
            label[i] = { 255, 255, 255, 255 };
        }
    }
    sTex.try_emplace("power_grip", Tex{ 16, 16, (u8*)icon });
    sTex.try_emplace("powername_grip", Tex{ 46, 14, (u8*)label });
}

// The powers he knows in a row, the chosen one large in the middle. It goes away by itself.
static void DrawPowers(Gfx*& g, u8 alpha) {
    if (sPowerShow == 0 || PowerLevel(sPower) == 0) {
        return;
    }
    int count = 0;
    for (int i = 0; i < POWER_MAX; i++) {
        count += PowerLevel(i) > 0;
    }
    PrepareGripIcon();
    const Color_RGBA8 white = { 255, 255, 255, alpha };
    auto pic = [&](const std::string& name, float x, float y, float w, float h, const Color_RGBA8& c) {
        if (auto it = sTex.find(name); it != sTex.end()) {
            DrawPic(g, it->second, x, y, w, h, c);
        }
    };
    auto row = [&](int step, int wanted) {
        float x = step > 0 ? 362.0f : 248.0f;
        for (int i = sPower + step + POWER_MAX; wanted > 0; i += step + POWER_MAX) {
            if (PowerLevel(i % POWER_MAX) > 0) {
                pic(std::string("power_") + kPowerId[i % POWER_MAX], x, 425.0f, 30.0f, 30.0f, white);
                x += 42.0f * (float)step;
                wanted--;
            }
        }
    };
    row(-1, (count - 1) / 2);
    row(1, count / 2);
    pic(std::string("power_") + kPowerId[sPower], 290.0f, 410.0f, 60.0f, 60.0f, white);
    if (auto it = sTex.find(std::string("powername_") + kPowerId[sPower]); it != sTex.end()) {
        DrawPic(g, it->second, 320.0f - (float)it->second.w * 0.5f, 456.0f, (float)it->second.w, (float)it->second.h, { 144, 169, 200, alpha });
    }
}

// A master of Force Sense also sees how much life is left in whatever is near.
static void DrawHealthBars(PlayState* play, Gfx*& g, u8 alpha) {
    auto white = sTex.find("white");
    if (!sSense || PowerLevel(POWER_SENSE) < 3 || white == sTex.end()) {
        return;
    }
    for (int cat : { (int)ACTORCAT_ENEMY, (int)ACTORCAT_BOSS }) {
        for (Actor* a = play->actorCtx.actorLists[cat].head; a != nullptr; a = a->next) {
            Color_RGB8 c;
            auto most = sMostHealth.find(a);
            if (a->update == nullptr || a->draw == nullptr || a->colChkInfo.health == 0 || most == sMostHealth.end() || most->second.second <= 0 ||
                Math_Vec3f_DistXYZ(&a->world.pos, &GET_PLAYER(play)->actor.world.pos) > 422.0f * kUnit || !Sensed(play, a, &c)) {
                continue;
            }
            Vec3f at = { a->world.pos.x, a->world.pos.y + std::clamp((float)a->colChkInfo.cylHeight, 20.0f, 150.0f) + 13.0f * kUnit, a->world.pos.z }, on;
            f32 w;
            SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, &at, &on, &w);
            if (w < 0.01f || fabsf(on.x) > w * 1.5f || fabsf(on.y) > w) {
                continue;
            }
            const float x = 320.0f + 320.0f * on.x / w - 25.0f, y = 240.0f - 240.0f * on.y / w - 5.0f;
            const float hp = (float)a->colChkInfo.health - (sGripHalf.count(a) ? 0.5f : 0.0f);
            const float full = std::clamp(hp / (float)most->second.second, 0.0f, 1.0f) * 48.0f;
            DrawPic(g, white->second, x, y, 50.0f, 5.0f, { 0, 0, 0, alpha });
            if (full >= 1.0f) {
                DrawPic(g, white->second, x + 1.0f, y + 1.0f, full, 3.0f, { 255, 0, 0, alpha });
            }
            if (full <= 47.0f) {
                DrawPic(g, white->second, x + 1.0f + full, y + 1.0f, 48.0f - full, 3.0f, { 110, 110, 110, alpha });
            }
        }
    }
}

// Jedi Academy's corner gauge: Force power around the outside, the saber style in the middle. Dual and staff share the
// medium one there too.
extern "C" void JediMode_DrawHud(PlayState* play) {
    const u8 alpha = (u8)std::clamp((int)play->interfaceCtx.healthAlpha, 0, 255);
    if (!HasGauge() || alpha == 0) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    Gfx* g = OVERLAY_DISP;
    gDPPipeSync(g++);
    gDPSetTextureLUT(g++, G_TT_NONE);
    gDPSetTextureFilter(g++, G_TF_BILERP);
    gDPSetCombineMode(g++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);

    const float right = (float)OTRGetRectDimensionFromRightEdge(SCREEN_WIDTH) * 2.0f, top = 368.0f;
    const Color_RGBA8 white = { 255, 255, 255, alpha };
    DrawPic(g, sTex["hud_frame"], right - 112.0f, top, 112.0f, 112.0f, white);
    static const float kTics[4][2] = { { -65.0f, -5.0f }, { -89.0f, 4.0f }, { -109.0f, 24.0f }, { -119.0f, 48.0f } };
    const bool flash = sForceFlash > 0;
    const float perArc = sForceMax / 4.0f;
    float value = sForce;
    for (int i = 3; i >= 0 && value > 0.0f; i--, value -= perArc) {
        const u8 a = (u8)((float)alpha * std::min(1.0f, value / perArc)), rest = flash ? 0 : 255;
        DrawPic(g, sTex["hud_tic" + std::to_string(i + 1)], right + kTics[i][0], top + kTics[i][1], 56.0f, 56.0f, { 255, rest, rest, a });
    }
    const std::string power = std::to_string((int)sForce);
    float x = right - 107.0f + 6.0f * (float)(3 - power.size());
    for (char c : power) {
        DrawPic(g, sTex[std::string("digit_") + c], x, top + 98.0f, 6.0f, 12.0f,
                flash ? Color_RGBA8{ 255, 0, 0, alpha } : Color_RGBA8{ 92, 134, 184, alpha });
        x += 7.0f;
    }
    if (!sItem) {
        const Color_RGBA8 style = { 255, 255, 255, sLit ? alpha : (u8)(alpha / 3) };
        if (sType != SINGLE || sStyle == 2) {
            DrawPic(g, sTex["style_med"], right - 70.0f, top + 43.0f, 26.0f, 26.0f, style);
        } else if (sStyle == 1) {
            DrawPic(g, sTex["style_fast"], right - 85.0f, top + 69.0f, 24.0f, 24.0f, style);
        } else {
            DrawPic(g, sTex["style_strong"], right - 49.0f, top + 24.0f, 26.0f, 26.0f, style);
        }
    }

    DrawHealthBars(play, g, alpha);
    DrawPowers(g, alpha);

    Vec3f at, on;
    Color_RGBA8 color = white;
    if (sControl && !sFixed && sTex.count("crosshair") && play->pauseCtx.state == 0 && FindCrosshair(play, &at, &color)) {
        f32 w;
        SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, &at, &on, &w);
        if (w > 0.01f && fabsf(on.x) < w * 2.0f && fabsf(on.y) < w) {
            DrawPic(g, sTex["crosshair"], 320.0f + 320.0f * on.x / w - 12.0f, 240.0f - 240.0f * on.y / w - 12.0f, 24.0f, 24.0f, color);
        }
    }
    gDPPipeSync(g++);
    OVERLAY_DISP = g;
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" s32 JediMode_IsPosing(Player* player) {
    return sPoseValid && gPlayState != nullptr && player == GET_PLAYER(gPlayState);
}

// Draw Rage and Protect on the same triangles and interpolated joint matrices as the visible player.
struct PowerSurface {
    Mtx* joints = nullptr;
    Vec3f center;
    const Tex* tex = nullptr;
    float sn, cs, size, scaleS, scaleT, scrollS, scrollT;
    float spinSin, spinCos, thickness, phase;
    bool shield;
} sSurface;

static void BeginPowerSurface(PlayState* play, Player* player) {
    sSurface = {};
    const auto it = sTex.find(sProtect ? "shell" : "rage_body");
    if (!play->flexLimbOverrideMTX || !player->skelAnime.skeleton || it == sTex.end()) {
        return;
    }
    sSurface.tex = &it->second;
    sSurface.shield = sProtect;
    sSurface.joints = *play->flexLimbOverrideMTX;
    MtxF root;
    Matrix_Get(&root);
    sSurface.center = { root.xw, root.yw, root.zw };
    sSurface.cs = Math_CosS(player->actor.shape.rot.y);
    sSurface.sn = Math_SinS(player->actor.shape.rot.y);
    sSurface.size = 1.0f / (76.0f * BodyUnit());
    if (sProtect) {
        // Move the shield along the mesh normals. No part of the background is copied or blended.
        const float t = sProtectAge * 0.001f;
        const bool light = PowerLevel(POWER_PROTECT) == 1;
        const float spin = t * (light ? 200.0f : 100.0f) * (3.14159265f / 180.0f);
        sSurface.spinSin = sinf(spin);
        sSurface.spinCos = cosf(spin);
        sSurface.phase = t * 0.6f * 6.2831853f;
        sSurface.thickness = (light ? 0.75f : 1.3f + 0.45f * sinf(t * 6.2831853f)) * BodyUnit() / (0.01f * 127.0f);
        return;
    }
    // Academy alternates electric and fullbodyelectric2, both scrolling at (0.5, 1) before scaling.
    const float t = sRage.age * 0.001f;
    const bool reverse = (((u32)(sRage.age / 50.0f) * 2654435769u) >> 31) != 0;
    sSurface.scaleS = reverse ? -2.0f : 3.0f;
    sSurface.scaleT = reverse ? -3.5f : 4.5f;
    sSurface.scrollS = remainderf(0.5f * t * sSurface.scaleS, 1.0f);
    sSurface.scrollT = remainderf(t * sSurface.scaleT, 1.0f);
}

static void PowerVertex(Vtx& v, MtxF& m, const Vec3f& origin, const Tex& tex) {
    Vec3f local = { (float)v.v.ob[0], (float)v.v.ob[1], (float)v.v.ob[2] }, pos;
    Matrix_MultVec3fExt(&local, &pos, &m);
    const float dx = pos.x - origin.x, dz = pos.z - origin.z;
    const float x = dx * sSurface.cs - dz * sSurface.sn, z = dx * sSurface.sn + dz * sSurface.cs;
    const float y = pos.y - origin.y;
    if (sSurface.shield) {
        const float a = (x + z * 0.4f) * sSurface.size, b = y * sSurface.size;
        const float sway = 0.12f * sinf(sSurface.phase + (a + b) * 2.0f);
        const float u = 0.5f + a * sSurface.spinCos - b * sSurface.spinSin + sway;
        const float w = 0.5f + a * sSurface.spinSin + b * sSurface.spinCos + sway;
        v.v.tc[0] = (s16)std::clamp(u * tex.w * 32.0f, -32767.0f, 32767.0f);
        v.v.tc[1] = (s16)std::clamp(w * tex.h * 32.0f, -32767.0f, 32767.0f);
        for (int i = 0; i < 3; i++) {
            v.v.ob[i] += (s16)((s8)v.v.cn[i] * sSurface.thickness);
        }
        return;
    }
    const float u = (x + z * 0.52f + y * 0.23f) * sSurface.size;
    const float w = (y - x * 0.18f + z * 0.31f) * sSurface.size;
    v.v.tc[0] = (s16)std::clamp((u * sSurface.scaleS + sSurface.scrollS) * tex.w * 32.0f, -32767.0f, 32767.0f);
    v.v.tc[1] = (s16)std::clamp((w * sSurface.scaleT + sSurface.scrollT) * tex.h * 32.0f, -32767.0f, 32767.0f);
}

// Keep only geometry from a stock limb. Its original material, vertex data and display list stay untouched.
static bool PowerGeometry(PlayState* play, Player* player, Gfx*& g, const Gfx* list, size_t count, Mtx* matrix, const Tex& tex) {
    MtxF joint;
    Matrix_MtxToMtxF(matrix, &joint);
    gSPMatrix(g++, matrix, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    bool drawn = false;
    for (size_t i = 0; i < count; i++) {
        const auto& cmd = list[i].words;
        const u8 op = (u8)(cmd.w0 >> 24);
        if (op == G_ENDDL) {
            return drawn;
        }
        if (op == G_MTX) {
            const u32 offset = (u32)cmd.w1 & 0xFFFFFE;
            if ((cmd.w1 >> 24) != 0x0D || offset % sizeof(Mtx) != 0 || offset / sizeof(Mtx) >= player->skelAnime.dListCount) {
                return false;
            }
            matrix = sSurface.joints + offset / sizeof(Mtx);
            Matrix_MtxToMtxF(matrix, &joint);
            gSPMatrix(g++, matrix, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        } else if (op == G_VTX_OTR_HASH) {
            if (++i >= count) {
                return false;
            }
            const auto& ref = list[i].words;
            const auto vertices = ResourceLoad(((uint64_t)ref.w0 << 32) | (u32)ref.w1);
            if (!vertices) {
                return false;
            }
            const uintptr_t base = (uintptr_t)vertices->GetRawPointer();
            const size_t bytes = vertices->GetPointerSize();
            const size_t offset = cmd.w1 > 0xFFFFF ? cmd.w1 - base : cmd.w1;
            const int n = (cmd.w0 >> 12) & 255, first = ((cmd.w0 >> 1) & 127) - n;
            if (!base || n <= 0 || first < 0 || first + n > 32 || offset > bytes || n * sizeof(Vtx) > bytes - offset) {
                return false;
            }
            Vtx* v = (Vtx*)Graph_Alloc(play->state.gfxCtx, n * sizeof(Vtx));
            memcpy(v, (const void*)(base + offset), n * sizeof(Vtx));
            for (int k = 0; k < n; k++) {
                PowerVertex(v[k], joint, sSurface.center, tex);
            }
            gSPVertex(g++, (uintptr_t)v, n, first);
        } else if (op == G_TRI1 || op == G_TRI2 || op == G_QUAD || op == G_TRI1_OTR || op == G_TRI1_WIDE) {
            *g++ = list[i];
            drawn = true;
        } else if (op == G_SETTIMG_OTR_HASH || op == G_DL_OTR_HASH || op == G_MARKER || op == G_MOVEMEM_OTR) {
            i++;
        } else if (op == G_VTX || op == G_VTX_OTR_FILEPATH || op == G_VTX_WIDE || op == G_MTX_OTR || op == G_BRANCH_Z_OTR) {
            return false;
        }
    }
    return false;
}

static void DrawPowerLimb(PlayState* play, Player* player, int limb) {
    if (limb == PLAYER_LIMB_ROOT) {
        BeginPowerSurface(play, player);
        return;
    }
    if (!sSurface.joints || !play->flexLimbOverrideMTX || limb == PLAYER_LIMB_SHEATH || limb <= 0 || limb >= PLAYER_LIMB_MAX) {
        return;
    }
    const int lod = sDListsLodOffset != 0 && !CVarGetInteger(CVAR_ENHANCEMENT("DisableLOD"), 0);
    auto* part = (LodLimb*)player->skelAnime.skeleton[limb - 1];
    if (!part || !player->leftHandDLists || !player->rightHandDLists || !player->waistDLists) {
        return;
    }
    Gfx* path = part->dLists[lod];
    if (limb == PLAYER_LIMB_L_HAND) {
        path = player->leftHandDLists[lod * 2];
    } else if (limb == PLAYER_LIMB_R_HAND) {
        path = player->rightHandDLists[lod * 2];
    } else if (limb == PLAYER_LIMB_WAIST) {
        path = player->waistDLists[lod * 2];
    }
    Mtx* next = *play->flexLimbOverrideMTX;
    if (next <= sSurface.joints || next > sSurface.joints + player->skelAnime.dListCount || !ResourceMgr_OTRSigCheck((char*)path)) {
        return;
    }
    const auto res = ResourceLoad((const char*)path);
    if (!res || !res->GetInitData() || res->GetInitData()->IsCustom) {
        return;
    }
    const auto* list = (const Gfx*)res->GetRawPointer();
    const size_t count = res->GetPointerSize() / sizeof(Gfx);
    if (list == nullptr || count > 2048) {
        return;
    }
    const Tex& tex = *sSurface.tex;
    OPEN_DISPS(play->state.gfxCtx);
    Gfx* begin = POLY_XLU_DISP;
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Gfx* g = POLY_XLU_DISP;
    gSPClearGeometryMode(g++, G_LIGHTING | G_FOG | G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    if (sSurface.shield) {
        gSPSetGeometryMode(g++, G_ZBUFFER | G_CULL_BACK);
        gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
        const u8 alpha = PowerLevel(POWER_PROTECT) == 1 ? 128 : 230;
        gDPSetPrimColor(g++, 0, 0, 0, 255, 0, alpha);
    } else {
        gSPSetGeometryMode(g++, G_ZBUFFER);
        gDPSetRenderMode(g++, G_RM_PASS, G_RM_ZB_XLU_DECAL2);
        gDPSetPrimColor(g++, 0, 0, 255, 6, 0, 255);
    }
    gDPSetCombineMode(g++, G_CC_MODULATEIA_PRIM, G_CC_PASS2);
    gSPTexture(g++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    const int mask = tex.w == 256 ? 8 : 7;
    gDPLoadTextureTile(g++, (uintptr_t)tex.data, G_IM_FMT_RGBA, G_IM_SIZ_32b, tex.w, tex.h, 0, 0, tex.w - 1, tex.h - 1,
                       0, G_TX_WRAP, G_TX_WRAP, mask, mask, G_TX_NOLOD, G_TX_NOLOD);
    if (PowerGeometry(play, player, g, list, count, next - 1, tex)) {
        gDPPipeSync(g++);
        POLY_XLU_DISP = g;
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    } else {
        POLY_XLU_DISP = begin;
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex) {
    const bool drawAtHand = sGrip.target && sSwapped && player == GET_PLAYER(play);
    const bool drawAtChest = !drawAtHand && sRage.level && sSwapped && player == GET_PLAYER(play);
    if (!drawAtHand && !drawAtChest && limbIndex == PLAYER_LIMB_ROOT && sActive && player == GET_PLAYER(play) &&
        player->actor.scale.y > 0.0f) {
        DrawFx(play);
    }
    if (limbIndex == PLAYER_LIMB_WAIST && sActive && play == gPlayState && player == GET_PLAYER(play) &&
        player->actor.scale.y > 0.0f && OnBelt() && play->csCtx.state == CS_STATE_IDLE &&
        (sSwapped || sItem || HandsOccupied(player) || (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR))) {
        DrawBeltHilts(play);
    }
    // sSwapped is only set for the real player, so pause-screen and Dark Link drawing are unaffected.
    if (!sSwapped || player != GET_PLAYER(play) || player->actor.scale.y < 0.0f) {
        return;
    }
    if ((sRage.level || sProtect) && sPoseValid) {
        DrawPowerLimb(play, player, limbIndex);
    }
    if (limbIndex == PLAYER_LIMB_ROOT) {
        sHeadKnown = false;
    } else if (limbIndex == PLAYER_LIMB_UPPER) {
        const float k = LINK_IS_ADULT ? 1.0f : 0.7f;
        Vec3f chest = { 1100.0f * k, 0.0f, 0.0f }, belly = { 300.0f * k, 0.0f, 0.0f };
        Matrix_MultVec3f(&chest, &sBody[0]);
        Matrix_MultVec3f(&belly, &sBody[1]);
        if (drawAtChest) {
            DrawFx(play);
        }
    } else if (limbIndex == PLAYER_LIMB_R_SHIN || limbIndex == PLAYER_LIMB_L_SHIN) {
        Vec3f knee = { 0.0f, 0.0f, 0.0f };
        Matrix_MultVec3f(&knee, &sBody[limbIndex == PLAYER_LIMB_R_SHIN ? 2 : 3]);
    } else if (limbIndex == PLAYER_LIMB_HEAD) {
        Vec3f middle = LINK_IS_ADULT ? Vec3f{ 150.0f, -330.0f, 0.0f } : Vec3f{ 150.0f, -420.0f, 0.0f };
        Matrix_MultVec3f(&middle, &sHeadCenter);
        sHeadKnown = true;
    } else if ((limbIndex == PLAYER_LIMB_R_FOOT || limbIndex == PLAYER_LIMB_L_FOOT) && sControl && sAct == KICK &&
               Elapsed() > 150.0f && Left() > 150.0f) {
        Vec3f toe = { 700.0f, 0, 0 }, tip;
        Matrix_MultVec3f(&toe, &tip);
        const Vec3f hip = { player->actor.world.pos.x, player->actor.world.pos.y + 30.0f, player->actor.world.pos.z };
        HitWithBlade(play, player, limbIndex == PLAYER_LIMB_R_FOOT ? 0 : 1, hip, tip);
    }
    if (limbIndex == PLAYER_LIMB_R_HAND) {
        Vec3f grip = { 0.0f, 300.0f, 0.0f };
        Matrix_MultVec3f(&grip, &sHandPos);
        if (!OnBelt()) {
            PlaceGuard(play, player);
            DrawSaber(play, player, sType == STAFF ? "saber_dual_1" : "saber_1", 0);
        }
    } else if (limbIndex == PLAYER_LIMB_L_HAND) {
        Vec3f palm = { 300.0f, 0.0f, 0.0f };
        Matrix_MultVec3f(&palm, &sLeftHand);
        if (drawAtHand) {
            DrawFx(play);
        }
        if (sType == DUAL && !OnBelt()) {
            DrawSaber(play, player, "saber_1", 1);
        }
    }
}

static void Register() {
    sLoaded = Load();
    // Use the intensity of each effect as coverage for the port's alpha blender.
    for (const char* name : { "rage_body", "shell" }) {
        const auto it = sTex.find(name);
        if (!sLoaded || it == sTex.end()) {
            continue;
        }
        const bool shield = it->first == "shell";
        const Tex& body = it->second;
        for (int i = 0; i < body.w * body.h; i++) {
            u8* pixel = body.data + i * 4;
            pixel[3] = shield ? (u8)(92 + pixel[0] * 3 / 5) : pixel[0];
            pixel[0] = pixel[1] = pixel[2] = 255;
        }
    }
    COND_HOOK(OnOpenText, sLoaded, OpenForceText);
    COND_VB_SHOULD(VB_GOHMA_STUN_FROM_EYE_HIT, sLoaded, {
        auto* gohma = va_arg(args, BossGoma*);
        auto* hit = va_arg(args, ColliderInfo*);
        if ((gohma->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && gohma->actionFunc != BossGoma_WallClimb &&
            gohma->actionFunc != BossGoma_FloorDamaged && JediMode_IsSaber(hit)) {
            *should = true;
        }
    });
    COND_VB_SHOULD(VB_GANON_HIT_WITH_MASTER_SWORD, sLoaded, {
        auto* ganon = va_arg(args, BossGanon2*);
        auto* hit = va_arg(args, ColliderInfo*);
        // After the sword pickup, every saber stance counts for Ganon's Master Sword checks.
        if (ganon->unk_334 && JediMode_IsSaber(hit)) {
            *should = true;
        }
    });
    COND_VB_SHOULD(VB_GANON_TAKE_FINAL_BLOW, sLoaded, {
        auto* ganon = va_arg(args, BossGanon2*);
        const bool swing = sPhase == SWING || sAct == ATTACK;
        if (ganon->unk_334 && JediMode_IsControlling() && sLit && sExtend >= 1.0f &&
            ((swing && (sThrow == HELD || sType == DUAL)) || ThrowHitGanonHead(ganon))) {
            *should = true;
        }
    });
    COND_VB_SHOULD(VB_PLAY_GREAT_FAIRY_REWARD_CS, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            auto* fairy = va_arg(args, BgDyYoseizo*);
            *should = !ClaimedFairy(fairy->fountainType);
            fairy->givingSpell = *should;
        }
    });
    COND_VB_SHOULD(VB_GIVE_GREAT_FAIRY_UPGRADE, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            auto* fairy = va_arg(args, BgDyYoseizo*);
            *should = false;
            if (!fairy->healing) {
                fairy->healing = true;
                GrantFairyEnergy(fairy->fountainType);
                Interface_ChangeHudVisibilityMode(9);
            }
        }
    });
    COND_VB_SHOULD(VB_HAVE_MAGIC_UPGRADE, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            *should = ClaimedFairy(0);
        }
    });
    COND_VB_SHOULD(VB_USE_MAGIC_METER, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_FILL_MAGIC_METER, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            *should = false;
            RefillForce();
        }
    });
    COND_VB_SHOULD(VB_CHANGE_MAGIC, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            PlayState* play = va_arg(args, PlayState*);
            const int amount = va_arg(args, int);
            const int type = va_arg(args, int);
            s32* result = va_arg(args, s32*);
            *result = ChangeForceEnergy(play, amount, type);
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_HAVE_MAGIC_FOR_LENS, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            *should = sForce >= 1.0f;
        }
    });
    COND_VB_SHOULD(VB_CONSUME_LENS_MAGIC, sLoaded, {
        if (JediMode_UsesForceEnergy()) {
            *should = false;
            SpendForce(1, 1);
        }
    });

    COND_VB_SHOULD(VB_SHOW_CUTSCENE_TEXTBOX, sLoaded, {
        if (va_arg(args, int) == 0x00DD && UseForceFairyDialogue()) {
            *should = false; // Omit the Spin Attack tutorial without changing reward timing.
        }
    });
    COND_VB_SHOULD(VB_SET_TEXT_COLOR, sLoaded, {
        auto* msg = va_arg(args, MessageContext*);
        if (va_arg(args, int) == kForceTextColor && JediMode_UsesForceEnergy() &&
            gSaveContext.language == LANGUAGE_ENG) {
            msg->textColorR = 78;
            msg->textColorG = 112;
            msg->textColorB = 255;
            *should = false;
        }
    });
    COND_VB_SHOULD(VB_USE_DOUBLE_DEFENSE, sLoaded, {
        if (FairyProgression(va_arg(args, int))) {
            *should = false;
        }
    });
    COND_HOOK(OnLoadGame, sLoaded, [](int32_t) {
        sFillForceOnLoad = true;
        sUsingForcePool = false;
    });
    COND_HOOK(OnGameStateMainStart, sLoaded, FilterInput);
    COND_HOOK(ShouldActorUpdate, sLoaded, BeforeActor);
    COND_HOOK(OnActorUpdate, sLoaded, AfterActor);
    COND_HOOK(OnActorDestroy, sLoaded, [](void* ref) {
        sGripCry.erase((Actor*)ref);
        sGripHalf.erase((Actor*)ref);
        sMostHealth.erase((Actor*)ref);
        if (ref == sGrip.target) {
            sGrip = {};
            if (sCast == Find("BOTH_FORCEGRIP_HOLD")) {
                sCast = nullptr;
            }
        }
        if (auto* t = FindThrown((Actor*)ref); t && t->fromGrip) {
            t->actor = nullptr;
            t->fromGrip = false;
        }
        RemoveCombatant((Actor*)ref);
    });
    COND_HOOK(OnSceneInit, sLoaded, [](int16_t) {
        PrepareForcePool(true);
        sMinds.clear();
        EndAlliance();
        sDuelWeapons.clear();
        sDuelContact.clear();
        sDuelShots.clear();
        sShots.clear();
        sMostHealth.clear();
        sGripHalf.clear();
        sWallClimb = false;
        sChange = {};
        sMenuSaber = -1;
        sGuarded = nullptr;
        sControl = sCamValid = sFixed = sShowedOff = false;
        sFx.clear();
        sMarks.clear();
        ForgetThrown();
        sLight = nullptr; // the scene threw its lights away
        sContact[0] = sContact[1] = {};
        sThrow = HELD;
        SetPhase(READY, nullptr);
        EndAct();
        sSlowFall = sSwim = sLeaving = sRunning = false;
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
    COND_HOOK(OnPlayDrawEnd, sLoaded, [] {
        DrawEnd();
        if (sActive && gPlayState != nullptr) {
            DrawGhosts(gPlayState);
            DrawBolts(gPlayState);
            DrawSense(gPlayState);
            DrawRipple(gPlayState);
        }
    });
}

static RegisterShipInitFunc sInit(Register);
