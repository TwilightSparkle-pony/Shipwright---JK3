#pragma once
#include "z64.h"
#ifdef __cplusplus
extern "C" {
#endif
// Called after each of Link's limbs is drawn, with that limb's matrix current.
void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex);
// True while Link is shown in a Jedi pose, so his hidden idle fidgets stay silent.
s32 JediMode_IsPosing(Player* player);
// True while Jedi Mode is switched on: Tab opens the menu instead of swapping art packs, and Link keeps his detailed model.
s32 JediMode_IsActive(void);
s32 JediMode_SenseActive(void);
static inline s32 JediMode_HasLensVision(PlayState* play) {
    return play->actorCtx.lensActive || JediMode_SenseActive();
}
// Campaign resources. Randomizer, Boss Rush and non-Jedi games keep their own rules.
s32 JediMode_UsesForceEnergy(void);
s32 JediMode_ArrowEnergy(void);
s32 JediMode_VisitFairy(PlayState* play, s32 fountain);
// True while Jedi Mode is moving Link itself: he just drops off ledges instead of leaping from or hanging on them.
s32 JediMode_IsControlling(void);
// The corner gauge and the crosshair, and how far the minimap moves up to make room.
void JediMode_DrawHud(PlayState* play);
s16 JediMode_MinimapLift(void);
// True when this is one of the saber's blades. They cut through the brown boulders that otherwise need a bomb.
s32 JediMode_IsSaber(const ColliderInfo* weapon);
// Whether a blade counts as a bomb against what it struck; ran into this actor's wall; is what set off this collider.
s32 JediMode_Cuts(const ColliderInfo* weapon, const ColliderInfo* struck);
// Actor-specific perception and navigation while under Mind Trick.
s32 JediMode_MindAffected(Actor* actor);
void JediMode_MindWander(Actor* actor, f32 speed);
// Per-actor combat focus and contact handling during Mind Trick.
s32 JediMode_UpdateDuel(PlayState* play, Actor* actor);
Player* JediMode_CombatPlayer(PlayState* play);
Actor* JediMode_Rival(Actor* actor);
void JediMode_CombatContact(PlayState* play, Actor* actor, s16 radius, s16 height);
void JediMode_CombatSpawn(Actor* projectile);
void JediMode_CombatHit(Collider* attack, Collider* defense);
Collider* JediMode_CombatAttack(Collider* attack, Actor** only);
void JediMode_CombatResult(Collider* weapon, Collider* result, Actor* foe);
// What is left of a hurt while Force Protect is up.
s32 JediMode_Hurt(s32 damage);
// Takes over what a hurt does to him. False leaves it to the game.
s32 JediMode_Struck(Player* player, s32 response, f32 speed, f32 up, s16 yaw);
// Points along his blades, for lighting things: false once there are no more.
s32 JediMode_BladePoint(s32 i, Vec3f* out);
s32 JediMode_Smashed(const Actor* actor);
s32 JediMode_CutOpen(const Collider* struck);
// Sparks where a blade landed. False when it was not a blade, and the game shows its usual hit.
s32 JediMode_HitSparks(const ColliderInfo* weapon, const Vec3f* at, s32 alive);
// Force Speed: the world takes a step on only some ticks. BeginTick runs once the last tick's hits are settled.
void JediMode_BeginTick(PlayState* play);
s32 JediMode_WorldRuns(void);
s32 JediMode_IsSlowing(void);
// For the pictures between ticks: whether this actor or effect is slowed, and how far through its step it should be shown.
s32 JediMode_IsSlowed(const void* key);
f32 JediMode_WorldStep(f32 step);
// The blades themselves, after everything else in the world.
void JediMode_DrawBlades(PlayState* play);
// Swings Link's limbs and blades around between ticks. Arc is false when a matrix cannot be taken apart that way.
s32 JediMode_ArcKind(const void* key);
s32 JediMode_Arc(s32 kind, const MtxF* was, const MtxF* now, f32 step, MtxF* out);
// Adds the saber's sounds to a block of the game's own, on the audio thread.
void JediMode_MixAudio(s16* samples, u32 frames);
// The equipment page: which column of a row is worn, picking a saber (0 single, 1 dual, 2 staff), and its picture and name.
s32 JediMode_EquipValue(s32 row);
void JediMode_SelectSaber(s32 type);
void* JediMode_SaberIcon(s32 type);
s32 JediMode_SaberName(s32 item, void* out);
#ifdef __cplusplus
}
#endif
