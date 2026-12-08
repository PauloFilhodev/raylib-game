#ifndef ASSETS_H
#define ASSETS_H

#include "raylib.h"

// Todas as texturas e sons do jogo ficam aqui. Carrega uma vez, descarrega uma vez.
typedef struct Assets
{
    Texture2D player;
    Texture2D memBlock;
    Texture2D tilemap;
    Texture2D enemy[3]; // indexado por EnemyType

    Music ambientMusic;
    Sound sndDamage;
    Sound sndGameOver;
    Sound sndLast10;
    Sound sndMenuSelect;
    Sound sndPhaseStart;
} Assets;

extern Assets gAssets;

void LoadAssets(void);   // chamar DEPOIS do InitWindow e InitAudioDevice
void UnloadAssets(void); // chamar ANTES do CloseAudioDevice e CloseWindow
void DrawTileFromSheet(int tileCol, int tileRow, int x, int y, Color tint);

void PlaySfx(Sound s);
void StopSfx(Sound s);
void PauseSfx(Sound s);
void ResumeSfx(Sound s);

#endif
