#ifndef LIGHTING_H
#define LIGHTING_H

#include "game_types.h"

void InitLighting(int width, int height);
void DrawLighting(const Level *lvl, const Player *p, float timeLeft);
void UnloadLighting(void);

#endif
