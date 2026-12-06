#ifndef PLAYER_H
#define PLAYER_H
#include <raylib.h>

#include "game_types.h"

void InitPlayer(Player *p, Vector2 position);
void UpdatePlayer(Player *p, Level *lvl, float dt);

// Aplica o efeito dos inimigos que estão encostando no jogador.
// Retorna true se o jogador encostou em um inimigo que mata (perdeu a fase).
// Em timePenalty, devolve os segundos perdidos ao tocar em inimigos S ou R.
bool CheckEnemyCollisions(Player *p, const Level *lvl, float *timePenalty);

// Verifica se o jogador encostou em um barramento ativo.
// Aplica lentidao e retorna os segundos a descontar do tempo (0.0f se nao houve choque).
float CheckBusShock(Player *p, const Level *lvl);

void DrawPlayer(const Player *p);
#endif // PLAYER_H