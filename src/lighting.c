#include "raylib.h"
#include "rlgl.h"

#include <math.h>

#include "lighting.h"

#define VISION_START_RATIO 0.9f
#define VISION_MIN_RADIUS (3.0f * TILE_SIZE)
#define DARKNESS_ALPHA 230 // ~0.90 de opacidade no preto

static RenderTexture2D gLightMask = {0};

void InitLighting(int width, int height)
{
    gLightMask = LoadRenderTexture(width, height);
}

void DrawLighting(const Level *lvl, const Player *p, float timeLeft)
{
    if (!lvl->darkEnabled || gLightMask.id == 0 || lvl->timeLimit <= 0.0f)
        return;

    float ratio = timeLeft / lvl->timeLimit;
    if (ratio >= VISION_START_RATIO)
        return;

    if (ratio < 0.0f)
        ratio = 0.0f;

    float t = ratio / VISION_START_RATIO;
    float w = (float)gLightMask.texture.width;
    float h = (float)gLightMask.texture.height;
    float maxRadius = sqrtf(w * w + h * h);
    float radius = VISION_MIN_RADIUS + (maxRadius - VISION_MIN_RADIUS) * t;

    BeginTextureMode(gLightMask);
    ClearBackground((Color){0, 0, 0, DARKNESS_ALPHA});

    // Recorta o canal alpha da mascara mantendo o RGB preto para criar um furo suave
    rlSetBlendFactorsSeparate(RL_ZERO, RL_ONE, RL_ZERO, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    DrawCircleGradient(p->playerPosition, radius,
                       (Color){0, 0, 0, 255}, (Color){0, 0, 0, 0});
    EndBlendMode();
    EndTextureMode();

    // RenderTexture na raylib precisa de altura negativa na origem
    Rectangle src = {0.0f, 0.0f, w, -h};
    DrawTextureRec(gLightMask.texture, src, (Vector2){0.0f, 0.0f}, WHITE);
}

void UnloadLighting(void)
{
    if (gLightMask.id != 0)
        UnloadRenderTexture(gLightMask);

    gLightMask = (RenderTexture2D){0};
}
