#include "raylib.h"
#include "raymath.h"
#include <stddef.h>

#include "blocks.h"
#include "assets.h"

// Tamanho do sprite em pixels (a imagem original tem 40x40)
#define BLOCK_SPRITE_SIZE 44.0f

static Vector2 SlotCenter(const MemorySlot *slot)
{
    return (Vector2){
        slot->pixelPosition.x + TILE_SIZE / 2.0f,
        slot->pixelPosition.y + TILE_SIZE / 2.0f};
}

// Libera o slot ocupado por um bloco (se ele estiver encaixado em algum)
static void ReleaseSlotOfBlock(MemoryBlock *block, Level *lvl)
{
    if (!block->isPlaced)
        return;

    if (block->slotIndex >= 0 && block->slotIndex < lvl->blockSlots)
        lvl->memorySlot[block->slotIndex].isFilled = false;

    block->slotIndex = -1;
    block->isPlaced = false;
}

// Tempo que o slot pisca em vermelho ao receber um bloco errado
#define SLOT_ERROR_TIME 0.6f

bool FitMemoryBlock(MemoryBlock *block, Level *lvl)
{
    MemorySlot *wrongSlot = NULL;

    for (int i = 0; i < lvl->blockSlots; i++)
    {
        MemorySlot *slot = &lvl->memorySlot[i];

        if (Vector2Distance(block->pixelPosition, SlotCenter(slot)) > TILE_SIZE)
            continue;

        if (slot->slotValue != block->blockValue)
        {
            wrongSlot = slot; // perto de um slot que não é o dele
            continue;
        }

        if (slot->isFilled)
            continue;

        block->pixelPosition = SlotCenter(slot);
        block->isPlaced = true;
        block->slotIndex = i;
        slot->isFilled = true;
        return true;
    }

    if (wrongSlot != NULL)
        wrongSlot->errorTimer = SLOT_ERROR_TIME;

    return false;
}

void UpdateSlots(Level *lvl, float dt)
{
    for (int i = 0; i < lvl->blockSlots; i++)
    {
        if (lvl->memorySlot[i].errorTimer > 0.0f)
            lvl->memorySlot[i].errorTimer -= dt;
    }
}

float PickUpOrReleaseBlock(Player *p, Level *lvl)
{
    float bonusTime = 0.0f;

    // Atordoado: nao consegue pegar nem soltar
    if (p->stunTimer <= 0.0f && IsKeyPressed(KEY_SPACE))
    {
        if (p->isHoldingBlock)
        {
            // SOLTAR
            MemoryBlock *block = p->carryingBlock;

            block->pixelPosition = p->playerPosition;
            block->isCarried = false;

            if (FitMemoryBlock(block, lvl) && block->slotIndex >= 0)
            {
                MemorySlot *slot = &lvl->memorySlot[block->slotIndex];
                if (!slot->bonusGiven)
                {
                    slot->bonusGiven = true;
                    bonusTime = lvl->slotBonusTime;
                }
            }

            p->carryingBlock = NULL;
            p->isHoldingBlock = false;
        }
        else
        {
            // PEGAR: escolhe o bloco mais próximo ao alcance
            MemoryBlock *nearest = NULL;
            float nearestDist = 0.0f;

            for (int i = 0; i < lvl->blockCount; i++)
            {
                MemoryBlock *b = &lvl->memoryBlock[i];

                if (b->isCarried)
                    continue;

                float distance = Vector2Distance(p->playerPosition, b->pixelPosition);

                if (distance <= p->radius + b->radius &&
                    (nearest == NULL || distance < nearestDist))
                {
                    nearest = b;
                    nearestDist = distance;
                }
            }

            if (nearest != NULL)
            {
                ReleaseSlotOfBlock(nearest, lvl);

                nearest->isCarried = true;
                p->carryingBlock = nearest;
                p->isHoldingBlock = true;
            }
        }
    }

    if (p->isHoldingBlock)
    {
        p->carryingBlock->pixelPosition.x = p->playerPosition.x;
        p->carryingBlock->pixelPosition.y = p->playerPosition.y - 15.0f;
    }

    return bonusTime;
}

void DrawMemBlocks(const Level *lvl)
{
    Texture2D t = gAssets.memBlock;

    for (int i = 0; i < lvl->blockCount; i++)
    {
        const MemoryBlock *m = &lvl->memoryBlock[i];
        int x = (int)m->pixelPosition.x;
        int y = (int)m->pixelPosition.y;

        if (t.id == 0)
        {
            // Sem textura: círculo colorido como antes
            DrawCircle(x, y, m->radius, m->blockColor);
            DrawCircleLines(x, y, m->radius, BLACK);
        }
        else
        {
            // Mesmo sprite para todos os blocos; o tamanho vem do raio.
            // Quer tingir pela cor do valor? Troque WHITE por m->blockColor.
            float size = BLOCK_SPRITE_SIZE;

            Rectangle src = {0, 0, (float)t.width, (float)t.height};
            Rectangle dst = {m->pixelPosition.x, m->pixelPosition.y, size, size};
            Vector2 origin = {size / 2.0f, size / 2.0f};

            DrawTexturePro(t, src, dst, origin, 0.0f, WHITE);
        }

        // Texto acima do bloco: indica a qual slot ele pertence (mesmo numero do slot)
        const char *txt = TextFormat("%d", m->blockValue);
        int w = MeasureText(txt, 18);
        int tx = x - w / 2;
        int ty = y - (int)(BLOCK_SPRITE_SIZE / 2.0f) - 20;
        DrawText(txt, tx + 1, ty + 1, 18, BLACK); // sombra
        DrawText(txt, tx, ty, 18, WHITE);
    }
}

void DrawMemSlots(const Level *lvl)
{
    for (int i = 0; i < lvl->blockSlots; i++)
    {
        const MemorySlot *s = &lvl->memorySlot[i];
        int x = (int)s->pixelPosition.x;
        int y = (int)s->pixelPosition.y;

        // Tile do conector primeiro, texto depois
        if (gAssets.tilemap.id != 0)
            DrawTileFromSheet(3, 0, x, y, Fade(s->slotColor, s->isFilled ? 0.95f : 0.75f));
        else
            DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, Fade(s->slotColor, s->isFilled ? 0.9f : 0.6f));

        // Feedback de bloco errado: pisca em vermelho
        if (s->errorTimer > 0.0f && ((int)(s->errorTimer * 12.0f) % 2 == 0))
            DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, Fade(RED, 0.8f));

        DrawRectangleLines(x, y, TILE_SIZE, TILE_SIZE, WHITE);
        DrawText(TextFormat("%d", s->slotValue), x + 4, y + 2, 16, WHITE);
    }
}
