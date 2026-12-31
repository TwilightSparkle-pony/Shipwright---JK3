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
// The saber style graphic, and how far the minimap moves up to make room for it.
void JediMode_DrawHud(PlayState* play);
s16 JediMode_MinimapLift(void);
#ifdef __cplusplus
}
#endif
