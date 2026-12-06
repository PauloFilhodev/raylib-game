#include "raylib.h"
#include "raymath.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "levels.h"
#include "assets.h"

// Tamanho do sprite em pixels (a imagem original tem 40x40)
#define ENEMY_SPRITE_SIZE 56.0f

static Vector2 TileToPixel(int col, int row)
{
    return (Vector2){col * TILE_SIZE + TILE_SIZE / 2.0f,
                     row * TILE_SIZE + TILE_SIZE / 2.0f}; // centro do tile
}

// Bloco e slot com o mesmo valor têm a mesma cor (valor 1 a 10)
static Color ValueColor(int value)
{
    const Color palette[10] = {PURPLE, ORANGE, BLUE, DARKGREEN, BROWN,
                               SKYBLUE, VIOLET, DARKPURPLE, DARKBROWN, GRAY};
    return palette[(value - 1) % 10];
}

// A patrulha é reta (mesma linha ou mesma coluna). Confere se não atravessa parede ou porta.
static bool PatrolIsClear(const Level *lvl, int ac, int ar, int bc, int br)
{
    int dc = (bc > ac) - (bc < ac);
    int dr = (br > ar) - (br < ar);
    int c = ac, r = ar;

    while (true)
    {
        if (lvl->tileMap[r][c] == TILE_WALL || lvl->tileMap[r][c] == TILE_DOOR)
            return false;
        if (c == bc && r == br)
            return true;
        c += dc;
        r += dr;
    }
}

// Flood fill a partir do spawn do jogador (considerando todas as portas abertas).
// Emite TraceLog(LOG_WARNING) se algum bloco ou slot continuar inacessivel.
static void WarnUnreachable(const Level *lvl, const char *path)
{
    bool visited[MAP_ROWS][MAP_COLS] = {{false}};
    int qRow[MAP_ROWS * MAP_COLS];
    int qCol[MAP_ROWS * MAP_COLS];
    int head = 0, tail = 0;

    int startRow = (int)(lvl->spawnPlayer.y / TILE_SIZE);
    int startCol = (int)(lvl->spawnPlayer.x / TILE_SIZE);

    if (startRow < 0 || startRow >= MAP_ROWS || startCol < 0 || startCol >= MAP_COLS)
        return;

    visited[startRow][startCol] = true;
    qRow[tail] = startRow;
    qCol[tail] = startCol;
    tail++;

    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};

    while (head < tail)
    {
        int r = qRow[head];
        int c = qCol[head];
        head++;

        for (int k = 0; k < 4; k++)
        {
            int nr = r + dr[k];
            int nc = c + dc[k];

            if (nr < 0 || nr >= MAP_ROWS || nc < 0 || nc >= MAP_COLS)
                continue;
            if (visited[nr][nc] || lvl->tileMap[nr][nc] == TILE_WALL)
                continue;

            visited[nr][nc] = true;
            qRow[tail] = nr;
            qCol[tail] = nc;
            tail++;
        }
    }

    for (int i = 0; i < lvl->blockCount; i++)
    {
        int r = (int)(lvl->memoryBlock[i].pixelPosition.y / TILE_SIZE);
        int c = (int)(lvl->memoryBlock[i].pixelPosition.x / TILE_SIZE);
        if (r >= 0 && r < MAP_ROWS && c >= 0 && c < MAP_COLS && !visited[r][c])
        {
            TraceLog(LOG_WARNING, "%s: bloco '%c' inacessivel mesmo com todas as portas abertas",
                     path, 'a' + lvl->memoryBlock[i].blockValue - 1);
        }
    }

    for (int i = 0; i < lvl->blockSlots; i++)
    {
        int r = (int)(lvl->memorySlot[i].pixelPosition.y / TILE_SIZE);
        int c = (int)(lvl->memorySlot[i].pixelPosition.x / TILE_SIZE);
        if (r >= 0 && r < MAP_ROWS && c >= 0 && c < MAP_COLS && !visited[r][c])
        {
            TraceLog(LOG_WARNING, "%s: slot '%c' inacessivel mesmo com todas as portas abertas",
                     path, 'A' + lvl->memorySlot[i].slotValue - 1);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// FORMATO DO ARQUIVO DE FASE
//
//   @name Nome da fase          (opcional)
//   @time 90                    (opcional, segundos; padrão 60)
//   @slotbonus 5                (opcional, segundos extras por slot preenchido; padrao 0)
//   @dark <0|1>                 (opcional, visao limitada; padrao 1)
//   @bus <per> <ativo> <aviso>  (opcional, segundos; padrao 4 1.2 0.8)
//   @door <K-Z> <A-J>           (opcional; porta K..Z abre ao preencher slot A..J)
//   @enemy <id> <K|S|R> <vel>   (opcional; id de 0 a 9; vel em pixels/s)
//   ...18 linhas com 32 caracteres cada:
//
//   #  parede            .  chão             =  trilha de barramento
//   P  início do player
//   0-9  pontos A e B da patrulha do inimigo com esse id (cada dígito aparece 2 vezes)
//   a-j  bloco de memória (a = valor 1, b = valor 2, ...)
//   A-J  slot de memória  (A = valor 1, B = valor 2, ...)  -> aceita o bloco de mesma letra
//   K-Z  porta ligada a um slot via @door
// ---------------------------------------------------------------------------------------------
static bool ParseLevel(FILE *f, const char *path, Level *lvl)
{
    EnemyType eType[MAX_ENEMIES];
    float eSpeed[MAX_ENEMIES];
    int pCount[MAX_ENEMIES] = {0};
    int pCol[MAX_ENEMIES][2] = {{0}};
    int pRow[MAX_ENEMIES][2] = {{0}};

    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        eType[i] = ENEMY_KILL;
        eSpeed[i] = 80.0f;
    }

    bool hasPlayer = false;
    char line[256];
    int row = 0;
    int lineNo = 0;

    while (fgets(line, sizeof line, f))
    {
        lineNo++;
        line[strcspn(line, "\r\n")] = '\0'; // tira \n e \r (Windows)

        // Alguns editores do Windows gravam um BOM no começo do arquivo
        if (lineNo == 1 && (unsigned char)line[0] == 0xEF &&
            (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
            memmove(line, line + 3, strlen(line + 3) + 1);

        // ---- METADADOS ----
        if (line[0] == '@')
        {
            if (strncmp(line, "@name ", 6) == 0)
            {
                snprintf(lvl->levelName, sizeof lvl->levelName, "%s", line + 6);
            }
            else if (strncmp(line, "@time ", 6) == 0)
            {
                if (sscanf(line + 6, "%f", &lvl->timeLimit) != 1 || lvl->timeLimit <= 0.0f)
                {
                    TraceLog(LOG_ERROR, "%s:%d: @time invalido (use: @time 90)", path, lineNo);
                    return false;
                }
            }
            else if (strncmp(line, "@slotbonus", 10) == 0 && (line[10] == '\0' || line[10] == ' '))
            {
                float bonus = -1.0f;
                if (line[10] == '\0' || sscanf(line + 11, "%f", &bonus) != 1 || bonus < 0.0f)
                {
                    TraceLog(LOG_ERROR, "%s:%d: @slotbonus invalido (use: @slotbonus <segundos>)", path, lineNo);
                    return false;
                }
                lvl->slotBonusTime = bonus;
            }
            else if (strncmp(line, "@dark", 5) == 0 && (line[5] == '\0' || line[5] == ' '))
            {
                int val = -1;
                if (line[5] == '\0' || sscanf(line + 6, "%d", &val) != 1 || (val != 0 && val != 1))
                {
                    TraceLog(LOG_ERROR, "%s:%d: @dark invalido (use: @dark 0 ou @dark 1)", path, lineNo);
                    return false;
                }
                lvl->darkEnabled = (val == 1);
            }
            else if (strncmp(line, "@bus ", 5) == 0)
            {
                float period, active, warning;

                if (sscanf(line + 5, "%f %f %f", &period, &active, &warning) != 3 ||
                    period <= 0.0f || active <= 0.0f || warning <= 0.0f ||
                    active + warning >= period)
                {
                    TraceLog(LOG_ERROR,
                             "%s:%d: @bus invalido (use: @bus <periodo> <ativo> <aviso>, com ativo + aviso < periodo)",
                             path, lineNo);
                    return false;
                }

                lvl->bus.period = period;
                lvl->bus.active = active;
                lvl->bus.warning = warning;
            }
            else if (strncmp(line, "@door", 5) == 0 && (line[5] == '\0' || line[5] == ' '))
            {
                char doorCh = '\0', slotCh = '\0';

                if (line[5] == '\0' || sscanf(line + 6, " %c %c", &doorCh, &slotCh) != 2 ||
                    doorCh < 'K' || doorCh > 'Z' || slotCh < 'A' || slotCh > 'J')
                {
                    TraceLog(LOG_ERROR, "%s:%d: @door invalido (use: @door <K-Z> <A-J>)", path, lineNo);
                    return false;
                }

                int id = doorCh - 'K';
                if (lvl->doors[id].defined)
                {
                    TraceLog(LOG_ERROR, "%s:%d: a porta '%c' ja foi definida antes", path, lineNo, doorCh);
                    return false;
                }

                lvl->doors[id].defined = true;
                lvl->doors[id].slotValue = slotCh - 'A' + 1;
                lvl->doors[id].color = ValueColor(lvl->doors[id].slotValue);
            }
            else if (strncmp(line, "@enemy ", 7) == 0)
            {
                int id;
                char t;
                float spd;

                if (sscanf(line + 7, "%d %c %f", &id, &t, &spd) != 3 ||
                    id < 0 || id >= MAX_ENEMIES || spd <= 0.0f)
                {
                    TraceLog(LOG_ERROR, "%s:%d: @enemy invalido (use: @enemy <0-9> <K|S|R> <velocidade>)",
                             path, lineNo);
                    return false;
                }

                t = (char)toupper((unsigned char)t);

                if (t == 'K')
                    eType[id] = ENEMY_KILL;
                else if (t == 'S')
                    eType[id] = ENEMY_STUN;
                else if (t == 'R')
                    eType[id] = ENEMY_REVERSE;
                else
                {
                    TraceLog(LOG_ERROR, "%s:%d: tipo de inimigo '%c' invalido (use K, S ou R)",
                             path, lineNo, t);
                    return false;
                }

                eSpeed[id] = spd;
            }
            else
            {
                TraceLog(LOG_WARNING, "%s:%d: metadado desconhecido ignorado: %s", path, lineNo, line);
            }
            continue;
        }

        if (line[0] == '\0')
            continue; // ignora linhas vazias

        // ---- LINHAS DO MAPA ----
        if (row >= MAP_ROWS)
        {
            TraceLog(LOG_ERROR, "%s:%d: o mapa tem linhas demais (maximo %d)", path, lineNo, MAP_ROWS);
            return false;
        }

        if ((int)strlen(line) != MAP_COLS)
        {
            TraceLog(LOG_ERROR, "%s:%d: a linha do mapa tem %d colunas (esperado %d)",
                     path, lineNo, (int)strlen(line), MAP_COLS);
            return false;
        }

        for (int c = 0; c < MAP_COLS; c++)
        {
            char ch = line[c];
            lvl->tileMap[row][c] = TILE_FLOOR; // terreno por padrão

            if (ch == '#')
            {
                lvl->tileMap[row][c] = TILE_WALL;
            }
            else if (ch == '.')
            {
                // chão
            }
            else if (ch == '=')
            {
                lvl->tileMap[row][c] = TILE_BUS;
            }
            else if (ch == 'P')
            {
                if (hasPlayer)
                {
                    TraceLog(LOG_ERROR, "%s:%d: mais de um 'P' no mapa", path, lineNo);
                    return false;
                }
                hasPlayer = true;
                lvl->spawnPlayer = TileToPixel(c, row);
            }
            else if (ch >= '0' && ch <= '9')
            {
                int id = ch - '0';

                if (pCount[id] >= 2)
                {
                    TraceLog(LOG_ERROR, "%s:%d: o digito '%c' aparece mais de 2 vezes", path, lineNo, ch);
                    return false;
                }
                pCol[id][pCount[id]] = c;
                pRow[id][pCount[id]] = row;
                pCount[id]++;
            }
            else if (ch >= 'a' && ch <= 'j')
            {
                if (lvl->blockCount >= MAX_MEM_BLOCKS)
                {
                    TraceLog(LOG_ERROR, "%s:%d: blocos demais (maximo %d)", path, lineNo, MAX_MEM_BLOCKS);
                    return false;
                }

                MemoryBlock *b = &lvl->memoryBlock[lvl->blockCount++];
                b->pixelPosition = TileToPixel(c, row);
                b->slotIndex = -1;
                b->radius = 14.0f;
                b->blockValue = ch - 'a' + 1;
                b->blockColor = ValueColor(b->blockValue);
            }
            else if (ch >= 'A' && ch <= 'J')
            {
                if (lvl->blockSlots >= MAX_SLOT_BLOCKS)
                {
                    TraceLog(LOG_ERROR, "%s:%d: slots demais (maximo %d)", path, lineNo, MAX_SLOT_BLOCKS);
                    return false;
                }

                MemorySlot *s = &lvl->memorySlot[lvl->blockSlots++];
                s->pixelPosition = (Vector2){c * TILE_SIZE, row * TILE_SIZE};
                s->slotValue = ch - 'A' + 1;
                s->slotColor = ValueColor(s->slotValue);
            }
            else if (ch >= 'K' && ch <= 'Z')
            {
                int id = ch - 'K';
                lvl->tileMap[row][c] = TILE_DOOR;
                lvl->doorId[row][c] = id;
                lvl->doors[id].usedInMap = true;
            }
            else
            {
                TraceLog(LOG_ERROR, "%s:%d: coluna %d: caractere invalido '%c'", path, lineNo, c + 1, ch);
                return false;
            }
        }
        row++;
    }

    // ---- VALIDAÇÕES FINAIS ----
    if (row != MAP_ROWS)
    {
        TraceLog(LOG_ERROR, "%s: %d linhas de mapa (esperado %d)", path, row, MAP_ROWS);
        return false;
    }

    if (!hasPlayer)
    {
        TraceLog(LOG_ERROR, "%s: faltou o 'P' (inicio do jogador)", path);
        return false;
    }

    if (lvl->blockSlots == 0)
    {
        TraceLog(LOG_ERROR, "%s: a fase precisa de pelo menos 1 slot (A-J)", path);
        return false;
    }

    // Todo slot precisa ter ao menos um bloco do mesmo valor, senão a fase é impossível
    for (int i = 0; i < lvl->blockSlots; i++)
    {
        bool found = false;

        for (int j = 0; j < lvl->blockCount; j++)
        {
            if (lvl->memoryBlock[j].blockValue == lvl->memorySlot[i].slotValue)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            TraceLog(LOG_ERROR, "%s: o slot '%c' nao tem o bloco '%c' correspondente", path,
                     'A' + lvl->memorySlot[i].slotValue - 1, 'a' + lvl->memorySlot[i].slotValue - 1);
            return false;
        }
    }

    // Toda porta usada no mapa precisa de @door e de um slot valido no mapa
    for (int id = 0; id < MAX_DOORS; id++)
    {
        if (lvl->doors[id].usedInMap && !lvl->doors[id].defined)
        {
            TraceLog(LOG_ERROR, "%s: a porta '%c' no mapa nao tem linha @door correspondente",
                     path, 'K' + id);
            return false;
        }

        if (lvl->doors[id].defined)
        {
            bool slotExists = false;
            for (int i = 0; i < lvl->blockSlots; i++)
            {
                if (lvl->memorySlot[i].slotValue == lvl->doors[id].slotValue)
                {
                    slotExists = true;
                    break;
                }
            }

            if (!slotExists)
            {
                TraceLog(LOG_ERROR, "%s: a porta '%c' referencia o slot '%c', que nao existe no mapa",
                         path, 'K' + id, 'A' + lvl->doors[id].slotValue - 1);
                return false;
            }
        }
    }

    // Monta os inimigos (as linhas @enemy podem vir antes ou depois do mapa)
    for (int id = 0; id < MAX_ENEMIES; id++)
    {
        if (pCount[id] == 0)
            continue;

        if (pCount[id] != 2)
        {
            TraceLog(LOG_ERROR, "%s: o inimigo %d precisa de exatamente 2 pontos no mapa (achei %d)",
                     path, id, pCount[id]);
            return false;
        }

        int ac = pCol[id][0], ar = pRow[id][0];
        int bc = pCol[id][1], br = pRow[id][1];

        if (ac != bc && ar != br)
        {
            TraceLog(LOG_ERROR, "%s: a patrulha do inimigo %d precisa ser reta (mesma linha ou coluna)",
                     path, id);
            return false;
        }

        if (!PatrolIsClear(lvl, ac, ar, bc, br))
        {
            TraceLog(LOG_ERROR, "%s: a patrulha do inimigo %d atravessa uma parede ou porta", path, id);
            return false;
        }

        Enemy *e = &lvl->enemy[lvl->enemyCount++];
        e->type = eType[id];
        e->a = TileToPixel(ac, ar);
        e->b = TileToPixel(bc, br);
        e->pos = e->a;
        e->speed = eSpeed[id];
        e->half = 14.0f;
        e->toB = true;
    }

    WarnUnreachable(lvl, path);

    return true;
}

bool LoadLevel(const char *path, Level *lvl)
{
    FILE *f = fopen(path, "r");
    if (!f)
    {
        TraceLog(LOG_ERROR, "LEVEL: nao foi possivel abrir %s", path);
        return false;
    }

    memset(lvl, 0, sizeof *lvl);
    lvl->timeLimit = 60.0f; // valor padrão
    lvl->darkEnabled = true;
    lvl->bus.period = 4.0f;
    lvl->bus.active = 1.2f;
    lvl->bus.warning = 0.8f;
    lvl->bus.timer = 0.0f;
    snprintf(lvl->levelName, sizeof lvl->levelName, "Fase sem nome");

    bool ok = ParseLevel(f, path, lvl);
    fclose(f);
    return ok;
}

// ---------------------------------------------------------------------------------------------
// INIMIGOS

void UpdateEnemies(Level *lvl, float dt)
{
    for (int i = 0; i < lvl->enemyCount; i++)
    {
        Enemy *e = &lvl->enemy[i];

        Vector2 target = e->toB ? e->b : e->a;
        Vector2 d = Vector2Subtract(target, e->pos);
        float dist = Vector2Length(d);
        float step = e->speed * dt;

        if (dist <= step)
        {
            // Chegou no extremo: encaixa e volta
            e->pos = target;
            e->toB = !e->toB;
        }
        else
        {
            e->pos = Vector2Add(e->pos, Vector2Scale(d, step / dist));
        }
    }
}

void UpdateBusCycle(Level *lvl, float dt)
{
    if (lvl->bus.period <= 0.0f)
        return;

    lvl->bus.timer += dt;
    while (lvl->bus.timer >= lvl->bus.period)
        lvl->bus.timer -= lvl->bus.period;
}

void UpdateDoors(Level *lvl)
{
    for (int i = 0; i < lvl->blockSlots; i++)
    {
        if (!lvl->memorySlot[i].isFilled)
            continue;

        for (int d = 0; d < MAX_DOORS; d++)
        {
            if (lvl->doors[d].defined && lvl->doors[d].slotValue == lvl->memorySlot[i].slotValue)
                lvl->doors[d].isOpen = true;
        }
    }
}

BusPhase GetBusPhase(const Level *lvl)
{
    float warnStart = lvl->bus.period - lvl->bus.active - lvl->bus.warning;
    float activeStart = lvl->bus.period - lvl->bus.active;

    if (lvl->bus.timer >= activeStart)
        return BUS_ACTIVE;
    if (lvl->bus.timer >= warnStart)
        return BUS_WARNING;
    return BUS_IDLE;
}

int CountFilledSlots(const Level *lvl)
{
    int n = 0;

    for (int i = 0; i < lvl->blockSlots; i++)
    {
        if (lvl->memorySlot[i].isFilled)
            n++;
    }

    return n;
}

// ---------------------------------------------------------------------------------------------
// DESENHO

// Desenha um tile de barramento de acordo com a fase atual do pulso
static void DrawBusTile(const Level *lvl, int x, int y)
{
    BusPhase phase = GetBusPhase(lvl);

    if (phase == BUS_IDLE)
    {
        DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, (Color){200, 160, 0, 255});
        return;
    }

    if (phase == BUS_WARNING)
    {
        float warnStart = lvl->bus.period - lvl->bus.active - lvl->bus.warning;
        float elapsed = lvl->bus.timer - warnStart;
        float frac = (lvl->bus.warning > 0.0f) ? (elapsed / lvl->bus.warning) : 0.0f;
        int blink = (int)(elapsed * (8.0f + 8.0f * frac)) % 2;

        Color fill = blink ? (Color){255, 110, 0, 255} : (Color){255, 225, 80, 255};
        DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, fill);

        if (blink)
            DrawRectangleLinesEx((Rectangle){(float)x + 2, (float)y + 2, TILE_SIZE - 4, TILE_SIZE - 4}, 2.0f, WHITE);
        return;
    }

    // BUS_ACTIVE: cor viva com linhas eletricas alternadas
    DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, (Color){30, 190, 255, 255});

    int offset = ((int)(lvl->bus.timer * 20.0f) % 2) * 3;
    for (int i = 0; i < 3; i++)
    {
        int ly = y + 7 + i * 11 + offset;
        Color lineColor = (i % 2 == 0) ? WHITE : YELLOW;
        DrawLine(x + 3, ly, x + TILE_SIZE / 2, ly - 3, lineColor);
        DrawLine(x + TILE_SIZE / 2, ly - 3, x + TILE_SIZE - 3, ly + 2, lineColor);
    }

    DrawRectangleLinesEx((Rectangle){(float)x + 1, (float)y + 1, TILE_SIZE - 2, TILE_SIZE - 2}, 2.0f, WHITE);
}

// Desenha uma porta fechada (barreira com cor/letra do slot) ou aberta (contorno sutil)
static void DrawDoorTile(const Level *lvl, int row, int col, int x, int y)
{
    const Door *door = &lvl->doors[lvl->doorId[row][col]];
    const char *label = TextFormat("%c", 'A' + door->slotValue - 1);

    if (door->isOpen)
    {
        if (gAssets.tilemap.id != 0)
            DrawTileFromSheet(col % 3, row % 3, x, y, WHITE);
        else
            DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, (Color){46, 70, 89, 255});

        DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, Fade(door->color, 0.12f));
        DrawRectangleLinesEx((Rectangle){(float)x + 2, (float)y + 2, TILE_SIZE - 4, TILE_SIZE - 4},
                             1.0f, Fade(door->color, 0.65f));
        DrawText(label, x + 4, y + 2, 12, Fade(WHITE, 0.45f));
        return;
    }

    if (gAssets.tilemap.id != 0)
    {
        DrawTileFromSheet(3, 1, x, y, door->color);
    }
    else
    {
        DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, door->color);
        DrawRectangle(x, y, TILE_SIZE, 6, Fade(BLACK, 0.35f));
        DrawRectangle(x, y + TILE_SIZE - 6, TILE_SIZE, 6, Fade(BLACK, 0.35f));
    }
    DrawRectangleLinesEx((Rectangle){(float)x + 1, (float)y + 1, TILE_SIZE - 2, TILE_SIZE - 2}, 2.0f, WHITE);

    int w = MeasureText(label, 20);
    int tx = x + (TILE_SIZE - w) / 2;
    int ty = y + (TILE_SIZE - 20) / 2;
    DrawText(label, tx + 1, ty + 1, 20, BLACK);
    DrawText(label, tx, ty, 20, WHITE);
}

void DrawLevel(const Level *lvl)
{
    for (int r = 0; r < MAP_ROWS; r++)
    {
        for (int c = 0; c < MAP_COLS; c++)
        {
            int x = c * TILE_SIZE;
            int y = r * TILE_SIZE;

            switch (lvl->tileMap[r][c])
            {
            case TILE_WALL:
                if (gAssets.tilemap.id != 0)
                    DrawTileFromSheet(4, 0, x, y, WHITE);
                else
                    DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, (Color){15, 18, 28, 255});
                break;
            case TILE_BUS:
                DrawBusTile(lvl, x, y);
                break;
            case TILE_DOOR:
                DrawDoorTile(lvl, r, c, x, y);
                break;
            default:
                if (gAssets.tilemap.id != 0)
                    DrawTileFromSheet(c % 3, r % 3, x, y, WHITE);
                else
                    DrawRectangle(x, y, TILE_SIZE, TILE_SIZE, (Color){46, 70, 89, 255});
                break;
            }

            DrawRectangleLines(x, y, TILE_SIZE, TILE_SIZE, Fade(BLACK, 0.25f));
        }
    }

    // Trilha de cada patrulha (ajuda o jogador a ler o caminho do inimigo)
    for (int i = 0; i < lvl->enemyCount; i++)
    {
        const Enemy *e = &lvl->enemy[i];
        Color c = (e->type == ENEMY_KILL) ? RED : (e->type == ENEMY_STUN) ? YELLOW
                                                                          : MAGENTA;
        DrawLineV(e->a, e->b, Fade(c, 0.35f));
    }
}

void DrawEnemies(const Level *lvl)
{
    for (int i = 0; i < lvl->enemyCount; i++)
    {
        const Enemy *e = &lvl->enemy[i];
        Texture2D t = gAssets.enemy[e->type]; // ENEMY_KILL/STUN/REVERSE = 0/1/2

        if (t.id != 0)
        {
            float size = ENEMY_SPRITE_SIZE; // so o desenho; a hitbox continua com e->half
            Rectangle src = {0, 0, (float)t.width, (float)t.height};
            Rectangle dst = {e->pos.x, e->pos.y, size, size};
            Vector2 origin = {size / 2.0f, size / 2.0f};

            DrawTexturePro(t, src, dst, origin, 0.0f, WHITE);
            continue;
        }

        // Sem textura: quadrado colorido como antes
        Color c = RED;
        const char *label = "K";

        if (e->type == ENEMY_STUN)
        {
            c = YELLOW;
            label = "S";
        }
        else if (e->type == ENEMY_REVERSE)
        {
            c = MAGENTA;
            label = "R";
        }

        Rectangle box = {e->pos.x - e->half, e->pos.y - e->half, e->half * 2.0f, e->half * 2.0f};

        DrawRectangleRec(box, c);
        DrawRectangleLinesEx(box, 2.0f, BLACK);

        int w = MeasureText(label, 18);
        DrawText(label, (int)e->pos.x - w / 2, (int)e->pos.y - 9, 18, BLACK);
    }
}
