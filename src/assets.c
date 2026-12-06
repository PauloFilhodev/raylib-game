#include "assets.h"

#define TILEMAP_TILE_SIZE 40.0f

Assets gAssets = {0};

static Texture2D LoadSprite(const char *path)
{
    Texture2D t = LoadTexture(path);

    if (t.id == 0)
    {
        TraceLog(LOG_WARNING, "Textura nao carregou: %s (usando formas no lugar)", path);
        return t;
    }

    // POINT = pixel art nítida. Se sua arte for HD/suave, troque por TEXTURE_FILTER_BILINEAR.
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

void LoadAssets(void)
{
    gAssets.player = LoadSprite("assets/enemies/player.png");
    gAssets.memBlock = LoadSprite("assets/enemies/mem_block.png");
    gAssets.tilemap = LoadSprite("assets/tilemap.png");

    gAssets.enemy[0] = LoadSprite("assets/enemies/virus_kill.png");
    gAssets.enemy[1] = LoadSprite("assets/enemies/virus_stun.png");
    gAssets.enemy[2] = LoadSprite("assets/enemies/virus_reverse.png");
}

void UnloadAssets(void)
{
    // UnloadTexture ignora texturas com id 0? Não confie: confira antes.
    if (gAssets.player.id != 0)
        UnloadTexture(gAssets.player);
    if (gAssets.memBlock.id != 0)
        UnloadTexture(gAssets.memBlock);
    if (gAssets.tilemap.id != 0)
        UnloadTexture(gAssets.tilemap);

    for (int i = 0; i < 3; i++)
        if (gAssets.enemy[i].id != 0)
            UnloadTexture(gAssets.enemy[i]);

    gAssets = (Assets){0};
}

void DrawTileFromSheet(int tileCol, int tileRow, int x, int y, Color tint)
{
    Rectangle src = {
        tileCol * TILEMAP_TILE_SIZE,
        tileRow * TILEMAP_TILE_SIZE,
        TILEMAP_TILE_SIZE,
        TILEMAP_TILE_SIZE};

    DrawTextureRec(gAssets.tilemap, src, (Vector2){(float)x, (float)y}, tint);
}
