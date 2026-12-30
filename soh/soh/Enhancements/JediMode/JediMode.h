#pragma once
#include "z64.h"
#ifdef __cplusplus
extern "C" {
#endif
// Called after each of Link's limbs is drawn, with that limb's matrix current.
void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex);
// True while Link is shown in a Jedi pose, so his hidden idle fidgets stay silent.
s32 JediMode_IsPosing(Player* player);
#ifdef __cplusplus
}
#endif
