#pragma once
#include "z64.h"
#ifdef __cplusplus
extern "C" {
#endif
// Called after each of Link's limbs is drawn, with that limb's matrix current.
void JediMode_PostLimbDraw(PlayState* play, Player* player, s32 limbIndex);
#ifdef __cplusplus
}
#endif
