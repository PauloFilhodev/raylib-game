#include <raylib.h>
#include <raymath.h>

#include <math.h>
#include <stddef.h>

#include "player.h"
#include "collision.h"
#include "levels.h"
#include "assets.h"

// Duração dos efeitos (segundos)
#define STUN_TIME 1.5f
#define STUN_IMMUNITY 2.5f // tempo sem sofrer stun/reverse de novo após ser atordoado
#define REVERSE_TIME 4.0f
#define REVERSE_IMMUNITY 2.0f
#define ENEMY_PENALTY_MIN 5
#define ENEMY_PENALTY_MAX 10
#define SHOCK_SLOW_TIME 1.5f
#define SHOCK_SLOW_MULT 0.5f
#define SHOCK_TIME_PENALTY 3.0f
#define SHOCK_IMMUNITY 1.5f

// Tamanho do sprite em pixels (a imagem original tem 40x40)
#define PLAYER_SPRITE_SIZE 56.0f

void InitPlayer(Player *p, Vector2 position)
{
    p->playerPosition = position;
    p->radius = 15.0f;
    p->speed = 200.0f;
    p->isHoldingBlock = false;
    p->carryingBlock = NULL;
    p->stunTimer = 0.0f;
    p->reverseTimer = 0.0f;
    p->immuneTimer = 0.0f;
    p->slowTimer = 0.0f;
    p->speedMultiplier = 1.0f;
    p->shockImmune = 0.0f;
}

void UpdatePlayer(Player *p, Level *lvl, float dt)
{
    if (p->stunTimer > 0.0f)
        p->stunTimer = fmaxf(0.0f, p->stunTimer - dt);
    if (p->reverseTimer > 0.0f)
        p->reverseTimer = fmaxf(0.0f, p->reverseTimer - dt);
    if (p->immuneTimer > 0.0f)
        p->immuneTimer = fmaxf(0.0f, p->immuneTimer - dt);
    if (p->slowTimer > 0.0f)
        p->slowTimer = fmaxf(0.0f, p->slowTimer - dt);
    if (p->shockImmune > 0.0f)
        p->shockImmune = fmaxf(0.0f, p->shockImmune - dt);

    p->speedMultiplier = (p->slowTimer > 0.0f) ? SHOCK_SLOW_MULT : 1.0f;

    // Atordoado: não se move
    if (p->stunTimer <= 0.0f)
    {
        Vector2 direction = {0.0f, 0.0f};

        if (IsKeyDown(KEY_W))
            direction.y -= 1.0f;
        if (IsKeyDown(KEY_S))
            direction.y += 1.0f;
        if (IsKeyDown(KEY_D))
            direction.x += 1.0f;
        if (IsKeyDown(KEY_A))
            direction.x -= 1.0f;

        // Controles invertidos
        if (p->reverseTimer > 0.0f)
        {
            direction.x = -direction.x;
            direction.y = -direction.y;
        }

        if (Vector2Length(direction) > 0.0f)
        {
            direction = Vector2Normalize(direction);
            float moveSpeed = p->speed * p->speedMultiplier;

            p->playerPosition.x += direction.x * moveSpeed * dt;
            p->playerPosition.y += direction.y * moveSpeed * dt;
        }
    }

    // Sempre resolve, mesmo parado (ex.: spawn encostado em parede)
    ResolveWallCollisions(p, lvl);
}

bool CheckEnemyCollisions(Player *p, const Level *lvl, float *timePenalty)
{
    if (timePenalty != NULL)
        *timePenalty = 0.0f;

    for (int i = 0; i < lvl->enemyCount; i++)
    {
        const Enemy *e = &lvl->enemy[i];

        Rectangle box = {e->pos.x - e->half, e->pos.y - e->half, e->half * 2.0f, e->half * 2.0f};

        if (!CheckCollisionCircleRec(p->playerPosition, p->radius, box))
            continue;

        switch (e->type)
        {
        case ENEMY_KILL:
            return true; // mata mesmo durante a imunidade

        case ENEMY_STUN:
            if (p->immuneTimer <= 0.0f)
            {
                p->stunTimer = STUN_TIME;
                p->immuneTimer = STUN_IMMUNITY;
                if (timePenalty != NULL)
                    *timePenalty += (float)GetRandomValue(ENEMY_PENALTY_MIN, ENEMY_PENALTY_MAX);
            }
            break;

        case ENEMY_REVERSE:
            if (p->immuneTimer <= 0.0f)
            {
                p->reverseTimer = REVERSE_TIME;
                p->immuneTimer = REVERSE_IMMUNITY;
                if (timePenalty != NULL)
                    *timePenalty += (float)GetRandomValue(ENEMY_PENALTY_MIN, ENEMY_PENALTY_MAX);
            }
            break;
        }
    }

    return false;
}

float CheckBusShock(Player *p, const Level *lvl)
{
    if (GetBusPhase(lvl) != BUS_ACTIVE || p->shockImmune > 0.0f)
        return 0.0f;

    Vector2 pos = p->playerPosition;
    int colStart = (int)floorf((pos.x - p->radius) / TILE_SIZE);
    int colEnd = (int)floorf((pos.x + p->radius) / TILE_SIZE);
    int rowStart = (int)floorf((pos.y - p->radius) / TILE_SIZE);
    int rowEnd = (int)floorf((pos.y + p->radius) / TILE_SIZE);

    for (int row = rowStart; row <= rowEnd; row++)
    {
        for (int col = colStart; col <= colEnd; col++)
        {
            if (row < 0 || row >= MAP_ROWS || col < 0 || col >= MAP_COLS)
                continue;
            if (lvl->tileMap[row][col] != TILE_BUS)
                continue;

            Rectangle tile = {(float)(col * TILE_SIZE), (float)(row * TILE_SIZE), TILE_SIZE, TILE_SIZE};
            if (CheckCollisionCircleRec(pos, p->radius, tile))
            {
                p->slowTimer = SHOCK_SLOW_TIME;
                p->shockImmune = SHOCK_IMMUNITY;
                return SHOCK_TIME_PENALTY;
            }
        }
    }

    return 0.0f;
}

void DrawPlayer(const Player *p)
{
    Color color = WHITE;

    if (p->stunTimer > 0.0f)
        color = YELLOW;
    else if (p->reverseTimer > 0.0f)
        color = MAGENTA;
    else if (p->slowTimer > 0.0f)
        color = SKYBLUE;

    // Pisca (fica mais transparente) enquanto esta imune
    if (p->immuneTimer > 0.0f && ((int)(p->immuneTimer * 10.0f) % 2 == 0))
        color = Fade(color, 0.35f);

    Texture2D t = gAssets.player;

    if (t.id == 0)
    {
        // Sem textura: circulo como antes
        DrawCircle((int)p->playerPosition.x, (int)p->playerPosition.y, p->radius, color);
        DrawCircleLines((int)p->playerPosition.x, (int)p->playerPosition.y, p->radius, BLACK);
        return;
    }

    float size = PLAYER_SPRITE_SIZE; // so o desenho; a hitbox continua com p->radius
    Rectangle src = {0, 0, (float)t.width, (float)t.height};
    Rectangle dst = {p->playerPosition.x, p->playerPosition.y, size, size};
    Vector2 origin = {size / 2.0f, size / 2.0f};

    DrawTexturePro(t, src, dst, origin, 0.0f, color);
}
