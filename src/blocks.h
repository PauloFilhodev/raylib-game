#ifndef BLOCKS_H
#define BLOCKS_H

#include "game_types.h"

// Tenta encaixar o bloco num slot livre próximo e de mesmo valor.
// Retorna true se encaixou. Se soltou perto de um slot de valor errado, esse slot pisca em vermelho.
bool FitMemoryBlock(MemoryBlock *block, Level *lvl);
// Pega ou solta um bloco; retorna os segundos de bonus ganhos ao encaixar em um slot pela 1a vez.
float PickUpOrReleaseBlock(Player *p, Level *lvl);

void UpdateSlots(Level *lvl, float dt); // timers visuais dos slots

void DrawMemBlocks(const Level *lvl);
void DrawMemSlots(const Level *lvl);

#endif
